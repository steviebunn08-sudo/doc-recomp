; DoC Recomp installer: Inno Setup 6 script. DRAFT (2026-11-25), not yet compiled or tried.
; Plan and open questions: docs/plans/installer-and-launcher.md.
;
; What it does: copies the launcher ("DoC Recomp.exe"), the prebuilt parts that hold no game code (pcsx2gs.dll and
; the other DLLs) and the build scripts into a folder the player owns, asks for the disc image, makes shortcuts, and
; at the end starts the launcher, which builds the game from the disc with its own progress window.
; Nothing from the game is in this installer.
;
; Build: iscc installer\doc-recomp.iss  (after the release build has filled installer\payload\)

#define AppName "DoC Recomp"
#define AppVersion "0.1.0"
#define AppPublisher "Armored Wheels"
#define AppURL "https://github.com/steviebunn08-sudo/doc-recomp"
#define LauncherExe "DoC Recomp.exe"

[Setup]
AppId={{6B0E8C2A-3D1F-4C5E-9A7B-D0C5E7F1A2B3}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}/issues
; The build writes into the game's folder, so install where the player can write without admin rights,
; never in Program Files.
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\DoC Recomp
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
LicenseFile=..\LICENSE
OutputDir=..\out\installer
OutputBaseFilename=DoC-Recomp-Setup-{#AppVersion}
SetupIconFile=..\assets\branding\app_icon.ico
UninstallDisplayIcon={app}\{#LauncherExe}
WizardStyle=modern
; Inno picks the image closest to the screen's DPI from each list.
WizardImageFile=..\assets\branding\installer_banner_164x314.bmp,..\assets\branding\installer_banner_410x797.bmp
WizardSmallImageFile=..\assets\branding\installer_small_55x58.bmp,..\assets\branding\installer_small_138x145.bmp
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"

[Files]
; Filled by the release build (see the plan): the launcher, pcsx2gs.dll and its DLLs, the recompiler and the build
; files. No game code, no game art.
Source: "payload\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Dirs]
Name: "{app}\textures"
Name: "{app}\movies_hd"

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#LauncherExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#LauncherExe}"; Tasks: desktopicon

[INI]
; The disc image chosen on the ISO page below, for the launcher (same settings.ini the settings window writes).
Filename: "{app}\settings.ini"; Section: "doc"; Key: "iso"; String: "{code:GetIsoPath}"; Check: IsoChosen

[Run]
; The launcher sees it has not built the game yet and builds it, with its own progress window.
Filename: "{app}\{#LauncherExe}"; Parameters: "--first-run"; Description: "Build the game from your disc now (20-60 minutes)"; Flags: postinstall nowait skipifsilent

[UninstallDelete]
; What the build made. Saves (cache\mc0), settings, textures and HD movies are kept unless the player says otherwise
; (CurUninstallStepChanged below).
; Payload layout (scripts\make_payload.ps1, stop 75): the game is built in {app}\build from {app}\src; the recompiled
; code and the executable from the disc land in src. Where saves and settings live is decided in step 2.
Type: filesandordirs; Name: "{app}\build"
Type: filesandordirs; Name: "{app}\build-logs"
Type: filesandordirs; Name: "{app}\tools"
Type: filesandordirs; Name: "{app}\src\game"
Type: filesandordirs; Name: "{app}\src\generated"
Type: filesandordirs; Name: "{app}\src\generated_overlays"
Type: files; Name: "{app}\install.log"

[Code]
var
  IsoPage: TInputFileWizardPage;

procedure InitializeWizard;
begin
  IsoPage := CreateInputFilePage(wpSelectDir,
    'Your game disc',
    'Where is your Dirge of Cerberus disc image?',
    'The port is built on this PC from your own copy of the US disc (SLUS-21419), as an uncompressed .iso. ' +
    'It reads the disc where it is; nothing is copied or sent anywhere. You can also choose it later in the launcher.');
  IsoPage.Add('Disc image:', 'Disc images (*.iso)|*.iso|All files|*.*', '.iso');
end;

function GetIsoPath(Param: String): String;
begin
  Result := IsoPage.Values[0];
end;

function IsoChosen: Boolean;
begin
  Result := (IsoPage.Values[0] <> '') and FileExists(IsoPage.Values[0]);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  // A quick size check only; the launcher checks the disc properly (SYSTEM.CNF and the boot executable's hash).
  if (CurPageID = IsoPage.ID) and (IsoPage.Values[0] <> '') and not FileExists(IsoPage.Values[0]) then
  begin
    MsgBox('That file does not exist. Choose your .iso, or leave the box empty to choose it later.', mbError, MB_OK);
    Result := False;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    if MsgBox('Also delete your saves, settings, texture packs and HD movies in ' + ExpandConstant('{app}') + '?',
              mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
      DelTree(ExpandConstant('{app}'), True, True, True);
end;
