; Public preview: no elevation, certificate imports, startup task or updater.
#ifndef AppVersion
  #define AppVersion "0.8.0"
#endif
#ifndef AppExe
  #define AppExe "..\build\Release\WinIsland.exe"
#endif
#ifndef ReleaseDir
  #define ReleaseDir "..\build-setup"
#endif

[Setup]
AppId={{51385417-6D21-428F-A4D8-E9DFFAA0D9E8}
AppName=WinIsland Preview
AppVersion={#AppVersion}
AppPublisher=SatoruAkaibara
AppPublisherURL=https://github.com/SatoruAkaibara/WinIsland
AppSupportURL=https://github.com/SatoruAkaibara/WinIsland/issues
AppUpdatesURL=https://github.com/SatoruAkaibara/WinIsland/releases
DefaultDirName={localappdata}\Programs\WinIsland
DefaultGroupName=WinIsland
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
AppMutex=Local\WinIsland.Native.0.1,Local\WinIsland.Native.inspect
OutputDir={#ReleaseDir}
OutputBaseFilename=WinIsland-{#AppVersion}-Setup-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\WinIsland.exe
VersionInfoVersion={#AppVersion}.0
InfoBeforeFile=PreviewNotice.txt
CloseApplications=no
RestartApplications=no
SetupLogging=yes

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\THIRD_PARTY_NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\INSTALL.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\PRIVACY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\BUILD_VERIFICATION.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\WinIsland"; Filename: "{app}\WinIsland.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\WinIsland"; Filename: "{app}\WinIsland.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\WinIsland.exe"; Description: "Launch WinIsland"; Flags: nowait postinstall skipifsilent
