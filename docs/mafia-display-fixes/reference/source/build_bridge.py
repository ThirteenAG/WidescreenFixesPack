#!/usr/bin/env python3
"""Build x86 test ASI with Clang and LLD; no Windows SDK or CRT dependency."""
from pathlib import Path
import subprocess, re
root=Path(__file__).resolve().parent
subprocess.run(['clang','--target=i686-pc-windows-msvc','-O2','-ffreestanding','-fno-stack-protector','-fno-builtin','-c','runtime_bridge.c','-o','runtime_bridge.obj'],cwd=root,check=True)
subprocess.run(['lld-link','/lib','/def:kernel32.def','/machine:x86','/out:kernel32.lib'],cwd=root,check=True)
subprocess.run(['lld-link','/lib','/def:user32.def','/machine:x86','/out:user32.lib'],cwd=root,check=True)
subprocess.run(['lld-link','/dll','/entry:DllMain@12','/machine:x86','/nodefaultlib','/dynamicbase','/nxcompat','/out:Mafia.SetupDisplay.asi','runtime_bridge.obj','kernel32.lib','user32.lib'],cwd=root,check=True)
# LLD's synthetic .def import library uses decorated stdcall names. The actual
# Win32 KERNEL32 export names are undecorated. Fix only the null-terminated hint/name strings.
p=root/'Mafia.SetupDisplay.asi'; b=bytearray(p.read_bytes())
for m in re.finditer(rb' (_[A-Za-z0-9]+)@(\d+)',(root/'kernel32.def').read_bytes()+(root/'user32.def').read_bytes()):
 old=m.group(1)+b'@'+m.group(2)+b'\0'; new=m.group(1)[1:]+b'\0'
 assert b.count(old)==1,old
 i=b.index(old); b[i:i+len(old)]=new.ljust(len(old),b'\0')
p.write_bytes(b)
