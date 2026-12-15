; UltraVNC Server only, for unattended kiosk deployment.
;
; `make installer` in the repository root builds the binaries and this setup,
; signed with C:\signtool\signtool.cmd. By hand, after `make`:
;   ISCC.exe installer\UltraVNC_raden_x64.iss
;
; Optional files, picked up from installer\raden\ when present:
;   ddengine64.dll  Desktop Duplication capture engine, from an official UltraVNC release
;   ultravnc.ini    preconfigured settings, installed only when the kiosk has none
;   logo.png        blank-screen logo, used only when ultravnc.ini sets BlankLogo=logo.png
;   blank.txt       UTF-8 blank-screen text, used only when ultravnc.ini sets BlankTextFile=blank.txt
;                   Upgrades leave the kiosk's existing INI, logo and text file in place.
;
; To sign the binaries, the setup and the uninstaller, define Sign and a sign tool:
;   ISCC.exe /DSign "/Ssigntool=signtool.exe sign /fd sha256 /tr http://timestamp.digicert.com /td sha256 /a $f" installer\UltraVNC_raden_x64.iss
;
; Silent install, with or without a password (random when none is set):
;   UltraVNC_Raden_x64_Setup.exe /VERYSILENT /SUPPRESSMSGBOXES /setpasswd=secret
; The password is 1-8 printable ASCII characters (the VNC limit), without " or
; a trailing \, and not -random.
; It is visible in the process list and in deployment logs while setup runs.
;
; Setup refuses to install over a uvnc_service that runs a winvnc.exe from
; another folder, e.g. an official UltraVNC install.
; The settings in ProgramData\UltraVNC are kept on uninstall.

#ifndef BinDir
  #define BinDir "..\build\mingw64"
#endif
#define RadenDir "raden"
#ifdef Sign
  #define SignFlag "signonce"
#else
  #define SignFlag ""
#endif

#define MyAppName "UltraVNC Server"
#define Major
#define Minor
#define Rev
#define Build
#define MyAppVersion GetVersionComponents(BinDir + "\winvnc.exe", Major, Minor, Rev, Build)
#define ServiceName "uvnc_service"
#define FirewallRule "UltraVNC Raden Server"
; Narrow these for the kiosk network, e.g. /DFirewallRemoteIP=10.0.0.0/8 /DFirewallProfile=domain,private
#ifndef FirewallRemoteIP
  #define FirewallRemoteIP "any"
#endif
#ifndef FirewallProfile
  #define FirewallProfile "any"
#endif

