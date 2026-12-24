; Instalador de Windows (Inno Setup 6). Uso: ISCC /DAppVersion=1.0.0 /DDist=ruta windows.iss
[Setup]
AppId={{7B0E5B63-3C1D-4C0B-9A53-6A5B1E0F6D21}
AppName=Vacuum Riot
AppVersion={#AppVersion}
AppPublisher=Vacuum Riot
AppPublisherURL=https://github.com/mejoresiagratis-code/vacuum-riot
DefaultDirName={autopf}\Vacuum Riot
DisableProgramGroupPage=yes
DisableDirPage=yes
LicenseFile=..\LICENSE
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=VacuumRiot-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\Vacuum Riot.exe

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Components]
Name: "vst3"; Description: "VST3 (Cubase, Ableton Live, FL Studio, Reaper...)"; Types: full compact custom; Flags: fixed
Name: "app"; Description: "Standalone"; Types: full

[Files]
Source: "{#Dist}\VST3\Vacuum Riot.vst3\*"; DestDir: "{commoncf64}\VST3\Vacuum Riot.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "{#Dist}\Standalone\Vacuum Riot.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Vacuum Riot"; Filename: "{app}\Vacuum Riot.exe"; Components: app
