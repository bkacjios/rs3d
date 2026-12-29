; The Windows installer (NSIS 3): "cmake --build <build dir> --target installer". See docs/building.md.
;
; It holds the standalone EXE and nothing of the game's data files: those are copied from the player's own installed copy
; (Steam, GOG or the CD's), which it looks for and which stays as it is. Everything goes into a folder of the user's own, so
; no administrator is needed and the game can write its saves and rogue_re.ini next to the EXE.
;
;   makensis -DEXE=<the EXE> -DOUT=<setup.exe> rogue_re.nsi
;   setup.exe /S [/GAME=<the game's folder>] [/D=<where to>]     unattended; /D last and without quotes

Unicode true
!include MUI2.nsh
!include LogicLib.nsh
!include FileFunc.nsh

!define NAME "Rogue Squadron RE"
!define EXE_NAME "Rogue Squadron RE.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${NAME}"

Name "${NAME}"
OutFile "${OUT}"
RequestExecutionLevel user
SetCompressor zlib                      ; plain: scanners can look inside
InstallDir "$LOCALAPPDATA\Programs\${NAME}"
InstallDirRegKey HKCU "${UNINST_KEY}" "InstallLocation"
ShowInstDetails show

VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "${NAME}"
VIAddVersionKey "FileDescription" "${NAME} setup"
VIAddVersionKey "FileVersion" "1.0.0.0"
VIAddVersionKey "LegalCopyright" "Needs an installed copy of the original game"

Var GameDir     ; the player's copy: the folder with BUNDLE.000 and DATA
Var Found       ; CheckGame's result

; ---- pages ----

!define MUI_ABORTWARNING

!define MUI_PAGE_HEADER_TEXT "Your copy of the game"
!define MUI_PAGE_HEADER_SUBTEXT "Star Wars: Rogue Squadron 3D has to be installed already."
!define MUI_DIRECTORYPAGE_TEXT_TOP "Setup copies the game's data from your own copy (Steam, GOG or CD). Choose the folder it is installed in. That copy is not changed."
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "The game's folder"
!define MUI_DIRECTORYPAGE_VARIABLE $GameDir
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE GameLeave
!insertmacro MUI_PAGE_DIRECTORY

!define MUI_PAGE_CUSTOMFUNCTION_LEAVE InstLeave
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE_NAME}"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; ---- the player's copy ----

; Is $R0, or ROGUE in it, the game's folder? Then $Found is 1 and $GameDir that folder.
Function CheckGame
    StrCpy $Found 0
    ${If} $R0 == ""
        Return
    ${EndIf}
    ${If} ${FileExists} "$R0\ROGUE\BUNDLE.000"
        StrCpy $R0 "$R0\ROGUE"
    ${EndIf}
    ${If} ${FileExists} "$R0\BUNDLE.000"
    ${AndIf} ${FileExists} "$R0\DATA\BUNDLE.001"
    ${AndIf} ${FileExists} "$R0\DATA\OUT\DATA.DAT"
        GetFullPathName $GameDir "$R0"
        StrCpy $Found 1
    ${EndIf}
FunctionEnd

Function FindGame
    ; next to the setup, as a folder ROGUE: for a computer without the game
    StrCpy $R0 $EXEDIR
    Call CheckGame
    ${If} $Found = 1
        Return
    ${EndIf}
    SetRegView 32
    ; what the original's setup, Steam's and GOG's included, writes
    ReadRegStr $R0 HKLM "SOFTWARE\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0" "Install Path"
    Call CheckGame
    ${If} $Found = 0
        SetRegView 64
        ReadRegStr $R0 HKLM "SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 455910" "InstallLocation"
        SetRegView 32
        Call CheckGame
    ${EndIf}
    ${If} $Found = 0
        ReadRegStr $R0 HKLM "SOFTWARE\Valve\Steam" "InstallPath"
        ${If} $R0 != ""
            StrCpy $R0 "$R0\steamapps\common\RogueSquadron"
            Call CheckGame
        ${EndIf}
    ${EndIf}
    ${If} $Found = 0      ; any of GOG's games that has the files
        StrCpy $R1 0
        ${Do}
            EnumRegKey $R2 HKLM "SOFTWARE\GOG.com\Games" $R1
            ${If} $R2 == ""
                ${ExitDo}
            ${EndIf}
            ReadRegStr $R0 HKLM "SOFTWARE\GOG.com\Games\$R2" "path"
            Call CheckGame
            IntOp $R1 $R1 + 1
        ${LoopUntil} $Found = 1
    ${EndIf}
    SetRegView default
FunctionEnd

Function .onInit
    ${GetParameters} $R3
    ClearErrors
    ${GetOptions} $R3 "/GAME=" $R0
    ${If} ${Errors}
        Call FindGame
    ${Else}
        Call CheckGame
    ${EndIf}
    ${If} ${Silent}
        ${If} $Found = 0
            SetErrorLevel 3     ; no copy of the game
            Abort
        ${EndIf}
        Call SameFolder
        ${If} $Found = 0
            SetErrorLevel 4     ; into the player's copy
            Abort
        ${EndIf}
    ${EndIf}
FunctionEnd

Function GameLeave
    StrCpy $R0 $GameDir
    Call CheckGame
    ${If} $Found = 0
        MessageBox MB_OK|MB_ICONEXCLAMATION "The game is not in this folder: it has BUNDLE.000 and a DATA folder in it. With Steam that is steamapps\common\RogueSquadron."
        Abort
    ${EndIf}
FunctionEnd

; $Found 0 if $INSTDIR is the player's copy: the uninstaller would take its data away.
Function SameFolder
    StrCpy $Found 1
    ${If} ${FileExists} "$INSTDIR\*.*"
        GetFullPathName $R0 "$INSTDIR"
    ${Else}
        StrCpy $R0 $INSTDIR
    ${EndIf}
    ${If} $R0 == $GameDir      ; case does not matter
        StrCpy $Found 0
    ${EndIf}
FunctionEnd

Function InstLeave
    Call SameFolder
    ${If} $Found = 0
        MessageBox MB_OK|MB_ICONEXCLAMATION "This is your copy of the original game. Choose another folder."
        Abort
    ${EndIf}
FunctionEnd

; ---- install ----

!macro CopyData dir file
    SetFileAttributes "$INSTDIR\${dir}${file}" NORMAL
    ClearErrors
    CopyFiles /SILENT "$GameDir\${dir}${file}" "$INSTDIR\${dir}${file}"
    ${If} ${Errors}
        DetailPrint "Cannot copy ${dir}${file}"
        SetErrorLevel 5
        Abort "Cannot copy ${dir}${file} from $GameDir"
    ${EndIf}
!macroend

Section "${NAME}" SecGame
    SectionIn RO
    AddSize 64500             ; the game's data
    SetOutPath "$INSTDIR"
    File "/oname=${EXE_NAME}" "${EXE}"
    CreateDirectory "$INSTDIR\DATA\OUT"
    CreateDirectory "$INSTDIR\PlayerProfiles\Backup"
    DetailPrint "Copying the game's data from $GameDir"
    !insertmacro CopyData "" "BUNDLE.000"
    !insertmacro CopyData "" "BUNDLE.001"
    !insertmacro CopyData "" "BUNDLE.002"
    !insertmacro CopyData "" "BUNDLE.003"
    !insertmacro CopyData "DATA\" "BUNDLE.000"
    !insertmacro CopyData "DATA\" "BUNDLE.001"
    !insertmacro CopyData "DATA\OUT\" "DATA.DAT"
    !insertmacro CopyData "DATA\OUT\" "DATA.HDR"

    ; The TIE Advanced is a mod (docs\mods.md)
    SetOutPath "$INSTDIR\mods\tie_advanced\data\imp_stuff"
    File "..\..\mods\tie_advanced\data\imp_stuff\tieadvanced_HMT"
    File "..\..\mods\tie_advanced\data\imp_stuff\tieadvanced_HOB"
    SetOutPath "$INSTDIR\mods\tie_advanced"
    File "..\..\mods\tie_advanced\ship.ini"
    File "..\..\mods\tie_advanced\icon.tga"
    SetOutPath "$INSTDIR"

    ; Pilots and settings of the one-file build (RE_EMBED_DATA), if there are none here yet. Copied: they stay there too.
    ${If} ${FileExists} "$LOCALAPPDATA\${NAME}\PlayerProfiles\*.sav"
    ${AndIfNot} ${FileExists} "$INSTDIR\PlayerProfiles\*.sav"
        DetailPrint "Copying your pilots and settings from the one-file version"
        CopyFiles /SILENT "$LOCALAPPDATA\${NAME}\PlayerProfiles\*.*" "$INSTDIR\PlayerProfiles"
        ${IfNot} ${FileExists} "$INSTDIR\rogue_re.ini"
            CopyFiles /SILENT "$LOCALAPPDATA\${NAME}\rogue_re.ini" "$INSTDIR"
        ${EndIf}
    ${EndIf}

    CreateShortcut "$SMPROGRAMS\${NAME}.lnk" "$INSTDIR\${EXE_NAME}"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${NAME}"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${EXE_NAME}"
    WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
    ${GetSize} "$INSTDIR" "/S=0K" $R0 $R1 $R2
    WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" $R0
SectionEnd

Section /o "Shortcut on the desktop" SecDesktop
    SetOutPath "$INSTDIR"
    CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\${EXE_NAME}"
SectionEnd

; ---- uninstall: what setup put there; the pilots and settings stay ----

Section "Uninstall"
    ${IfNot} ${FileExists} "$INSTDIR\${EXE_NAME}"
        Abort "${NAME} is not in $INSTDIR"
    ${EndIf}
    ClearErrors
    Delete "$INSTDIR\${EXE_NAME}"
    ${If} ${Errors}
        Abort "Close the game first."
    ${EndIf}
    Delete "$INSTDIR\BUNDLE.000"
    Delete "$INSTDIR\BUNDLE.001"
    Delete "$INSTDIR\BUNDLE.002"
    Delete "$INSTDIR\BUNDLE.003"
    Delete "$INSTDIR\DATA\BUNDLE.000"
    Delete "$INSTDIR\DATA\BUNDLE.001"
    Delete "$INSTDIR\DATA\OUT\DATA.DAT"
    Delete "$INSTDIR\DATA\OUT\DATA.HDR"
    Delete "$INSTDIR\mods\tie_advanced\data\imp_stuff\tieadvanced_HMT"
    Delete "$INSTDIR\mods\tie_advanced\data\imp_stuff\tieadvanced_HOB"
    Delete "$INSTDIR\mods\tie_advanced\ship.ini"
    Delete "$INSTDIR\mods\tie_advanced\icon.tga"
    RMDir "$INSTDIR\mods\tie_advanced\data\imp_stuff"
    RMDir "$INSTDIR\mods\tie_advanced\data"
    RMDir "$INSTDIR\mods\tie_advanced"
    RMDir "$INSTDIR\mods"
    Delete "$INSTDIR\rogue_re.log"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR\DATA\OUT"           ; only empty folders go
    RMDir "$INSTDIR\DATA"
    RMDir "$INSTDIR\PlayerProfiles\Backup"
    RMDir "$INSTDIR\PlayerProfiles"
    SetOutPath "$TEMP"
    RMDir "$INSTDIR"
    Delete "$SMPROGRAMS\${NAME}.lnk"
    Delete "$DESKTOP\${NAME}.lnk"
    DeleteRegKey HKCU "${UNINST_KEY}"
    ${If} ${FileExists} "$INSTDIR\PlayerProfiles"
        DetailPrint "Your pilots and settings are still in $INSTDIR"
    ${EndIf}
SectionEnd
