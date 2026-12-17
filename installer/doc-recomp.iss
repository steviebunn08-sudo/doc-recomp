; DoC Recomp installer: Inno Setup 6 script (compiled and tried in stop 77 with Inno Setup 6.7.3).
; Plan: docs/plans/installer-and-launcher.md.
;
; What it does: copies the launcher ("DoC Recomp.exe"), the prebuilt parts that hold no game code (pcsx2gs.dll and
; the other DLLs) and the build files into a folder the player owns, asks for the disc image, runs the launcher's
; hardware check on a page of its own, makes shortcuts, and at the end starts the launcher, which builds the game
; from the disc with its own progress window. Nothing from the game is in this installer.
;
; Build: scripts\make_payload.ps1, then iscc installer\doc-recomp.iss  ->  out\installer\DoC-Recomp-Setup-<version>.exe
; Upgrades: a newer setup run over an install (same AppId, never change it) replaces the payload; the launcher sees
; the new payload.txt and rebuilds. Saves (cache\mc0, mc1), settings.ini, textures and HD movies stay.

#define AppName "DoC Recomp"
; The version comes from the VERSION file, which the launcher and the payload use too (stop 79).
#ifndef AppVersion
  #define VersionFile FileOpen(AddBackslash(SourcePath) + "..\VERSION")
  #define AppVersion Trim(FileRead(VersionFile))
  #expr FileClose(VersionFile)
