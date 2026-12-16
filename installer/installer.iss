#define MyAppName "OBS Recording Notifications"
#define MyAppVersion "1.1.0"
#define MyAppPublisher "BeratGul"
#define MyAppURL "https://github.com/BeratGul/obs-recording-notifications"
#define MyAppId "{{D9265228-860B-4B99-A86E-376400497E3C}"

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}/issues
AppUpdatesURL={#MyAppURL}/releases
DefaultDirName={commonappdata}\obs-studio\plugins\obs-recording-notifications
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=obs-recording-notifications-{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=yes
UninstallDisplayName={#MyAppName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "..\dist\obs-recording-notifications\bin\64bit\obs-recording-notifications.dll"; DestDir: "{app}\bin\64bit"; Flags: ignoreversion
