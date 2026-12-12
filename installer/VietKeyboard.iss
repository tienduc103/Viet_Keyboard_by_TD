; SPDX-License-Identifier: GPL-2.0-or-later
; Per-user installer for the Windows host (Inno Setup 6). Build with scripts/build_installer.py,
; which passes AppVersion, SourceArchive and OutputDir; do not compile this file by hand.
;
; Scope: VietKeyboard.exe only. The TSF preview DLL is experimental and not shipped here.
; Personal data lives in %LOCALAPPDATA%\VietKeyboard and is kept on uninstall.

#ifndef AppVersion
  #error AppVersion is required: build with scripts/build_installer.py
#endif
#ifndef SourceArchive
  #error SourceArchive is required: build with scripts/build_installer.py
#endif
#ifndef OutputDir
  #define OutputDir "..\.work\releases"
#endif

#define AppName "Viet Keyboard by TD"
#define AppExe "VietKeyboard.exe"

[Setup]
; Keep AppId fixed: Windows identifies upgrades and the uninstaller by it.
AppId={{08C57A9A-8C2D-48D2-8B39-5D062B5EA124}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=TD
DefaultDirName={localappdata}\Programs\{#AppName}
DisableDirPage=auto
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
LicenseFile=..\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename=VietKeyboard-Setup-{#AppVersion}
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; The [Code] section stops the host first; the Restart Manager would only repeat that.
CloseApplications=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "autostart"; Description: "Khởi động cùng Windows (có thể đổi sau trong menu khay)"; Flags: unchecked

[Files]
Source: "..\build\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSES\*"; DestDir: "{app}\LICENSES"; Flags: ignoreversion recursesubdirs
; Corresponding source (GPL): a git archive of the commit the exe was built from.
Source: "{#SourceArchive}"; DestDir: "{app}\source"; Flags: ignoreversion

[Icons]
; Same file names the host uses for its own Start Menu and tray "start with Windows" shortcuts.
Name: "{userprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; WorkingDir: "{app}"; Comment: "Viet Keyboard by TD — Telex/VNI local"
Name: "{userstartup}\{#AppName}"; Filename: "{app}\{#AppExe}"; WorkingDir: "{app}"; Comment: "Viet Keyboard by TD — Telex/VNI local"; Tasks: autostart

[Run]
Filename: "{app}\{#AppExe}"; Description: "Chạy {#AppName} ngay"; Flags: nowait postinstall skipifsilent

[Code]
const
  StatusNotRunning = 1;
  QuitNeedsElevation = 3;

// Asks any running host to quit (it may run from another folder) and waits until it is gone.
// Returns '' on success, otherwise a message for the user.
function StopHost(const Exe: String): String;
var
  Code, Attempt: Integer;
begin
  Result := '';
  if not FileExists(Exe) then Exit;
  if not Exec(Exe, '--quit', '', SW_HIDE, ewWaitUntilTerminated, Code) then Exit;
  if Code = QuitNeedsElevation then begin
    Result := 'Viet Keyboard by TD đang chạy với quyền quản trị nên trình cài không đóng được. ' +
      'Nhấn Ctrl+Shift+F12 để tắt nó rồi chạy lại trình cài.';
    Exit;
  end;
  for Attempt := 1 to 50 do begin
    if Exec(Exe, '--status', '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = StatusNotRunning) then begin
      Sleep(300);  // Let the process release its executable after the window is gone.
      Exit;
    end;
    Sleep(100);
  end;
  Result := 'Viet Keyboard by TD chưa thoát sau 5 giây. Tắt nó từ menu khay rồi thử lại.';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  ExtractTemporaryFile('{#AppExe}');
  Result := StopHost(ExpandConstant('{tmp}\{#AppExe}'));
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Exe, Problem: String;
  Code: Integer;
begin
  if CurUninstallStep <> usUninstall then Exit;
  Exe := ExpandConstant('{app}\{#AppExe}');
  Problem := StopHost(Exe);
  if Problem <> '' then SuppressibleMsgBox(Problem, mbError, MB_OK, IDOK);
  // Removes Start Menu/Startup shortcuts that target this exe, including one made from the tray menu.
  Exec(Exe, '--uninstall', '', SW_HIDE, ewWaitUntilTerminated, Code);
end;
