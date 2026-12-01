#!/usr/bin/env python3
"""Verify expected original signatures and rebuild output from supplied PE files."""
import sys,struct,hashlib
from pathlib import Path
D=lambda b,o:struct.unpack_from('<I',b,o)[0]
U=lambda b,o:struct.unpack_from('<H',b,o)[0]
def pe(path):
 b=Path(path).read_bytes();p=D(b,60);o=p+24;s=o+U(b,p+20)
 assert b[p:p+4]==b'PE\0\0' and U(b,p+4)==0x14c
 def read(rva,n):
  for i in range(U(b,p+6)):
   h=s+40*i;size,va,rawsize,raw=struct.unpack_from('<IIII',b,h+8)
   if va<=rva and rva+n<=va+rawsize:return b[raw+rva-va:raw+rva-va+n]
  raise ValueError(hex(rva))
 return b,p,o,read
assert len(sys.argv)==5,'usage: verify_native.py original_setup.exe Game.exe LS3DF.dll patched_Setup.exe'
for path,hash_ in zip(sys.argv[1:4],['3e9baf1fb7201d3ae21fbef3f573c539b74a70754d7f2fb03f38171983929b2b','71a445c90cacc28bca6c4cde3468d65012bafab8bef9e0a9ae8f3d5299b30730','e211c85009440d6c032f2074d79184f074a9a046574648745c2594b4cef178a6']):
 assert hashlib.sha256(Path(path).read_bytes()).hexdigest()==hash_,path
 print('PASS: SHA256',Path(path).name)
s,_,_,sr=pe(sys.argv[1]);g,gp,go,gr=pe(sys.argv[2]);l,lp,lo,lr=pe(sys.argv[3]);p,_,_,pr=pe(sys.argv[4])
assert (D(g,gp+8),D(g,go+56))==(0x72454562,0x2dad76)
assert (D(l,lp+8),D(l,lo+56))==(0x3ef851b2,0x1f3000)
for read,checks in [(sr,[(0x1ab0,'0f b6 d0')]),(pr,[(0x1ab0,'8b d0 90')]),(gr,[(0x1bf8ae,'8a 15 f9 7e 64 00'),(0x1bf8c2,'f6 da 1b d2 83 e2 02'),(0x1bf8f6,'8a 0d f2 7e 64 00 88 4c 24 45'),(0x1e3d80,'e8 5b 6a 00 00'),(0x1ea858,'8b 4e 08 57 e8 ff f4 ff ff'),(0x1e9d60,'53 56 57 8b f9 8b 47 08')]),(lr,[(0x6f2f6,'0f b6 0d e5 55 1c 10'),(0x6e8a5,'8b 35 c8 b1 09 10'),(0x71f13,'8b 35 c8 b1 09 10'),(0x72010,'8b 35 c8 b1 09 10'),(0x6e9e0,'8b 35 d0 b1 09 10')])]:
 for rva,h in checks:
  expected=bytes.fromhex(h);assert read(rva,len(expected))==expected,hex(rva)
  print('PASS: native signature',hex(rva),h)
print('PASS: original image metadata and patched Setup instruction')
