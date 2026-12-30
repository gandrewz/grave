; iscc /DVer=0.1.0 /DSrc=<path to .vst3 bundle> grave.iss    (GRAVE Beta, 64-bit VST3)
#define Name "GRAVE Beta"
[Setup]
AppId={{7E0C6C2B-5D0F-4B35-9E0B-6B1B0C7E61BE}
AppName={#Name}
AppVersion={#Ver}
AppPublisher=GRAVE
DefaultDir={commonpf64}\{#Name}
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
OutputBaseFilename=GRAVE-Beta-Setup
OutputDir=out
Compression=lzma2
SolidCompression=yes
UninstallDisplayName={#Name} {#Ver}
[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#Name}.vst3"
[Files]
Source: "{#Src}\*"; DestDir: "{commoncf64}\VST3\{#Name}.vst3"; Flags: recursesubdirs ignoreversion
[Code]
function LiveOpen: Boolean;
var L, S, P: Variant;
begin
  Result := False;
  try
    L := CreateOleObject('WbemScripting.SWbemLocator'); S := L.ConnectServer('.', 'root\cimv2', '', '');
    P := S.ExecQuery('SELECT Name FROM Win32_Process WHERE Name LIKE "Ableton Live%"'); Result := P.Count > 0;
  except
  end;
end;
function WaitForLive: Boolean;
begin
  Result := True;
  while LiveOpen do
    if WizardSilent or (MsgBox('Ableton Live is open. Save your song, close Live, then click OK.', mbInformation, MB_OKCANCEL) <> IDOK) then begin Result := False; Exit; end;
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if WaitForLive then Result := '' else Result := 'Ableton Live is still open. Close it and run this installer again.';
end;
