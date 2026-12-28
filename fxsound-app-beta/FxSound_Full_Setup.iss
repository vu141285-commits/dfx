[Setup]
AppName=FxSound Studio
AppVersion=1.0
AppPublisher=FxSound Custom
DefaultDirName={autopf}\FxSound LLC\FxSound
DefaultGroupName=FxSound
PrivilegesRequired=admin
OutputDir=installer_out
OutputBaseFilename=FxSound_Full_Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=yes
UninstallDisplayIcon={app}\FxSound.exe

[Tasks]
Name: "desktopicon"; Description: "Tao bieu tuong FxSound ngoai Desktop"; Flags: unchecked
Name: "startup"; Description: "Tu dong chay cung Windows"; Flags: checkedonce

[Files]
Source: "bin\x64\FxSound.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\x64\Factsoft\*"; DestDir: "{app}\Factsoft"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "C:\Users\Administrator\Downloads\dfx\fxsound-app-beta\Installer\Drivers\Version11\*"; DestDir: "{app}\Drivers"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\FxSound"; Filename: "{app}\FxSound.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\FxSound"; Filename: "{app}\FxSound.exe"; WorkingDir: "{app}"; Tasks: desktopicon
Name: "{userstartup}\FxSound"; Filename: "{app}\FxSound.exe"; WorkingDir: "{app}"; Tasks: startup

[Run]
Filename: "{sys}\pnputil.exe"; Parameters: "/add-driver ""{app}\Drivers\dfx11_1.inf"" /install"; StatusMsg: "Dang cai dat driver am thanh ao FxSound..."; Flags: runhidden waituntilterminated
Filename: "{app}\FxSound.exe"; Description: "Mo FxSound ngay sau khi cai dat"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent