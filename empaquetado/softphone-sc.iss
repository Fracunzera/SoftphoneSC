; Instalador del Softphone Santa Cruz para Windows (Inno Setup 6).
; Se compila desde tools/windows/build.sh o GitHub Actions:
;   ISCC /DVersion=x.y.z /DOrigen=<carpeta con el .exe y las DLL> empaquetado\softphone-sc.iss

#ifndef Version
  #define Version "0.0.0"
#endif
#ifndef Origen
  #define Origen "..\build\portable\Softphone Santa Cruz"
#endif

[Setup]
; Si el softphone está abierto, el instalador lo cierra (actualización desde la app).
CloseApplications=yes
RestartApplications=no
AppId={{6E1D3B0A-2B5C-4E7A-9C1F-5A3D8B2E7F41}
AppName=Softphone Santa Cruz
AppVersion={#Version}
AppVerName=Softphone Santa Cruz {#Version}
AppPublisher=Gobierno de Santa Cruz - Subsecretaría de Informática
AppPublisherURL=https://github.com/Fracunzera/SoftphoneSC
AppSupportURL=https://github.com/Fracunzera/SoftphoneSC/issues
DefaultDirName={autopf}\Softphone Santa Cruz
DefaultGroupName=Softphone Santa Cruz
DisableProgramGroupPage=yes
; Se instala sin pedir administrador (en la carpeta del usuario); se puede elegir para todos.
; Para todos los usuarios (como administrador) además agrega la regla del Firewall.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog commandline
OutputDir=..\dist
OutputBaseFilename=SoftphoneSC-Windows-instalador
SetupIconFile=..\recursos\app.ico
UninstallDisplayIcon={app}\softphone-sc.exe
UninstallDisplayName=Softphone Santa Cruz
LicenseFile=..\recursos\LICENCIA.txt
WizardImageFile=..\recursos\instalador-lateral.bmp
WizardSmallImageFile=..\recursos\instalador-chico.bmp
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
VersionInfoVersion={#Version}
VersionInfoDescription=Softphone Santa Cruz

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "inicio"; Description: "Abrir el softphone al iniciar sesión (para recibir llamadas)"; GroupDescription: "Opciones:"

[Files]
Source: "{#Origen}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "portable.txt"

[Icons]
Name: "{group}\Softphone Santa Cruz"; Filename: "{app}\softphone-sc.exe"
Name: "{group}\Guía rápida"; Filename: "{app}\Guia-rapida.txt"
Name: "{group}\Desinstalar Softphone Santa Cruz"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Softphone Santa Cruz"; Filename: "{app}\softphone-sc.exe"; Tasks: desktopicon

[Registry]
; Inicio con la sesión (la app también lo puede activar o desactivar desde Opciones)
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "SoftphoneSantaCruz"; ValueData: """{app}\softphone-sc.exe"" --minimizado"; Flags: uninsdeletevalue; Tasks: inicio

[Run]
; Regla del Firewall de Windows (solo si se instala como administrador)
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""Softphone Santa Cruz"""; Flags: runhidden; Check: IsAdminInstallMode
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""Softphone Santa Cruz"" dir=in action=allow program=""{app}\softphone-sc.exe"" enable=yes"; Flags: runhidden; Check: IsAdminInstallMode
Filename: "{app}\softphone-sc.exe"; Description: "{cm:LaunchProgram,Softphone Santa Cruz}"; Flags: nowait postinstall

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""Softphone Santa Cruz"""; Flags: runhidden; RunOnceId: "QuitarFirewall"; Check: IsAdminInstallMode
