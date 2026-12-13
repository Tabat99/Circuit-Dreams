; Compile through build_Windows.ps1 with Inno Setup 6.3 or newer.
#ifndef MyAppVersion
 #error MyAppVersion must be supplied by the build script
#endif
#ifndef SourceDir
 #error SourceDir must point to the staged runtime
#endif
#ifndef OutputDir
 #error OutputDir must be supplied by the build script
#endif
[Setup]
AppId={{3F913C90-C28B-4B2E-A53D-57CD5A957D67}
AppName=Circuit Dreams
AppVersion={#MyAppVersion}
AppPublisher=mjd
DefaultDirName={localappdata}\Programs\CircuitDreams
DefaultGroupName=Circuit Dreams
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutputDir}
OutputBaseFilename=CircuitDreams-{#MyAppVersion}-Windows-x86_64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=CircuitDreams.ico
UninstallDisplayIcon={app}\circuit-dreams-editor.exe
LicenseFile={#SourceDir}\share\circuit-dreams\LICENSE
CloseApplications=yes
ChangesAssociations=yes
[Tasks]
Name: desktopicon; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked
Name: associate; Description: "Register .lg circuit designs with Circuit Dreams"; GroupDescription: "File associations:"
[Files]
Source: "{#SourceDir}\bin\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\share\circuit-dreams\*"; DestDir: "{app}\share\circuit-dreams"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\share\circuit-dreams\config\*"; DestDir: "{app}\config"; Flags: onlyifdoesntexist uninsneveruninstall recursesubdirs createallsubdirs
[Icons]
Name: "{group}\Circuit Dreams"; Filename: "{app}\circuit-dreams-editor.exe"; WorkingDir: "{userdocs}"
Name: "{group}\Circuit examples"; Filename: "{app}\share\circuit-dreams\examples"
Name: "{group}\Documentation"; Filename: "{app}\share\circuit-dreams\docs"
Name: "{autodesktop}\Circuit Dreams"; Filename: "{app}\circuit-dreams-editor.exe"; WorkingDir: "{userdocs}"; Tasks: desktopicon
[Run]
Filename: "{app}\circuit-dreams-editor.exe"; Description: "Launch Circuit Dreams"; WorkingDir: "{userdocs}"; Flags: nowait postinstall skipifsilent

[Registry]
Root: HKA; Subkey: "Software\Classes\.lg\OpenWithProgids"; ValueType: string; ValueName: "CircuitDreams.Design"; ValueData: ""; Flags: uninsdeletevalue; Tasks: associate
Root: HKA; Subkey: "Software\Classes\CircuitDreams.Design"; ValueType: string; ValueName: ""; ValueData: "Circuit Dreams circuit design"; Flags: uninsdeletekey; Tasks: associate
Root: HKA; Subkey: "Software\Classes\CircuitDreams.Design\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: """{app}\circuit-dreams-editor.exe"",0"; Tasks: associate
Root: HKA; Subkey: "Software\Classes\CircuitDreams.Design\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\circuit-dreams-editor.exe"" ""%1"""; Tasks: associate
Root: HKA; Subkey: "Software\Classes\Applications\circuit-dreams-editor.exe\SupportedTypes"; ValueType: string; ValueName: ".lg"; ValueData: ""; Flags: uninsdeletevalue; Tasks: associate
Root: HKA; Subkey: "Software\Classes\Applications\circuit-dreams-editor.exe\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\circuit-dreams-editor.exe"" ""%1"""; Flags: uninsdeletekey; Tasks: associate
