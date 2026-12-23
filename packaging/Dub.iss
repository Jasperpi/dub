; Inno Setup script for Dub-Setup-windows.exe: the Dub app, the VST3 and CLAP
; plug-ins and Dub Mini, in one installer. .github/workflows/windows.yml first
; collects those into the folder it passes as Stage:
;   iscc /DStage=C:\path\to\stage /DVersion=1.3.0 packaging\Dub.iss
#ifndef Stage
  #error Pass /DStage=folder
#endif
#ifndef Version
  #define Version "0.0.0"
#endif

[Setup]
AppId={{6E1B7E0C-5B0E-4C55-9B0B-2D7C0F4C1D9A}
AppName=Dub
AppVersion={#Version}
AppPublisher=Jasper Meller
AppPublisherURL=https://github.com/Jasperpi/dub
DefaultDirName={autopf}\Dub
DisableProgramGroupPage=yes
DisableDirPage=yes
; Every DAW scans Common Files\VST3; only an administrator can write there.
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
SetupIconFile=Dub.ico
UninstallDisplayIcon={app}\Dub.exe
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputDir=.
OutputBaseFilename=Dub-Setup-windows

[Types]
Name: "full"; Description: "Everything"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "app"; Description: "Dub (the plug-ins need it)"; Types: full custom; Flags: fixed
Name: "vst3"; Description: "VST3 plug-ins (Waveform, Ableton Live, FL Studio, Cubase, Reaper...)"; Types: full
Name: "clap"; Description: "CLAP plug-ins (Bitwig, Reaper, FL Studio)"; Types: full
Name: "mini"; Description: "Dub Mini, a small window to keep beside a video editor"; Types: full

[InstallDelete]
; An update replaces the app's libraries rather than mixing two versions.
Type: filesandordirs; Name: "{app}\_internal"

[Files]
Source: "{#Stage}\Dub\*"; DestDir: "{app}"; Components: app; Flags: ignoreversion recursesubdirs
Source: "{#Stage}\Dub Mini.exe"; DestDir: "{app}"; Components: mini; Flags: ignoreversion
Source: "{#Stage}\Dub.vst3\*"; DestDir: "{commoncf}\VST3\Dub.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs
Source: "{#Stage}\Dub FX.vst3\*"; DestDir: "{commoncf}\VST3\Dub FX.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs
Source: "{#Stage}\*.clap"; DestDir: "{commoncf}\CLAP"; Components: clap; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Dub"; Filename: "{app}\Dub.exe"
Name: "{autoprograms}\Dub Mini"; Filename: "{app}\Dub Mini.exe"; Components: mini

[Run]
Filename: "{tmp}\webview2.exe"; Parameters: "/silent /install"; StatusMsg: "Installing Microsoft's WebView2, which draws Dub's window..."; Check: FetchWebView2
Filename: "{app}\Dub.exe"; Description: "Open Dub"; Flags: postinstall nowait skipifsilent

[Code]
const
  WebView2Key = 'Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';

function HasWebView2: Boolean;
var
  V: String;
begin
  Result := (RegQueryStringValue(HKLM32, 'SOFTWARE\' + WebView2Key, 'pv', V)
             or RegQueryStringValue(HKCU, 'SOFTWARE\' + WebView2Key, 'pv', V))
            and (V <> '') and (V <> '0.0.0.0');
end;

// Windows 11 and most of Windows 10 have it already.
function FetchWebView2: Boolean;
begin
  Result := False;
  if HasWebView2 then
    Exit;
  try
    DownloadTemporaryFile('https://go.microsoft.com/fwlink/p/?LinkId=2124703', 'webview2.exe', '', nil);
    Result := True;
  except
    SuppressibleMsgBox('Dub needs Microsoft Edge WebView2, and it couldn''t be downloaded. ' +
      'Install it from https://developer.microsoft.com/microsoft-edge/webview2/ and then open Dub.',
      mbInformation, MB_OK, IDOK);
  end;
end;
