#!/usr/bin/env python3
"""Build two-file release; accepts verified stock or previous SetupDisplay build."""
import base64,difflib,hashlib,json,pathlib,sys,zipfile
P=pathlib.Path
root=P(__file__).resolve().parent.parent
stock=P(sys.argv[1]).read_bytes()
with zipfile.ZipFile(sys.argv[2]) as z: previous=z.read('Setup.exe')
sha=lambda b:hashlib.sha256(b).hexdigest()
assert sha(stock)=='3e9baf1fb7201d3ae21fbef3f573c539b74a70754d7f2fb03f38171983929b2b'
assert sha(previous)=='eb9fe165f4de6ad0517c23d9a2fd71ec1c58bd82c8a54cbc144586a93209df59'
target=(root/'Setup.exe').read_bytes();asi=(root/'source/Mafia.SetupDisplay.asi').read_bytes()
def delta(src):
 ops=[]
 for tag,i,j,k,l in difflib.SequenceMatcher(None,src,target,autojunk=True).get_opcodes():
  if tag=='equal':ops.append({'o':i,'n':j-i})
  elif l>k:ops.append({'b':base64.b64encode(target[k:l]).decode()})
 assert b''.join(src[o['o']:o['o']+o['n']] if 'o'in o else base64.b64decode(o['b']) for o in ops)==target
 return ops
