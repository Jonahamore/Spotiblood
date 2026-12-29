@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
 for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
)
if not defined VSCMD_VER call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
if not exist ..\out mkdir ..\out
rc /nologo /fo ..\out\player.res player.rc || exit /b 1
cl /nologo /utf-8 /MT /EHsc /std:c++20 /O2 /W3 /Gw /Gy /permissive- /MP /Fo..\out\ main.cpp media.cpp ..\out\player.res /link /out:..\out\Spotiblood.exe /opt:ref /opt:icf /subsystem:windows /dynamicbase /nxcompat user32.lib gdi32.lib windowsapp.lib uuid.lib ole32.lib shell32.lib comdlg32.lib shlwapi.lib d2d1.lib dwrite.lib dwmapi.lib windowscodecs.lib propsys.lib mfplat.lib mfreadwrite.lib mfuuid.lib winmm.lib winhttp.lib ws2_32.lib bcrypt.lib crypt32.lib
