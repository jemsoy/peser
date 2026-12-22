[Setup]
AppId=com.jemsii.peser
AppName=PESER
AppVersion={#Version}
AppPublisher=Jemsii
DefaultDirName={commoncf64}\VST3\PESER.vst3
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=.
OutputBaseFilename=PESER-Setup
UninstallFilesDir={commonappdata}\Jemsii\PESER

[Files]
Source: "build\Peser_artefacts\Release\VST3\PESER.vst3\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