payload=json.dumps({sha(s):delta(s) for s in (stock,previous)},separators=(',',':'))
header=r'''@echo off
setlocal
set "MAFIA_INSTALLER=%~f0"
set "MAFIA_ROOT=%~dp0"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $s=[IO.File]::ReadAllText($env:MAFIA_INSTALLER); $m=':__MAFIA_POWERSHELL__'; $i=$s.LastIndexOf($m); if($i -lt 0){throw 'Installer payload missing'}; & ([ScriptBlock]::Create($s.Substring($i+$m.Length)))"
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" echo Installation failed. See the error above.
pause
exit /b %RC%
:__MAFIA_POWERSHELL__
'''
ps=r'''$ErrorActionPreference='Stop'
$root=$env:MAFIA_ROOT
$setup=Join-Path $root 'Setup.exe'
$asi=Join-Path $root 'scripts\Mafia.SetupDisplay.asi'
$ini=Join-Path $root 'scripts\Mafia.FusionFix.ini'
$stockHash='__STOCK__'
$targetHash='__TARGET__'
$asiHash='__ASI__'
function HashBytes([byte[]]$bytes) {
 $h=[Security.Cryptography.SHA256]::Create()
 try { ([BitConverter]::ToString($h.ComputeHash($bytes))).Replace('-','').ToLowerInvariant() } finally { $h.Dispose() }
}
function HashFile([string]$path) { HashBytes ([IO.File]::ReadAllBytes($path)) }
function BackupName([string]$path) {
 if (-not [IO.File]::Exists($path)) { return $path }
 return ($path+'.'+[Guid]::NewGuid().ToString('N'))
}
function ReplaceChecked([string]$path,[byte[]]$bytes,[string]$expected,[string]$backup) {
 $temp=$path+'.'+[Guid]::NewGuid().ToString('N')+'.tmp'
 try {
  [IO.File]::WriteAllBytes($temp,$bytes)
  if ((HashFile $temp) -ne (HashBytes $bytes)) { throw "Temporary file verification failed: $path" }
  if ((HashFile $path) -ne $expected) { throw "File changed during installation: $path" }
  [IO.File]::Replace($temp,$path,$backup)
  if ((HashFile $path) -ne (HashBytes $bytes)) { throw "Post-install verification failed: $path. Backup: $backup" }
 } finally { if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) } }
}
foreach($p in @($setup,$asi,$ini,(Join-Path $root 'Game.exe'),(Join-Path $root 'LS3DF.dll'))) {
 if (-not [IO.File]::Exists($p)) { throw "Missing $p. Extract both release files into the game directory." }
}
if (Get-Process -Name Game,Setup -ErrorAction SilentlyContinue) { throw 'Close Game.exe and Setup.exe before installing.' }
if ((HashFile $asi) -ne $asiHash) { throw 'Extract the matching SetupDisplay ASI from this ZIP.' }
[byte[]]$original=[IO.File]::ReadAllBytes($setup)
$actual=HashBytes $original
$ops=ConvertFrom-Json -InputObject @'
__OPS__
'@
[byte[]]$patched=$original
if($actual -ne $targetHash) {
 $entry=$ops.PSObject.Properties[$actual]
 if($null -eq $entry){throw "Unsupported Setup.exe SHA256: $actual. Restore a verified stock or previous release Setup.exe."}
 $stream=New-Object IO.MemoryStream
 try {
  foreach($op in $entry.Value){
   if($null -ne $op.o){$stream.Write($original,[int]$op.o,[int]$op.n)}
   else{[byte[]]$b=[Convert]::FromBase64String([string]$op.b);$stream.Write($b,0,$b.Length)}
  }
  $patched=$stream.ToArray()
 }finally{$stream.Dispose()}
}
if((HashBytes $patched) -ne $targetHash){throw 'Generated Setup.exe failed verification.'}
# Preserve all unrelated INI bytes: ASCII/UTF-8/ANSI via reversible Latin-1,
# UTF-16 BOM files via Unicode encoding, including their original BOM.
[byte[]]$iniOld=[IO.File]::ReadAllBytes($ini)
$enc=[Text.Encoding]::GetEncoding(28591)
$skip=0
if($iniOld.Length -ge 2 -and $iniOld[0] -eq 255 -and $iniOld[1] -eq 254){$enc=[Text.Encoding]::Unicode;$skip=2}
elseif($iniOld.Length -ge 2 -and $iniOld[0] -eq 254 -and $iniOld[1] -eq 255){$enc=[Text.Encoding]::BigEndianUnicode;$skip=2}
elseif($iniOld.Length -ge 3 -and $iniOld[0] -eq 239 -and $iniOld[1] -eq 187 -and $iniOld[2] -eq 191){$skip=3}
$txt=$enc.GetString($iniOld,$skip,$iniOld.Length-$skip)
$main=[regex]::Matches($txt,'(?ims)^[ \t]*\[MAIN\][ \t]*\r?\n.*?(?=^[ \t]*\[|\z)')
if($main.Count -ne 1){throw 'Expected exactly one [MAIN] section in Mafia.FusionFix.ini.'}
$section=$main[0].Value
$option='(?im)^([ \t]*BorderlessWindowed[ \t]*=[ \t]*)[-+]?\d+(?=[ \t]*(?://|;|#|\r?$))'
$keys=[regex]::Matches($section,'(?im)^[ \t]*BorderlessWindowed[ \t]*=')
$matches=[regex]::Matches($section,$option)
if($keys.Count -gt 1 -or $keys.Count -ne $matches.Count){throw 'Duplicate or unsupported BorderlessWindowed INI value; no replacement performed.'}
if($matches.Count -eq 1){$newSection=[regex]::Replace($section,$option,'${1}0')}
else{
 $newline=if($section.Contains("`r`n")){"`r`n"}else{"`n"}
 $index=$section.IndexOf("`n")+1
 $newSection=$section.Insert($index,('BorderlessWindowed = 0'+$newline))
}
$newTxt=$txt.Substring(0,$main[0].Index)+$newSection+$txt.Substring($main[0].Index+$main[0].Length)
[byte[]]$iniNew=$enc.GetBytes($newTxt)
if($skip -gt 0){$iniNew=[byte[]]($iniOld[0..($skip-1)]+$iniNew)}
$iniHash=HashBytes $iniOld
$iniBackup=$null
try{
 if((HashBytes $iniNew) -ne $iniHash){
  $iniBackup=BackupName ($ini+'.pre-fourmode.bak')
  ReplaceChecked $ini $iniNew $iniHash $iniBackup
 }
 if($actual -ne $targetHash){
  $backup=if($actual -eq $stockHash){BackupName (Join-Path $root 'Setup.exe.original.bak')}else{BackupName (Join-Path $root 'Setup.exe.pre-fourmode.bak')}
  ReplaceChecked $setup $patched $actual $backup
  Write-Host "Setup.exe backup: $backup"
 }
}catch{
 # If the Setup installation failed before changing it, restore the original INI.
 if($iniBackup -and [IO.File]::Exists($iniBackup) -and (HashFile $setup) -eq $actual -and (HashFile $ini) -eq (HashBytes $iniNew)){
  ReplaceChecked $ini $iniOld (HashBytes $iniNew) (BackupName ($ini+'.failed-install.bak'))
 }
 throw
}
if($iniBackup){Write-Host "FusionFix INI backup: $iniBackup"}
Write-Host 'Setup.exe verified. FusionFix BorderlessWindowed=0. Configure display mode in Setup.exe.'
'''
ps=ps.replace('__STOCK__',sha(stock)).replace('__TARGET__',sha(target)).replace('__ASI__',sha(asi)).replace('__OPS__',payload)
bat=(header+ps).replace('\n','\r\n').encode('ascii')
parsed=json.loads(bat.decode().split("-InputObject @'\r\n",1)[1].split("\r\n'@",1)[0])
for src in (stock,previous):assert b''.join(src[o['o']:o['o']+o['n']] if 'o'in o else base64.b64decode(o['b']) for o in parsed[sha(src)])==target
(root/'Install.Setup.bat').write_bytes(bat)
out=P(sys.argv[3]);out.mkdir(exist_ok=True,parents=True)
release=out/'Mafia.SetupDisplay.FourModes.zip'
with zipfile.ZipFile(release,'w',zipfile.ZIP_DEFLATED) as z:
 z.writestr('Install.Setup.bat',bat);z.writestr('scripts/Mafia.SetupDisplay.asi',asi)
with zipfile.ZipFile(release) as z:assert z.testzip() is None and z.read('Install.Setup.bat')==bat and z.read('scripts/Mafia.SetupDisplay.asi')==asi
(root/'VALIDATION.txt').write_text(f'Stock SHA256: {sha(stock)}\nPrevious SHA256: {sha(previous)}\nNew Setup SHA256: {sha(target)}\nASI SHA256: {sha(asi)}\nBoth embedded deltas reconstruct target: PASS\nZIP integrity: PASS\nWindows execution: NOT TESTED\n')
source=out/'Mafia.SetupDisplay.FourModes.Source.zip'
with zipfile.ZipFile(source,'w',zipfile.ZIP_DEFLATED) as z:
 for p in [root/'README.txt',root/'TESTING.md',root/'VALIDATION.txt',root/'Install.Setup.bat',*sorted((root/'source').glob('*')),*sorted((root/'tests').glob('*'))]:
  if p.is_file() and p.suffix in ('.txt','.md','.bat','.c','.h','.S','.py','.def'):z.write(p,p.relative_to(root))
with zipfile.ZipFile(source) as z:assert z.testzip() is None
print(release,release.stat().st_size,source,source.stat().st_size)
