#!/usr/bin/env python3
"""Reproducible, SHA-256-gated PE32 Setup.exe patch. Run with Python 3 and GNU binutils."""
import struct as S, hashlib, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
EXPECTED='3e9baf1fb7201d3ae21fbef3f573c539b74a70754d7f2fb03f38171983929b2b'
source=Path(sys.argv[1]); dest=Path(sys.argv[2]); data=bytearray(source.read_bytes())
assert hashlib.sha256(data).hexdigest()==EXPECTED,'Unsupported Setup.exe'
subprocess.run(['as','--32',str(ROOT/'setup_dialog.S'),'-o',str(ROOT/'setup_dialog.o')],check=True)
subprocess.run(['objcopy','-O','binary','-j','.text',str(ROOT/'setup_dialog.o'),str(ROOT/'setup_dialog.bin')],check=True)
code=(ROOT/'setup_dialog.bin').read_bytes()
U=lambda b,o:S.unpack_from('<H',b,o)[0]; D=lambda b,o:S.unpack_from('<I',b,o)[0]
W=lambda b,o,x:S.pack_into('<H',b,o,x); Q=lambda b,o,x:S.pack_into('<I',b,o,x)
align=lambda x,a:(x+a-1)&~(a-1)
pe=D(data,0x3c); opt=pe+24; sh=opt+U(data,pe+20)
assert U(data,pe+6)==5 and D(data,opt+28)==0x400000
rsrc=sh+3*40; reloc=sh+4*40
ro=D(data,rsrc+20); rr=D(data,rsrc+12); orig_size=D(data,rsrc+8)
assert (ro,rr,orig_size)==(0x3a00,0x7000,0x64ac)
# Existing RT_DIALOG / ID 101 / lang 1033 resource data entry.
entry=0x3c28; dialog_rva,dialog_size=S.unpack_from('<II',data,entry)
assert (dialog_rva,dialog_size)==(0xc334,2254)
dialog=bytearray(data[ro+dialog_rva-rr:ro+dialog_rva-rr+dialog_size]); assert U(dialog,16)==40
# DIALOGEX item offsets verified by parsing; enlarge group upward, add subordinate option.
for off,id,y in [(0x388,0x40c,83),(0x474,0x3ec,83),(0xb0,0x3ed,114),(0xf4,0x3f0,125),(0x3cc,0x3fd,139),(0x408,0x3eb,136),(0x494,0x400,155),(0x4c8,0x3f1,152)]:
 assert D(dialog,off+20)==id; W(dialog,off+14,y)
W(dialog,0x388+18,85)
# Add native auto-checkbox with tab stop. Existing resources remain intact.
W(dialog,16,42)
while len(dialog)%4:dialog.append(0)
dialog+=S.pack('<IIIhhhhI',0,0,0x50010003,135,92,108,11,0x410)
dialog+=S.pack('<HH',0xffff,0x80)+'Borderless Fullscreen\0'.encode('utf-16le')+b'\0\0'
while len(dialog)%4:dialog.append(0)
dialog+=S.pack('<IIIhhhhI',0,0,0x58010003,135,103,108,11,0x411)
dialog+=S.pack('<HH',0xffff,0x80)+'Borderless Windowed\0'.encode('utf-16le')+b'\0\0'
# Move .reloc raw bytes forward, keeping its RVA. Put enlarged dialog within .rsrc's mapped slack.
new_dialog_off=align(orig_size,4)
new_rsrc_vsize=new_dialog_off+len(dialog)
assert new_rsrc_vsize<=0x7000
new_rsrc_rawsize=align(new_rsrc_vsize,0x200)
old_reloc_raw=D(data,reloc+20); old_rsrc_rawsize=D(data,rsrc+16)
assert old_reloc_raw==ro+old_rsrc_rawsize and len(data)==old_reloc_raw+D(data,reloc+16)
reloc_bytes=data[old_reloc_raw:]; data=data[:old_reloc_raw]
data.extend(b'\0'*(ro+new_rsrc_rawsize-len(data)))
data[ro+new_dialog_off:ro+new_dialog_off+len(dialog)]=dialog
Q(data,entry,rr+new_dialog_off);Q(data,entry+4,len(dialog))
Q(data,rsrc+8,new_rsrc_vsize);Q(data,rsrc+16,new_rsrc_rawsize)
Q(data,opt+96+2*8+4,new_rsrc_vsize)
Q(data,reloc+20,len(data));data.extend(reloc_bytes)
# Append executable PIC callback section at RVA 0xF000.
code_raw=align(len(code),0x200); code_rva=0xf000
new_header=sh+5*40;assert new_header+40<=D(data,opt+60)
S.pack_into('<8sIIIIIIHHI',data,new_header,b'.bmode\0\0',len(code),code_rva,code_raw,len(data),0,0,0,0,0x60000020)
W(data,pe+6,6); Q(data,opt+4,D(data,opt+4)+code_raw)
Q(data,opt+8,D(data,opt+8)+new_rsrc_rawsize-old_rsrc_rawsize)
Q(data,opt+56,align(code_rva+len(code),0x1000));Q(data,opt+64,0)
data.extend(code);data.extend(b'\0'*(code_raw-len(code)))
# Existing HIGHLOW relocation for the dialog pointer remains in force.
assert data[0x6fd:0x702]==bytes.fromhex('68 50 15 40 00')
Q(data,0x6fe,0x400000+code_rva)
# Previously verified full-width refresh-rate selection correction.
assert data[0xeb0:0xeb3]==bytes.fromhex('0f b6 d0')
data[0xeb0:0xeb3]=bytes.fromhex('8b d0 90')
dest.write_bytes(data)
print('Output:',dest,'bytes:',len(data),'SHA256:',hashlib.sha256(data).hexdigest())
