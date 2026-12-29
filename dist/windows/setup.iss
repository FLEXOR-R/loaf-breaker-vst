; LOAF BREAKER VST for Windows: the installer (28 Dec 2026), made by Inno Setup 6.7 (on GitHub's Windows machines), from the very folder the zip is made of:
;   ISCC /DName="LOAF BREAKER" /DNumber=0.9.139 /DTest="TEST 175" /DBuild=175 /DSrc=C:\..\FOLDER /DReadme=C:\..\README.txt /DOut=C:\.. /DOutName=LOAF-BREAKER-VST-0.9.139-test175-Windows-Setup setup.iss
; Not signed. The plugin goes in the folder every DAW reads, {autocf}\VST3: for everybody on the PC (an administrator's OK), or for one person without it. The program without a
; DAW, the README and the licences go in {app}, with the uninstaller. Nothing of the player's is ever touched: Documents\LOAF BREAKER, %APPDATA%\LOAF BREAKER.
; An older one, put there by hand from a zip or by this installer, makes way for the new one: never two. dist/windows/try.sh tries all of it.
#ifndef Name
  #error Name, Number, Src, Readme, Out and OutName are to be given: see above
#endif
#ifndef Test
  #define Test ""
#endif
#ifndef Build
  #define Build "0"
#endif
#if Name == "LOAF BREAKER"
  #define Id "F205377D-396C-4002-8DD9-8258EE60ECCD"
#else
  #define Id "E8EC2B49-9217-442B-9CC3-329EE5A7CCA1"
#endif
; (these two never change: an update finds the older one by them, and the two editions stay apart)
#define Guid "{" + Id + "}"
#define IdText "{" + Guid
#define Label Trim(Number + " " + Test)

[Setup]
AppId={#IdText}
AppName={#Name}
AppVersion={#Label}
AppVerName={#Name} VST {#Label}
AppPublisher=FLEXOR
AppPublisherURL=https://flexor-r.github.io/loaf-breaker/
AppSupportURL=https://github.com/FLEXOR-R/loaf-breaker-vst/issues
AppUpdatesURL=https://github.com/FLEXOR-R/loaf-breaker-vst/releases/latest
VersionInfoVersion={#Number}.{#Build}
UninstallDisplayName={#Name} VST
UninstallDisplayIcon={app}\{#Name}.ico
OutputDir={#Out}
OutputBaseFilename={#OutName}
DefaultDirName={autopf}\{#Name}
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=no
; asked each time: who chose "only for me" and whose DAW doesn't look there must be able to choose again
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
UsePreviousPrivileges=no
; (one line of the script looks in the user's own plugin folder: Older)
UsedUserAreasWarning=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; a DAW is never closed by the installer: it may hold a project not saved. Free() asks for it instead
CloseApplications=no
Compression=lzma2/max
SolidCompression=yes
LZMAUseSeparateProcess=yes
WizardStyle=modern dark
WizardSmallImageFile=..\..\plugin\Resources\icon_small.png
WizardImageFile=side.png
SetupIconFile=icon.ico

[Types]
Name: "whole"; Description: "Everything"
Name: "some"; Description: "What I tick"; Flags: iscustom

[Components]
Name: "vst3"; Description: "The plugin, for your DAW (VST3)"; Types: whole some
Name: "alone"; Description: "The program that runs on its own, without a DAW"; Types: whole

[Tasks]
Name: "desk"; Description: "An icon on the desktop"; Components: alone; Flags: unchecked

[InstallDelete]
; (unticked in an update: it goes)
Type: files; Name: "{app}\{#Name}.exe"; Components: not alone
Type: files; Name: "{app}\lbcore.dll"; Components: not alone
Type: files; Name: "{app}\breaks.bank"; Components: not alone
Type: files; Name: "{app}\breaks.index"; Components: not alone
Type: files; Name: "{autoprograms}\{#Name}.lnk"; Components: not alone
Type: files; Name: "{autodesktop}\{#Name}.lnk"; Components: not alone

[Files]
Source: "{#Src}\VST3\{#Name}.vst3\*"; DestDir: "{autocf}\VST3\{#Name}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Src}\Standalone\{#Name}.exe"; DestDir: "{app}"; Components: alone; Flags: ignoreversion
; (the core and the breaks are the plugin's: taken from there again, they are in the installer once)
Source: "{#Src}\VST3\{#Name}.vst3\Contents\x86_64-win\lbcore.dll"; DestDir: "{app}"; Components: alone; Flags: ignoreversion
Source: "{#Src}\VST3\{#Name}.vst3\Contents\Resources\breaks.*"; DestDir: "{app}"; Components: alone; Flags: ignoreversion
Source: "{#Readme}"; DestDir: "{app}"; DestName: "README.txt"; Flags: ignoreversion
Source: "{#Src}\THIRD-PARTY.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "icon.ico"; DestDir: "{app}"; DestName: "{#Name}.ico"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Name}.exe"; IconFilename: "{app}\{#Name}.ico"; Components: alone
Name: "{autodesktop}\{#Name}"; Filename: "{app}\{#Name}.exe"; IconFilename: "{app}\{#Name}.ico"; Tasks: desk

[Run]
Filename: "{app}\{#Name}.exe"; Description: "Start {#Name} on its own"; Components: alone; Flags: postinstall nowait skipifsilent unchecked
Filename: "{app}\README.txt"; Description: "Read how it works"; Flags: postinstall shellexec skipifsilent unchecked

[Messages]
PrivilegesRequiredOverrideInstruction=Who is it for?
PrivilegesRequiredOverrideText1=%1 goes in the plugin folder of the whole PC, which every DAW reads (Windows asks for an administrator's OK), or in yours alone.
PrivilegesRequiredOverrideAllUsersRecommended=&Everybody on this PC (recommended)
PrivilegesRequiredOverrideCurrentUser=Only &me, without an administrator (some DAWs don't look there)
SelectComponentsLabel2=Tick what you want. What you untick is taken off if it was there.
FinishedLabelNoIcons=In your DAW, scan the plugins again: [name] is under FLEXOR.%nIn Ableton Live: Options, Preferences, Plug-Ins, Use VST3 Plug-In System Folders On, then Rescan.
FinishedLabel=In your DAW, scan the plugins again: [name] is under FLEXOR.%nIn Ableton Live: Options, Preferences, Plug-Ins, Use VST3 Plug-In System Folders On, then Rescan.
FinishedHeadingLabel=[name] is installed
ClickFinish=Your kicks, presets and projects are as they were.
ConfirmUninstall=Take %1 off this PC?%n%nYour own things stay: Documents\LOAF BREAKER (kicks, presets, FM-1 backups), your projects and your settings.
UninstalledAll=%1 is off this PC. Your own things are still in Documents\LOAF BREAKER.

[Code]
const
  Entry = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#Guid}_is1';

var
  Aside: TStringList;       // older plugins renamed while the new one goes in: put back if it doesn't

function Plugin(const Common: String): String;
begin
  Result := AddBackslash(Common) + 'VST3\{#Name}.vst3';
end;

function There(const Path: String): Boolean;
begin
  Result := DirExists(Path) or FileExists(Path);
end;

// every {#Name}.vst3 in a VST3 folder: in it, or one folder down (VST3\FLEXOR\..), where some sort theirs
procedure Older(const Common: String; Found: TStringList);
var
  F: TFindRec;
  D: String;
begin
  if There(Plugin(Common)) then
    Found.Add(Plugin(Common));
  D := AddBackslash(Common) + 'VST3\';
  if FindFirst(D + '*', F) then
  try
    repeat
      if (F.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0) and (F.Name <> '.') and (F.Name <> '..')
        and (CompareText(ExtractFileExt(F.Name), '.vst3') <> 0) and There(D + F.Name + '\{#Name}.vst3') then
        Found.Add(D + F.Name + '\{#Name}.vst3');
    until not FindNext(F);
  finally
    FindClose(F);
  end;
end;

// a program Windows has open can't be written to
function Held(const Path: String): Boolean;
var
  F: TFileStream;
begin
  Result := False;
  if FileExists(Path) then
  try
    F := TFileStream.Create(Path, fmOpenReadWrite or fmShareExclusive);
    F.Free;
  except
    Result := True;
  end;
end;

// the player shuts what has it open, and tries again; False: they would rather not now
function Free(const Path: String): Boolean;
begin
  Result := True;
  while Result and Held(Path) do
    Result := SuppressibleMsgBox('{#Name} is open, in your DAW or on its own.' #13#10#13#10 'Save your project, close it, then click Retry.', mbError, MB_RETRYCANCEL, IDCANCEL) = IDRETRY;
end;

function Binary(const Bundle: String): String;
begin
  Result := Bundle;
  if DirExists(Bundle) then
    Result := Bundle + '\Contents\x86_64-win\{#Name}.vst3';
end;

// the older ones back as they were
procedure PutBack;
var
  I: Integer;
begin
  for I := 0 to Aside.Count - 1 do begin
    DelTree(Aside[I], True, True, True);
    RenameFile(Aside[I] + '.old', Aside[I]);
  end;
  Aside.Clear;
end;

// the one installed the other way (for one person, for everybody) taken off by its own uninstaller; '' when it is gone
function TakenOff(const Root: Integer): String;
var
  S: String;
  R: Integer;
begin
  Result := '';
  if RegQueryStringValue(Root, Entry, 'UninstallString', S) then
    if not Exec(RemoveQuotes(S), '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, R) or (R <> 0) then
      Result := 'The {#Name} installed for you alone could not be taken off. Close your DAW, or take it off in Windows'' list of apps, then start again.';
end;

function InitializeSetup: Boolean;
var
  Old: TStringList;
begin
  Aside := TStringList.Create;
  Result := True;
  if IsAdminInstallMode then
    Exit;
  // for one person: what is there for everybody would stay beside it, and only an administrator can take it off
  Old := TStringList.Create;
  Older(ExpandConstant('{commoncf}'), Old);
  if (Old.Count > 0) or RegKeyExists(HKLM, Entry) then begin
    SuppressibleMsgBox('{#Name} is already on this PC for everybody.' #13#10#13#10 'Start this installer again and choose "Everybody on this PC": the new one takes its place.', mbInformation, MB_OK, IDOK);
    Result := False;
  end;
  Old.Free;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := (CurPageID <> wpSelectComponents) or (WizardSelectedComponents(False) <> '');
  if not Result then
    SuppressibleMsgBox('Tick at least one.', mbInformation, MB_OK, IDOK);
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := '';
  if WizardIsComponentSelected('vst3') then
    Result := Result + 'The plugin:' + NewLine + Space + Plugin(ExpandConstant('{autocf}')) + NewLine + NewLine;
  if WizardIsComponentSelected('alone') then
    Result := Result + 'The program that runs on its own:' + NewLine + Space + ExpandConstant('{app}\{#Name}.exe') + NewLine + NewLine;
  Result := Result + 'An older {#Name} there is replaced.' + NewLine + 'Your kicks, presets and projects stay as they are.';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Old: TStringList;
  I: Integer;
begin
  Result := '';
  Old := TStringList.Create;
  Older(ExpandConstant('{autocf}'), Old);
  if IsAdminInstallMode then
    Older(ExpandConstant('{usercf}'), Old);
  // nothing is touched before everything is known to be free
  for I := 0 to Old.Count - 1 do
    if (Result = '') and not Free(Binary(Old[I])) then
      Result := '{#Name} is open. Save your project, close your DAW, then install again. Nothing was changed.';
  if (Result = '') and not (Free(ExpandConstant('{app}\{#Name}.exe')) and Free(ExpandConstant('{userpf}\{#Name}\{#Name}.exe'))) then
    Result := '{#Name} is open on its own. Close it, then install again. Nothing was changed.';
  for I := 0 to Old.Count - 1 do
    if Result = '' then begin
      DelTree(Old[I] + '.old', True, True, True);
      if RenameFile(Old[I], Old[I] + '.old') then
        Aside.Add(Old[I])
      else
        Result := 'The older {#Name} can''t be replaced: something holds this folder. Close your DAW and the windows showing it, then install again.' #13#10#13#10 + Old[I];
    end;
  Old.Free;
  if (Result = '') and IsAdminInstallMode then
    Result := TakenOff(HKCU);
  if Result <> '' then
    PutBack;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  I: Integer;
begin
  if CurStep <> ssPostInstall then
    Exit;
  for I := 0 to Aside.Count - 1 do begin
    DelTree(Aside[I] + '.old', True, True, True);
    if CompareText(ExtractFileName(ExtractFileDir(Aside[I])), 'VST3') <> 0 then
      RemoveDir(ExtractFileDir(Aside[I]));       // (a folder of theirs left empty)
  end;
  Aside.Clear;
end;

procedure DeinitializeSetup;
begin
  if Aside <> nil then
    PutBack;                                     // (cancelled, or it failed on the way)
end;

function InitializeUninstall: Boolean;
begin
  Result := Free(Binary(Plugin(ExpandConstant('{autocf}')))) and Free(ExpandConstant('{app}\{#Name}.exe'));
end;
