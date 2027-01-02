; Instalador de Windows (Inno Setup 6). Uso: ISCC /DAppVersion=1.3.2 /DBuild=20 /DDist=ruta windows.iss
; Mismo AppId siempre: instalar encima actualiza.
[Setup]
AppId={{7B0E5B63-3C1D-4C0B-9A53-6A5B1E0F6D21}
AppName=Vacuum Riot
AppVersion={#AppVersion}
AppVerName=Vacuum Riot {#AppVersion} (build {#Build})
VersionInfoVersion={#AppVersion}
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

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[InstallDelete]
; Hasta la 1.3.1 se instalaba tambien la aplicacion suelta. Ya no: se quita para que no quede una version vieja
Type: files; Name: "{app}\Vacuum Riot.exe"
Type: files; Name: "{autoprograms}\Vacuum Riot.lnk"

[Files]
Source: "{#Dist}\VST3\Vacuum Riot.vst3\*"; DestDir: "{commoncf64}\VST3\Vacuum Riot.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\manual.pdf"; DestDir: "{app}"; DestName: "Manual de Vacuum Riot.pdf"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Manual de Vacuum Riot"; Filename: "{app}\Manual de Vacuum Riot.pdf"

[Code]
// Al actualizar no se vuelve a pedir la licencia
function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = wpLicense) and RegKeyExists(HKLM, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{7B0E5B63-3C1D-4C0B-9A53-6A5B1E0F6D21}_is1');
end;
