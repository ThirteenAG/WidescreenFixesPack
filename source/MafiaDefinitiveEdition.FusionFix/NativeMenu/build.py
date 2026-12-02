"""Build the Options movie with the Plugins category from the game's menu_options.gfx.

Usage: python build.py ffdec.jar menu_options.gfx output.gfx work-directory
menu_options.gfx is the game's movie (shared_gui.sds, /gui/menu_options.gfx). The Options page gets its fifth category
row (entry_4_mc, placed but hidden in the game's movie) as Plugins. Its page is the game's settings list: the page code
(Plugins.as, added to the Options page class) fills the list's rows from the fix through
ExternalInterface.call("FusionFixMenu", ...) and handles the keys the list leaves to the page.

Only the Options page class is compiled again. The settings list class stays as the game compiled it; the members the
Plugins page uses are made public by moving their names to the public namespace in the movie's ABC.
"""
import re
import struct
import subprocess
import sys
from pathlib import Path

jar, source, output, work = map(Path, sys.argv[1:])
work.mkdir(parents=True, exist_ok=False)
here = Path(__file__).parent


def ffdec(*arguments):
    subprocess.run(["java", "-Xmx3g", "-jar", str(jar), "-onerror", "abort", *map(str, arguments)], check=True)


def patch(text, old, new):
    assert text.count(old) == 1, (old, text.count(old))
    return text.replace(old, new)


ffdec("-export", "script", work / "export", source)
page = (work / "export" / "scripts" / "pages" / "menu_options.as").read_text(encoding="utf-8")

# The game's VM keeps a uint counter's type through 'inclocal' (a Number increment) and reads it as an object: loop
# counters are counted with an add and the type's conversion instead.
page = re.sub(r"(?m)^(\s*)([A-Za-z_]\w*)\+\+;", r"\1\2 = \2 + 1;", page)
page = re.sub(r"(?m)^(\s*)([A-Za-z_]\w*)--;", r"\1\2 = \2 - 1;", page)

page = patch(page, "import flash.events.MouseEvent;", "import flash.events.MouseEvent;\n   import flash.events.Event;\n   import flash.external.ExternalInterface;\n   import components.ButtonData;\n   import flash.geom.Rectangle;\n   import flash.utils.getDefinitionByName;")
page = patch(page, "private const TOTAL_ENTRIES:int = 4;", "private const TOTAL_ENTRIES:int = 5;")
page = patch(page, """         super();
         this.bkgd_mc.alpha = 0;""", """         super();
         this.entries_mc.entry_4_mc.visible = true;
         this.addEventListener(Event.ENTER_FRAME,this.ffFrame);
         this.bkgd_mc.alpha = 0;""")
page = patch(page, """         this.InitDataEntry(3,"$audio","$audio_settings","audio");""", """         this.InitDataEntry(3,"$audio","$audio_settings","audio");
         this.InitDataEntry(4,"","","plugins");""")
# The category names are translation keys; the Plugins row shows its text as it is
page = patch(page, """            _loc3_ = this.Navigation[_loc1_];""", """            _loc3_ = this.Navigation[_loc1_];
            if(_loc1_ == 4)
            {
               if(!_loc2_.name)
               {
                  _loc2_.name = this.ffCall("name");
               }
               getDefinitionByName("scaleform.gfx.TextFieldEx").setNoTranslate(_loc3_.txt_mc.textDTF,true);
            }""")
page = patch(page, """         game.GlobalGui.GameUITrigger("OPTIONS",optionEntry,"Select",0);""", """         if(optionEntry != null)
         {
            game.GlobalGui.GameUITrigger("OPTIONS",optionEntry,"Select",0);
         }""")
page = patch(page, """         this.entry_details_mc.SetupCategory(this.OptionEntries[this.current_CID],this.current_CID);""", """         if(isNaN(this.ffTop))
         {
            this.ffTop = this.entry_details_mc.menu_container_mc.y;
         }
         if(this.current_CID == 4)
         {
            this.ffCall("open");
            this.entry_details_mc.menu_container_mc.y = this.ffTop;
            this.entry_details_mc["ButtonTypes"] = this.ffRows();
         }
         this.entry_details_mc.SetupCategory(this.OptionEntries[this.current_CID],this.current_CID);
         if(this.current_CID == 4)
         {
            this.ffAfter();
         }""")
# Keys the list leaves to its page; the shoulders only in the main menu (the pause menu turns its tabs with them)
for name, condition, call in (("WheelUp", "", "this.ffWheel(1);"), ("WheelDown", "", "this.ffWheel(-1);"),
                              ("InputLB", " && menu_parent.shell_ID == menu_parent.MAIN_MENU", "this.ffPage(-1);"),
                              ("InputRB", " && menu_parent.shell_ID == menu_parent.MAIN_MENU", "this.ffPage(1);")):
    page = patch(page, f"""      override public function {name}() : void
      {{""", f"""      override public function {name}() : void
      {{
         if(this.ffOpen(){condition})
         {{
            {call}
            return;
         }}""")
