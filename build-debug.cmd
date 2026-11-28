@echo off
setlocal
set "MSBUILD=C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe"
set "PROJ=D:\DiveGram\tdesktop\out\Telegram\Telegram.vcxproj"

echo ============================================
echo  DiveGram Debug x64
echo  started %DATE% %TIME%
echo ============================================
echo.

"%MSBUILD%" "%PROJ%" /t:Build /p:Configuration=Debug /p:Platform=x64 /m:16 /p:CL_MPCount=10 /nologo /v:m

set "RC=%ERRORLEVEL%"
echo.
echo ============================================
echo  finished %DATE% %TIME%   exit code %RC%
echo ============================================
pause
exit /b %RC%
