; SPDX-License-Identifier: GPL-3.0-or-later
; The Forge3D Lumen installer (Inno Setup 6). The Windows build runs it after packaging:
;   iscc /DAppVersion=0.1.0 /DAppLabel=Beta /DSourceDir=..\dist\Lumen /DOutputDir=..\dist installer\Lumen.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef AppLabel
  #define AppLabel ""
#endif
#ifndef SourceDir
  #define SourceDir "..\dist\Lumen"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif
#if AppLabel == ""
  #define AppFullVersion AppVersion
#else
  #define AppFullVersion AppVersion + " " + AppLabel
#endif

[Setup]
; Never change AppId: Windows uses it to find an installed Forge3D Lumen to update or
; remove. (Forge3D and Scenery have their own; each installs, updates and uninstalls separately.)
AppId={{0EFA14E1-01F4-4C4A-A65C-7AB3E1CAF0CF}
AppName=Forge3D Lumen
AppVersion={#AppVersion}
AppVerName=Forge3D Lumen {#AppFullVersion}
AppPublisher=The Forge3D contributors
AppPublisherURL=https://github.com/mitchellmarkw/Forge3D
AppSupportURL=https://github.com/mitchellmarkw/Forge3D/issues
AppUpdatesURL=https://github.com/mitchellmarkw/Forge3D/releases
DefaultDirName={autopf}\Forge3D Lumen
DefaultGroupName=Forge3D Lumen
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutputDir}
OutputBaseFilename=Forge3D-Lumen-{#AppVersion}-Setup
SetupIconFile=..\src\lumen\appicon\lumen.ico
UninstallDisplayIcon={app}\Forge3D Lumen.exe
UninstallDisplayName=Forge3D Lumen {#AppFullVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "test-sheets\*,*.pdb"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Forge3D Lumen"; Filename: "{app}\Forge3D Lumen.exe"
Name: "{autodesktop}\Forge3D Lumen"; Filename: "{app}\Forge3D Lumen.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Forge3D Lumen.exe"; Description: "{cm:LaunchProgram,Forge3D Lumen}"; Flags: nowait postinstall skipifsilent
