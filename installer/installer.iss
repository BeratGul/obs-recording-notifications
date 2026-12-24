#define MyAppName "OBS Recording Notifications"
; Folder made by "cmake --install build --prefix dist".
#ifndef SourceDir
  #define SourceDir "..\dist\obs-recording-notifications"
#endif
#define MyAppVersion GetStringFileInfo(SourceDir + "\bin\64bit\obs-recording-notifications.dll", "ProductVersion")
#if MyAppVersion == ""
  #error The plugin DLL has no version information. Rebuild and install it to dist first.
#endif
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
; Windows 10 2004: the first version that can hide the popups from screen capture.
MinVersion=10.0.19041
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=yes
UninstallDisplayName={#MyAppName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#SourceDir}\bin\64bit\obs-recording-notifications.dll"; DestDir: "{app}\bin\64bit"; Flags: ignoreversion
Source: "{#SourceDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\Inter-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
