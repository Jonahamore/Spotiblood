#define Player "..\out\Spotiblood.exe"
#define Version GetStringFileInfo(Player, "FileVersion")

[Setup]
AppId=Spotiblood.Windows
AppName=Spotiblood
AppVersion={#Version}
AppVerName=Spotiblood {#Version}
AppPublisher=Spotiblood
VersionInfoVersion={#Version}
VersionInfoProductName=Spotiblood
VersionInfoDescription=Установка Spotiblood
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
DefaultDirName={localappdata}\Programs\Spotiblood
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
DefaultGroupName=Spotiblood
AppMutex=Local\Spotiblood.SingleWindow
SetupMutex=Local\Spotiblood.Install
UninstallDisplayName=Spotiblood
UninstallDisplayIcon={app}\Spotiblood.exe
SetupIconFile=app.ico
OutputDir=..\out
OutputBaseFilename=Spotiblood-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ChangesAssociations=no
RestartApplications=no
UsePreviousTasks=yes

[Languages]
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
ru.SetupAppRunningError=Закрой окно Spotiblood. Если плеер остался в трее, нажми правой кнопкой на его значок и выбери «Выход».%n%nЗатем нажми «ОК», чтобы продолжить установку.
ru.UninstallAppRunningError=Закрой окно Spotiblood. Если плеер остался в трее, нажми правой кнопкой на его значок и выбери «Выход».%n%nЗатем нажми «ОК».
en.SetupAppRunningError=Exit Spotiblood from the notification area, then click OK to continue.
en.UninstallAppRunningError=Exit Spotiblood from the notification area, then click OK to uninstall.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Dirs]
Name: "{localappdata}\Spotiblood\Sounds"; Flags: uninsneveruninstall

[Files]
Source: "{#Player}"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\Spotiblood"; Filename: "{app}\Spotiblood.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\Spotiblood"; Filename: "{app}\Spotiblood.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Spotiblood.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchProgram,Spotiblood}"; Flags: nowait postinstall skipifsilent