[Setup]
AppId=UltraVNC-Raden
AppName={#MyAppName}
AppVersion={#MyAppVersion}
VersionInfoVersion={#MyAppVersion}
AppPublisher=uvnc
DefaultDirName={autopf}\UltraVNC
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=setupfile
OutputBaseFilename=UltraVNC_Raden_{#MyAppVersion}_x64_Setup
Compression=lzma2/ultra
SolidCompression=yes
CloseApplications=no
UninstallDisplayIcon={app}\winvnc.exe
#ifdef Sign
SignTool=signtool
#endif

#if !FileExists(AddBackslash(SourcePath) + RadenDir + "\ddengine64.dll")
[InstallDelete]
Type: files; Name: "{app}\ddengine64.dll"
#endif

[Files]
Source: "{#BinDir}\winvnc.exe"; DestDir: "{app}"; Flags: ignoreversion {#SignFlag}
Source: "{#BinDir}\vnchooks.dll"; DestDir: "{app}"; Flags: ignoreversion {#SignFlag}
Source: "{#BinDir}\setpasswd.exe"; DestDir: "{app}"; Flags: ignoreversion {#SignFlag}
Source: "{#BinDir}\setcad.exe"; DestDir: "{app}"; Flags: ignoreversion {#SignFlag}
Source: "{#RadenDir}\ddengine64.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist {#SignFlag}
Source: "{#RadenDir}\ultravnc.ini"; DestDir: "{commonappdata}\UltraVNC"; Flags: onlyifdoesntexist uninsneveruninstall skipifsourcedoesntexist
Source: "{#RadenDir}\logo.png"; DestDir: "{commonappdata}\UltraVNC"; Flags: onlyifdoesntexist uninsneveruninstall skipifsourcedoesntexist
Source: "{#RadenDir}\blank.txt"; DestDir: "{commonappdata}\UltraVNC"; Flags: onlyifdoesntexist uninsneveruninstall skipifsourcedoesntexist

[Run]
Filename: "{app}\setcad.exe"; Flags: runhidden; StatusMsg: "Enabling software Ctrl+Alt+Del..."
Filename: "{app}\setpasswd.exe"; Parameters: """{param:setpasswd|}"""; Flags: runhidden; StatusMsg: "Setting password..."
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""{#FirewallRule}"""; Flags: runhidden
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""{#FirewallRule}"" dir=in action=allow program=""{app}\winvnc.exe"" protocol=TCP profile={#FirewallProfile} remoteip={#FirewallRemoteIP} enable=yes"; Flags: runhidden; StatusMsg: "Adding firewall rule..."
Filename: "{app}\winvnc.exe"; Parameters: "-install"; Flags: runhidden; StatusMsg: "Installing and starting service..."
Filename: "{sys}\sc.exe"; Parameters: "config {#ServiceName} start= auto"; Flags: runhidden

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""{#FirewallRule}"""; Flags: runhidden; RunOnceId: "DeleteFirewallRule"

[Code]
function RunHidden(const FileName, Params: String): Boolean;
var
  ResultCode: Integer;
begin
  Result := Exec(FileName, Params, '', SW_HIDE, ewWaitUntilTerminated, ResultCode) and (ResultCode = 0);
  if not Result then
    Log('Command failed (' + IntToStr(ResultCode) + '): ' + FileName + ' ' + Params);
end;

// The SYSTEM service trusts {commonappdata}\UltraVNC\*.ini, so a folder or ini
// planted there by a non-admin must not be reused. Exit code 0 only when the
// folder and every ini in it are owned by SYSTEM, Administrators, TrustedInstaller
// or the installing admin, are not reparse points, and no other account can
// write to an ini.
function IsSharedConfigDirTrusted(const Dir: String): Boolean;
var
  ScriptFile, Script: String;
begin
  ScriptFile := ExpandConstant('{tmp}\uvnc_check_config_acl.ps1');
  Script :=
    'param([string]$Dir)' + #13#10 +
    '$ErrorActionPreference = "Stop"' + #13#10 +
    '$sidType = [System.Security.Principal.SecurityIdentifier]' + #13#10 +
    '$trusted = @("S-1-5-18", "S-1-5-32-544", "S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464", [System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value)' + #13#10 +
    '# WriteData, AppendData, WriteEA, DeleteChild, Delete, WriteDAC, WriteOwner, GenericAll, GenericWrite' + #13#10 +
    '$writeMask = 0x500D0056' + #13#10 +
    'function Test-Owner([string]$Path) {' + #13#10 +
    '  $item = Get-Item -LiteralPath $Path -Force' + #13#10 +
    '  if ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { return $false }' + #13#10 +
    '  return ($trusted -contains (Get-Acl -LiteralPath $Path).GetOwner($sidType).Value)' + #13#10 +
    '}' + #13#10 +
    'function Test-NoForeignWrite([string]$Path) {' + #13#10 +
    '  foreach ($ace in (Get-Acl -LiteralPath $Path).GetAccessRules($true, $true, $sidType)) {' + #13#10 +
    '    if ($ace.AccessControlType -ne [System.Security.AccessControl.AccessControlType]::Allow) { continue }' + #13#10 +
    '    if ($ace.PropagationFlags -band [System.Security.AccessControl.PropagationFlags]::InheritOnly) { continue }' + #13#10 +
    '    if ($trusted -contains $ace.IdentityReference.Value) { continue }' + #13#10 +
    '    if ([int64]$ace.FileSystemRights -band $writeMask) { return $false }' + #13#10 +
    '  }' + #13#10 +
    '  return $true' + #13#10 +
    '}' + #13#10 +
    'try {' + #13#10 +
    '  if (-not (Test-Owner $Dir)) { exit 1 }' + #13#10 +
    '  foreach ($ini in Get-ChildItem -LiteralPath $Dir -Filter *.ini -Force) {' + #13#10 +
    '    if (-not (Test-Owner $ini.FullName) -or -not (Test-NoForeignWrite $ini.FullName)) { exit 1 }' + #13#10 +
    '  }' + #13#10 +
    '  exit 0' + #13#10 +
    '} catch { exit 1 }' + #13#10;
  Result := SaveStringToFile(ScriptFile, Script, False) and
    RunHidden(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
      '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File ' + AddQuotes(ScriptFile) + ' -Dir ' + AddQuotes(Dir));
end;

// Moves an untrusted {commonappdata}\UltraVNC aside, then (re)creates it with a
// protected ACL: SYSTEM and Administrators full control, Users read-only.
// Returns an empty string on success, otherwise the error to show.
function SecureSharedConfigDir: String;
var
  Dir, Quarantine, Icacls: String;
begin
  Result := '';
  Dir := ExpandConstant('{commonappdata}\UltraVNC');
  Icacls := ExpandConstant('{sys}\icacls.exe');

  if (DirExists(Dir) or FileExists(Dir)) and not IsSharedConfigDirTrusted(Dir) then
  begin
    Quarantine := Dir + '.untrusted-' + GetDateTimeString('yyyymmddhhnnss', #0, #0);
    if not RenameFile(Dir, Quarantine) then
    begin
      Result := Dir + ' was created or can be modified by a non-administrator account and could not be moved aside. Remove it and run Setup again.';
      Log(Result);
      Exit;
    end;
    Log('Untrusted ProgramData configuration moved to ' + Quarantine);
  end;

  if not DirExists(Dir) and not CreateDir(Dir) then
  begin
    Result := 'Failed to create ' + Dir;
    Log(Result);
    Exit;
  end;

  if not RunHidden(Icacls, AddQuotes(Dir) + ' /reset /T /C /L /Q') or
     not RunHidden(Icacls, AddQuotes(Dir) + ' /inheritance:r /grant:r *S-1-5-18:(OI)(CI)F *S-1-5-32-544:(OI)(CI)F *S-1-5-32-545:(OI)(CI)RX /L /Q') or
     not RunHidden(Icacls, AddQuotes(Dir) + ' /setowner *S-1-5-32-544 /T /C /L /Q') then
  begin
    Result := 'Failed to secure the permissions of ' + Dir;
    Log(Result);
  end;
end;

const
  ServerOK = 0;
  ServerForeign = 2;

// Mode check: only tells whether uvnc_service belongs to another installation.
// Mode stop: stops the service and every winvnc.exe started from this install,
// and waits until they are gone. Mode remove: also deletes the service and waits
// until it is gone. A uvnc_service that runs another winvnc.exe is never touched.
function ControlServer(const Mode: String): Integer;
var
  ScriptFile, Script, Params: String;
begin
  ScriptFile := ExpandConstant('{tmp}\uvnc_raden_stop.ps1');
  Script :=
    'param([string]$Exe, [string]$Mode)' + #13#10 +
    '$ErrorActionPreference = "Stop"' + #13#10 +
    '$filter = "Name=''{#ServiceName}''"' + #13#10 +
    'try {' + #13#10 +
    '  $svc = Get-CimInstance Win32_Service -Filter $filter' + #13#10 +
    '  if ($svc) {' + #13#10 +
    '    if ($svc.PathName -match ''^"([^"]+)"'') { $image = $Matches[1] } else { $image = ($svc.PathName -split " ")[0] }' + #13#10 +
    '    if (-not [string]::Equals($image, $Exe, [StringComparison]::OrdinalIgnoreCase)) { exit 2 }' + #13#10 +
    '  }' + #13#10 +
    '  if ($Mode -eq "check") { exit 0 }' + #13#10 +
    '  if ($svc) {' + #13#10 +
    '    if ($svc.State -ne "Stopped") {' + #13#10 +
    '      Stop-Service -Name "{#ServiceName}" -Force' + #13#10 +
    '      (Get-Service -Name "{#ServiceName}").WaitForStatus("Stopped", [TimeSpan]::FromSeconds(30))' + #13#10 +
    '    }' + #13#10 +
    '    if ($Mode -eq "remove") { & "$env:SystemRoot\System32\sc.exe" delete "{#ServiceName}" | Out-Null }' + #13#10 +
    '  }' + #13#10 +
    '  for ($i = 0; $i -lt 150; $i++) {' + #13#10 +
    '    $procs = @(Get-CimInstance Win32_Process -Filter "Name=''winvnc.exe''" | Where-Object { $_.ExecutablePath -eq $Exe })' + #13#10 +
    '    $svcLeft = ($Mode -eq "remove") -and (Get-CimInstance Win32_Service -Filter $filter)' + #13#10 +
    '    if ($procs.Count -eq 0 -and -not $svcLeft) { exit 0 }' + #13#10 +
    '    $procs | Invoke-CimMethod -MethodName Terminate | Out-Null' + #13#10 +
    '    Start-Sleep -Milliseconds 200' + #13#10 +
    '  }' + #13#10 +
    '  exit 1' + #13#10 +
    '} catch { exit 1 }' + #13#10;
  Params := '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File ' + AddQuotes(ScriptFile) +
    ' -Exe ' + AddQuotes(ExpandConstant('{app}\winvnc.exe')) + ' -Mode ' + Mode;
  if not SaveStringToFile(ScriptFile, Script, False) or
     not Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'), Params, '', SW_HIDE, ewWaitUntilTerminated, Result) then
    Result := 1;
  Log('ControlServer(' + Mode + ') exit code ' + IntToStr(Result));
end;

function IsValidPassword(const P: String): Boolean;
var
  I: Integer;
begin
  Result := (Length(P) <= 8) and (P <> '-random') and ((P = '') or (P[Length(P)] <> '\'));
  for I := 1 to Length(P) do
    if (Ord(P[I]) < 32) or (Ord(P[I]) > 126) or (P[I] = '"') then
      Result := False;
end;

function InitializeSetup: Boolean;
begin
  Result := IsValidPassword(ExpandConstant('{param:setpasswd|}'));
  if not Result then
    SuppressibleMsgBox('/setpasswd must be empty (random password) or 1-8 printable ASCII characters, without " or a trailing \, and not -random.', mbError, MB_OK, IDOK);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
begin
  Code := ControlServer('check');
  if Code = ServerForeign then
    Result := 'The {#ServiceName} service runs another UltraVNC installation. Uninstall it first.'
  else if Code <> ServerOK then
    Result := 'Could not check the {#ServiceName} service.'
  else
    Result := SecureSharedConfigDir;
  if (Result = '') and (ControlServer('stop') <> ServerOK) then
    Result := 'Could not stop the running UltraVNC Server.';
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Code: Integer;
begin
  if CurUninstallStep <> usUninstall then
    Exit;
  Code := ControlServer('remove');
  if (Code <> ServerOK) and (Code <> ServerForeign) then
  begin
    SuppressibleMsgBox('Could not stop and remove the {#ServiceName} service. Nothing was uninstalled.', mbError, MB_OK, IDOK);
    Abort;
  end;
end;
