; Inno Setup script. Built by .github/workflows/release.yml:
;   ISCC /DAppVersion=0.3.1 /DSourceDir=<folder with the app> /DOutputDir=<folder> TorToMe.iss
#ifndef AppVersion
  #error AppVersion is required
#endif

[Setup]
AppId={{6E0C0F0B-2C0B-4C0E-9B57-5A3D1F7C8E21}
AppName=TorToMe
AppVersion={#AppVersion}
AppPublisher=Shivansh Rajput
AppPublisherURL=https://github.com/ShivanshRajput/TorToMe
AppSupportURL=https://github.com/ShivanshRajput/TorToMe/issues
; Installs for the current user only, so no administrator password is needed
PrivilegesRequired=lowest
DefaultDirName={autopf}\TorToMe
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir={#OutputDir}
OutputBaseFilename=TorToMe-{#AppVersion}-windows-x64-setup
VersionInfoVersion={#AppVersion}
VersionInfoProductName=TorToMe
VersionInfoDescription=TorToMe Setup
UninstallDisplayIcon={app}\tor_to_me.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=tor_to_me.ico
; One picture per screen scaling (100%, 150%, 200%)
WizardImageFile=wizard-100.bmp,wizard-150.bmp,wizard-200.bmp
WizardSmallImageFile=wizard-small-100.bmp,wizard-small-150.bmp,wizard-small-200.bmp
DisableWelcomePage=no

[Tasks]
Name: desktopicon; Description: "Create a desktop shortcut"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{autoprograms}\TorToMe"; Filename: "{app}\tor_to_me.exe"; WorkingDir: "{userdocs}"
Name: "{autodesktop}\TorToMe"; Filename: "{app}\tor_to_me.exe"; WorkingDir: "{userdocs}"; Tasks: desktopicon

[Run]
Filename: "{app}\tor_to_me.exe"; Description: "Start TorToMe"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; Saved resume progress and the accepted notice. Downloads are never touched.
Type: filesandordirs; Name: "{localappdata}\tor_to_me"