page = patch(page, """      override public function Select() : void
      {
         if(this.isAnimating)
         {
            return;
         }""", """      override public function Select() : void
      {
         if(this.isAnimating)
         {
            return;
         }
         if(this.ffOpen() && this.ffSelect())
         {
            return;
         }""")
page = patch(page, """      override public function Back() : Boolean
      {
         if(this.categoryOpened)
         {""", """      override public function Back() : Boolean
      {
         if(this.ffOpen() && this.ffBack())
         {
            return true;
         }
         if(this.categoryOpened)
         {""")
plugins = (here / "Plugins.as").read_text(encoding="utf-8")
page = patch(page, """      private function GetCategoryColumn(param1:uint) : uint""", plugins + """
      private function GetCategoryColumn(param1:uint) : uint""")

imports = work / "import" / "pages"
imports.mkdir(parents=True)
(imports / "menu_options.as").write_text(page, encoding="utf-8")
compiled = work / "compiled.gfx"
ffdec("-importScript", source, compiled, work / "import")

# The settings list members the Plugins page uses, moved to the public namespace (their names, in place)
SHARED = {"ButtonTypes", "Menu", "RefreshData", "ResetFunction", "activeSection", "popup_open", "ClampScroll",
          "UpdateScrollAfterSelection"}
data = bytearray(compiled.read_bytes())


class Reader:
    def __init__(self, b, p):
        self.b, self.p = b, p

    def u8(self):
        v = self.b[self.p]
        self.p += 1
        return v

    def u30(self):
        v, s = 0, 0
        while True:
            c = self.b[self.p]
            self.p += 1
            v |= (c & 0x7F) << s
            s += 7
            if not c & 0x80 or s >= 35:
                return v


def u30(value):
    out = bytearray()
    while True:
        byte = value & 0x7F
        value >>= 7
        if value:
            out.append(byte | 0x80)
        else:
            out.append(byte)
            return bytes(out)


nbits = data[8] >> 3
p = 8 + (5 + 4 * nbits + 7) // 8 + 4
moved = set()
while p < len(data):
    header = p
    h = struct.unpack_from("<H", data, p)[0]
    p += 2
    tag, length = h >> 6, h & 63
    long_header = length == 63
    if long_header:
        length = struct.unpack_from("<I", data, p)[0]
        p += 4
    if tag == 82:
        r = Reader(data, p + 4)
        while data[r.p]:
            r.p += 1
        r.p += 5
        for _ in range(max(0, r.u30() - 1)):
            r.u30()
        for _ in range(max(0, r.u30() - 1)):
            r.u30()
        count = r.u30()
        r.p += 8 * max(0, count - 1)
        strings = [""]
        for _ in range(max(0, r.u30() - 1)):
            n = r.u30()
            strings.append(bytes(data[r.p:r.p + n]).decode("utf-8", "replace"))
            r.p += n
        namespaces = [None]
        for _ in range(max(0, r.u30() - 1)):
            kind = r.u8()
            namespaces.append((kind, strings[r.u30()]))
        public = namespaces.index((0x16, ""))
        for _ in range(max(0, r.u30() - 1)):
            for _ in range(r.u30()):
                r.u30()
        edits = []
        names = []
        for _ in range(max(0, r.u30() - 1)):
            kind = r.u8()
            if kind in (0x07, 0x0D):
                at = r.p
                ns = r.u30()
                end = r.p
                name = strings[r.u30()]
                names.append((at, end, ns, name))
            elif kind in (0x0F, 0x10, 0x1B, 0x1C):
                r.u30()
            elif kind in (0x09, 0x0E):
                r.u30()
                r.u30()
            elif kind == 0x1D:
                r.u30()
                for _ in range(r.u30()):
                    r.u30()
            elif kind not in (0x11, 0x12):
                raise SystemExit("multiname kind %x" % kind)
        # The list class's own private namespace: the one of its private 'keyboardConfigData'
        own = {ns for _, _, ns, name in names if name == "keyboardConfigData" and namespaces[ns][0] == 0x05}
        assert len(own) == 1, own
        for at, end, ns, name in names:
            if name in SHARED and ns in own:
                edits.append((at, end))
                moved.add(name)
        grow = 0
        for at, end in reversed(edits):
            encoded = u30(public)
            data[at:end] = encoded
            grow += len(encoded) - (end - at)
        length += grow
        if long_header:
            struct.pack_into("<I", data, header + 2, length)
        else:
            assert length < 63
            struct.pack_into("<H", data, header, tag << 6 | length)
        p += length
        continue
    p += length
    if tag == 0:
        break
assert moved == SHARED, SHARED - moved
struct.pack_into("<I", data, 4, len(data))
output.parent.mkdir(parents=True, exist_ok=True)
output.write_bytes(data)