#endif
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
; The usual wizard, every time (the playtester's ask, stop 77): welcome, licence, folder, disc, shortcuts, ready.
; Inno Setup 6 hides the welcome page and, on a reinstall, the folder page by default.
DisableWelcomePage=no
DisableDirPage=no
DisableReadyPage=no
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
; A short page in the wizard; the full GPL-3 text is installed as LICENSE.
LicenseFile=license_page.txt
OutputDir=..\out\installer
OutputBaseFilename=DoC-Recomp-Setup-{#AppVersion}
SetupIconFile=..\assets\branding\app_icon.ico
UninstallDisplayIcon={app}\{#LauncherExe}
UninstallDisplayName={#AppName}
; The look (the playtester's ask, stop 77): dark, in the settings window's colours (near-black crimson, brass), the
; revolver tall on the welcome and finish pages and faint across every page's background (assets\branding,
; src\gen_backdrop.py), the three heads in the corner.
WizardStyle=modern dark hidebevels includetitlebar
WizardBackColor=#120808
WizardBackImageFile=..\assets\branding\installer_backdrop_1272x922.png
WizardImageBackColor=#120808
WizardSmallImageBackColor=#120808
; Inno picks the image closest to the screen's DPI from each list.
WizardImageFile=..\assets\branding\installer_banner_164x314.png,..\assets\branding\installer_banner_410x797.png
; PNGs with transparency, so the heads sit on the dark top panel (the BMPs have a white field).
WizardSmallImageFile=..\assets\branding\installer_small_55x58.png,..\assets\branding\installer_small_138x145.png
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; The launcher may be running (or the game); ask to close them before files are replaced.
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "startmenu"; Description: "Add to the Start menu"; GroupDescription: "Shortcuts:"
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"
Name: "steam"; Description: "Add to Steam (as a non-Steam game; Steam is closed and started again if it is open)"; GroupDescription: "Shortcuts:"; Flags: unchecked

[InstallDelete]
; An upgrade: the old payload goes first, so no file a newer version dropped is left to be built (CMake globs the
; runtime folders). What the launcher made from it is rebuilt anyway, since payload.txt changed.
; The build folder too: versions before stop 78 kept it, and the launcher copies every DLL it finds there next to the game.
Type: filesandordirs; Name: "{app}\build"
Type: filesandordirs; Name: "{app}\src"
Type: filesandordirs; Name: "{app}\deps"
Type: filesandordirs; Name: "{app}\prebuilt"
Type: filesandordirs; Name: "{app}\licenses"
; Stop 78: DLLs of 0.1.0's first builds that the game never loaded.
Type: files; Name: "{app}\Iex-3_3.dll"
Type: files; Name: "{app}\IlmThread-3_3.dll"
Type: files; Name: "{app}\Imath-3_1.dll"
Type: files; Name: "{app}\OpenEXR-3_3.dll"
Type: files; Name: "{app}\OpenEXRCore-3_3.dll"
Type: files; Name: "{app}\OpenEXRUtil-3_3.dll"
Type: files; Name: "{app}\SDL2.dll"
Type: files; Name: "{app}\avdevice-61.dll"
Type: files; Name: "{app}\avfilter-10.dll"
Type: files; Name: "{app}\freetype.dll"
Type: files; Name: "{app}\harfbuzz.dll"
Type: files; Name: "{app}\libwebpdecoder.dll"
Type: files; Name: "{app}\libwebpdemux.dll"

[Files]
; Filled by scripts\make_payload.ps1: the launcher, pcsx2gs.dll and its DLLs, the recompiler and the build files.
; No game code, no game art.
Source: "payload\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Dirs]
Name: "{app}\textures"
Name: "{app}\movies_hd"

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#LauncherExe}"; Tasks: startmenu
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#LauncherExe}"; Tasks: desktopicon

[INI]
; The disc image chosen on the disc page below, for the launcher and the game's settings window (both read iso=
; wherever it is in settings.ini).
Filename: "{app}\settings.ini"; Section: "doc"; Key: "iso"; String: "{code:GetIsoPath}"; Check: IsoChosen

[Run]
; Add to Steam (stop 77; also a button in the game's settings window). Runs after the files are in place.
Filename: "{app}\{#LauncherExe}"; Parameters: "--add-to-steam"; StatusMsg: "Adding DoC Recomp to Steam..."; Tasks: steam; Flags: waituntilterminated
; The launcher sees the game is not built yet (or was built from an older payload) and builds it in its own window,
; then starts it.
Filename: "{app}\{#LauncherExe}"; Parameters: "--after-setup"; Description: "Build the game from your disc now and play (a few minutes)"; Flags: postinstall nowait skipifsilent; Check: CanRun
; An update started by the launcher (stop 79, silent with /UPDATED=1; the player already said yes there): the new
; launcher starts by itself and rebuilds the game.
Filename: "{app}\{#LauncherExe}"; Flags: nowait; Check: FromLauncher

[UninstallRun]
; Takes DoC Recomp out of Steam if it was added (by the installer or the settings window's button); does nothing
; otherwise. Steam is closed and started again only when there is an entry to take out.
Filename: "{app}\{#LauncherExe}"; Parameters: "--remove-from-steam"; RunOnceId: "RemoveFromSteam"; Flags: waituntilterminated

[UninstallDelete]
; What the launcher and the game made. Saves (cache\mc0, mc1), settings.ini, textures and HD movies are kept unless
; the player says otherwise (CurUninstallStepChanged below).
Type: filesandordirs; Name: "{app}\build"
Type: filesandordirs; Name: "{app}\build-logs"
Type: filesandordirs; Name: "{app}\tools"
Type: filesandordirs; Name: "{app}\src"
Type: filesandordirs; Name: "{app}\deps"
Type: filesandordirs; Name: "{app}\prebuilt"
Type: files; Name: "{app}\install.log"
Type: filesandordirs; Name: "{app}\updates"
; Copies of the logs the player chose to send, and the run before the last one.
Type: filesandordirs; Name: "{app}\sent-logs"
Type: files; Name: "{app}\last-run.prev.log"
; The launcher's install step: the game and what it needs next to it.
Type: files; Name: "{app}\doc_recomp.exe"
Type: files; Name: "{app}\doc_recomp.pdb"
Type: files; Name: "{app}\*.dll"
Type: filesandordirs; Name: "{app}\resources"
Type: filesandordirs; Name: "{app}\shadercache_pcsx2"
; The game: the boot executable it extracts from the disc, and its logs.
Type: files; Name: "{app}\cache\SLUS_214.19"
Type: files; Name: "{app}\cache\SLES_541.85"
Type: files; Name: "{app}\last-run.log"
Type: files; Name: "{app}\ps2_log.txt"
Type: files; Name: "{app}\imgui.ini"
Type: filesandordirs; Name: "{app}\logs"
Type: filesandordirs; Name: "{app}\ps2_debug_dumps"
Type: dirifempty; Name: "{app}\cache"
Type: dirifempty; Name: "{app}\textures"
Type: dirifempty; Name: "{app}\movies_hd"
Type: dirifempty; Name: "{app}"

[Code]
var
  IsoPage: TInputFileWizardPage;
  CheckPage: TOutputMsgMemoWizardPage;
  CheckResult: Integer;

procedure InitializeWizard;
begin
  IsoPage := CreateInputFilePage(wpSelectDir,
    'Your game disc',
    'Where is your Dirge of Cerberus disc image?',
    'The port is built on this PC from your own copy of the US disc (SLUS-21419), as an uncompressed .iso. ' +
    'It reads the disc where it is; nothing is copied or sent anywhere. You can also choose it later in the launcher.');
  IsoPage.Add('Disc image:', 'Disc images (*.iso)|*.iso|All files|*.*', '.iso');

  CheckPage := CreateOutputMsgMemoPage(wpInstalling,
    'Hardware check',
    'Can this PC run DoC Recomp?',
    'The launcher checked this PC. The game is built from your disc the first time you start it.',
    '');
  CheckResult := -1;
end;

// settings.ini of an earlier install: its disc, so an upgrade need not ask again.
function PreviousIso(Dir: String): String;
var
  Lines: TArrayOfString;
  I: Integer;
  L: String;
begin
  Result := '';
  if LoadStringsFromFile(AddBackslash(Dir) + 'settings.ini', Lines) then
    for I := 0 to GetArrayLength(Lines) - 1 do
    begin
      L := Trim(Lines[I]);
      if Pos('iso=', L) = 1 then
        Result := Trim(Copy(L, 5, Length(L)));
    end;
end;

procedure CurPageChanged(CurPageID: Integer);
var
  Prev: String;
begin
  if (CurPageID = IsoPage.ID) and (IsoPage.Values[0] = '') then
  begin
    Prev := PreviousIso(WizardDirValue);
    if (Prev <> '') and FileExists(Prev) then
      IsoPage.Values[0] := Prev;
  end;
end;

function GetIsoPath(Param: String): String;
begin
  Result := IsoPage.Values[0];
end;

// Only a disc that settings.ini does not have yet: an upgrade would add the same line a second time.
function IsoChosen: Boolean;
begin
  Result := (IsoPage.Values[0] <> '') and FileExists(IsoPage.Values[0]) and
            (CompareText(IsoPage.Values[0], PreviousIso(ExpandConstant('{app}'))) <> 0);
end;

function CanRun: Boolean;
begin
  Result := CheckResult <> 2;
end;

// Started by the launcher's update (launcher\doc_launcher.cpp, startInstaller).
function FromLauncher: Boolean;
begin
  Result := ExpandConstant('{param:UPDATED|0}') = '1';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  // A quick check only; the launcher checks the disc properly (the boot executable's SHA-256).
  if (CurPageID = IsoPage.ID) and (IsoPage.Values[0] <> '') and not FileExists(IsoPage.Values[0]) then
  begin
    MsgBox('That file does not exist. Choose your .iso, or leave the box empty to choose it later.', mbError, MB_OK);
    Result := False;
  end;
  // An update over a built game (the playtester's ask, stop 77): the game is rebuilt from the disc at the next start,
  // so say so and let the player back out. Saves and settings are kept either way.
  // The launcher's own update asked this before it downloaded.
  if (CurPageID = wpReady) and not FromLauncher and FileExists(AddBackslash(WizardDirValue) + 'doc_recomp.exe') then
    Result := MsgBox('DoC Recomp is already installed in this folder. Installing this version means the game has to ' +
                     'be rebuilt from your disc the next time you start it (a few minutes; the launcher shows the ' +
                     'progress). Your saves, settings, texture packs and HD movies are kept.' + #13#10#13#10 +
                     'Continue with the update?', mbConfirmation, MB_YESNO) = IDYES;
end;

// After the files are copied: DoC Recomp.exe --check --report <file> (exit 0 ok, 1 warnings, 2 cannot run).
procedure RunHardwareCheck;
var
  Report: String;
  Lines: TArrayOfString;
  Text, L: String;
  I: Integer;
begin
  Report :=ExpandConstant('{tmp}\hardware_check.txt');
  WizardForm.StatusLabel.Caption := 'Checking this PC...';
  if not Exec(ExpandConstant('{app}\{#LauncherExe}'), '--check --report "' + Report + '"', ExpandConstant('{app}'),
              SW_HIDE, ewWaitUntilTerminated, CheckResult) then
    CheckResult := -1;
  // As RTF, so the text is light on the dark page (plain text stays black under the dark style; the playtester:
  // too hard to read), in the settings window's off-white. Each item's level is a mark instead of a word (the
  // playtester's ask): a green tick for OK, an amber ! for a warning, a red cross for a problem, and the line in
  // coral when it is not OK. The first line repeats the result already shown above the box, so it is left out.
  Text := '';
  if LoadStringsFromFile(Report, Lines) then
    for I := 1 to GetArrayLength(Lines) - 1 do
    begin
      L := Lines[I];
      StringChangeEx(L, '\', '\\', True);
      StringChangeEx(L, '{', '\{', True);
      StringChangeEx(L, '}', '\}', True);
      if Pos('OK ', L) = 1 then
        L := '{\f1\cf3 \u10004?}\tab ' + Trim(Copy(L, 4, Length(L)))
      else if Pos('WARNING ', L) = 1 then
        L := '{\f0\b\cf4 !}\tab \cf2 ' + Trim(Copy(L, 9, Length(L))) + '\cf1 '
      else if Pos('PROBLEM ', L) = 1 then
        L := '{\f1\cf5 \u10008?}\tab \cf2 ' + Trim(Copy(L, 9, Length(L))) + '\cf1 '
      else if Trim(L) <> '' then
        L := '\tab ' + Trim(L); // a note under an item
      Text := Text + L + '\par ';
    end;
  case CheckResult of
    0: CheckPage.SubCaptionLabel.Caption := 'This PC can run DoC Recomp.';
    1: CheckPage.SubCaptionLabel.Caption :=
         'This PC should run DoC Recomp, but it is below what has been tried. See the warnings below.';
    2: CheckPage.SubCaptionLabel.Caption :=
         'This PC cannot run DoC Recomp, for the reasons below. The files are installed, but the game will not be built.';
  else
    CheckPage.SubCaptionLabel.Caption := 'The hardware check did not run. The launcher checks again when it starts.';
  end;
  if Text = '' then
    Text := 'No report.';
  CheckPage.RichEditViewer.UseRichEdit := True;
  // Colours: 1 text, 2 coral (a line that is not OK), 3 green tick, 4 amber !, 5 red cross.
  CheckPage.RichEditViewer.RTFText := '{\rtf1\ansi\deff0{\fonttbl{\f0 Segoe UI;}{\f1 Segoe UI Symbol;}}' +
    '{\colortbl;\red234\green228\blue222;\red222\green108\blue84;\red96\green200\blue110;' +
    '\red216\green178\blue76;\red232\green64\blue56;}\f0\fs20\cf1\tx400 ' + Text + '}';
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    RunHardwareCheck;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  // Not on a silent uninstall (stop 81): MsgBox shows even then, and Quiver Launcher, which uninstalls silently, puts the
  // whole folder in the Recycle Bin afterwards, so "No" would not keep anything. A silent uninstall keeps the saves.
  if (CurUninstallStep = usPostUninstall) and not UninstallSilent then
    if DirExists(ExpandConstant('{app}')) then
      if MsgBox('Your saves, settings, texture packs and HD movies are still in' + #13#10 +
                ExpandConstant('{app}') + #13#10#13#10 + 'Delete them too?',
                mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(ExpandConstant('{app}'), True, True, True);
end;
