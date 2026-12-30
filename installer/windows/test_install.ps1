param([string]$New, [string]$Ver, [string]$Old = "")
$ErrorActionPreference = "Stop"; $v = "$env:CommonProgramFiles\VST3\GRAVE Beta.vst3"; $dll = "$v\Contents\x86_64-win\GRAVE Beta.vst3"
function Ok($m) { "PASS  $m" }; function Bad($m) { "FAIL  $m"; exit 1 }
function Inst($f) { (Start-Process $f "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -Wait -PassThru).ExitCode }
function VerOf { (Get-ItemProperty "HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{7E0C6C2B-5D0F-4B35-9E0B-6B1B0C7E61BE}_is1").DisplayVersion }
$mark = "$env:APPDATA\GRAVE\mine.txt"; New-Item -Force -ItemType File $mark -Value keep | Out-Null
$prev = ""; if ($Old -and (Test-Path "$Old\GRAVE-Beta-Setup.exe")) { if (Inst "$Old\GRAVE-Beta-Setup.exe") { Bad "old install" }; $prev = VerOf; Ok "older version $prev installed" }
if (Inst $New) { Bad "install" }; if (!(Test-Path $dll) -or (VerOf) -ne $Ver) { Bad "installed version" }; Ok "version $Ver installed $(if ($prev) {"over $prev"})"
Copy-Item "$env:WINDIR\System32\ping.exe" "$env:TEMP\Ableton Live 12 Test.exe"; $p = Start-Process "$env:TEMP\Ableton Live 12 Test.exe" "-n 60 127.0.0.1" -PassThru; Start-Sleep 1
$c = Inst $New; Stop-Process -Id $p.Id; if ($c -eq 0) { Bad "installed while Live was open" }; Ok "refuses to install while Ableton Live is open"
if ($prev) { if (Inst "$Old\GRAVE-Beta-Setup.exe") { Bad "roll back" }; if ((VerOf) -ne $prev) { Bad "roll back version" }; Ok "rolled back to $prev"; if (Inst $New) { Bad "re-update" } }
$u = "$env:ProgramFiles\GRAVE Beta\unins000.exe"; Start-Process $u "/VERYSILENT /SUPPRESSMSGBOXES" -Wait; for ($i = 0; $i -lt 20 -and (Test-Path $v); $i++) { Start-Sleep 1 }; if (Test-Path $v) { Bad "uninstall" }; Ok "uninstaller removes the plugin"
if (Inst $New) { Bad "reinstall" }; if ((Get-Content $mark) -ne "keep") { Bad "user files touched" }; Ok "personal files untouched"; exit 0
