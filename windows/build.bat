@echo off
cd /d "%~dp0"
set LITE=0
if /i "%1"=="lite" set LITE=1
set LOG=build_log.txt
echo Build started %date% %time%> %LOG%

where g++ >nul 2>&1
if errorlevel 1 (
  echo [X] g++ not found. Install MinGW-w64 and add it to PATH.
  pause
  exit /b 1
)
where windres >nul 2>&1
if errorlevel 1 (
  echo [X] windres not found. It ships with MinGW-w64.
  pause
  exit /b 1
)
if not exist deps mkdir deps

REM ---------- use tools already placed next to build.bat ----------
if exist yt-dlp.exe if not exist deps\yt-dlp.exe copy /y yt-dlp.exe deps\yt-dlp.exe >nul
if exist ffmpeg.exe if not exist deps\ffmpeg.exe copy /y ffmpeg.exe deps\ffmpeg.exe >nul
if exist ffprobe.exe if not exist deps\ffprobe.exe copy /y ffprobe.exe deps\ffprobe.exe >nul
if exist aria2c.exe if not exist deps\aria2c.exe copy /y aria2c.exe deps\aria2c.exe >nul

REM ---------- 1) Build the separate uninstaller ----------
echo [1/3] Building Uninstall.exe ...
echo 1 ICON "app.ico"> uninst.rc
windres uninst.rc -O coff -o uninst_res.o >> %LOG% 2>&1
if errorlevel 1 goto fail
g++ -std=c++17 -O2 -municode -mwindows -static -o deps\Uninstall.exe uninstall.cpp uninst_res.o -lshell32 -ladvapi32 -lole32 -luuid >> %LOG% 2>&1
if errorlevel 1 goto fail

REM ---------- 2) Tools to embed ----------
if "%LITE%"=="1" goto skiptools
echo [2/3] Preparing tools to embed ...
call :getdeps
if errorlevel 1 goto fail
goto tools_done
:skiptools
echo [2/3] Lite build: tools will be downloaded on first run.
:tools_done

REM ---------- 3) Resource script + main program ----------
echo 1 ICON "app.ico"> res.rc
echo 105 RCDATA "deps/Uninstall.exe">> res.rc
if "%LITE%"=="1" goto rc_done
echo 101 RCDATA "deps/yt-dlp.exe">> res.rc
echo 102 RCDATA "deps/ffmpeg.exe">> res.rc
if exist deps\ffprobe.exe echo 103 RCDATA "deps/ffprobe.exe">> res.rc
if exist deps\aria2c.exe echo 104 RCDATA "deps/aria2c.exe">> res.rc
:rc_done
echo [3/3] Building YtDlpPro.exe ...
windres res.rc -O coff -o res.o >> %LOG% 2>&1
if errorlevel 1 goto fail
g++ -std=c++17 -O2 -municode -mwindows -static -o YtDlpPro.exe app.cpp res.o -lgdi32 -luser32 -lshell32 -lole32 -loleaut32 -luuid -ladvapi32 -liphlpapi -lbcrypt >> %LOG% 2>&1
if errorlevel 1 goto fail
echo.
echo [OK] YtDlpPro.exe is ready (everything is inside this single file).
pause
exit /b 0

:fail
echo.
echo [X] Build failed. Messages from the failing step:
echo ------------------------------------------------------------
type %LOG%
echo ------------------------------------------------------------
echo (the same text is saved in build_log.txt)
pause
exit /b 1

:getdeps
if not exist deps\yt-dlp.exe (
  echo   - downloading yt-dlp.exe
  call :fetch deps\yt-dlp.exe https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe https://github.com/yt-dlp/yt-dlp/releases/latest/download/SHA2-256SUMS yt-dlp.exe
  if errorlevel 1 exit /b 1
)
if not exist deps\ffmpeg.exe (
  echo   - downloading ffmpeg ^(about 80 MB^)
  call :fetch deps\ffmpeg.zip https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip.sha256
  if errorlevel 1 exit /b 1
  if exist deps\tmp rmdir /s /q deps\tmp
  mkdir deps\tmp
  tar -xf deps\ffmpeg.zip -C deps\tmp
  for /d %%D in (deps\tmp\*) do (
    copy /y "%%D\bin\ffmpeg.exe" deps\ffmpeg.exe >nul
    copy /y "%%D\bin\ffprobe.exe" deps\ffprobe.exe >nul
  )
  rmdir /s /q deps\tmp
  del deps\ffmpeg.zip >nul 2>&1
  if not exist deps\ffmpeg.exe exit /b 1
)
if not exist deps\aria2c.exe (
  echo   - downloading aria2c ^(optional^)
  call :fetch deps\aria2.zip https://github.com/aria2/aria2/releases/download/release-1.37.0/aria2-1.37.0-win-64bit-build1.zip 67d015301eef0b612191212d564c5bb0a14b5b9c4796b76454276a4d28d9b288
  if not errorlevel 1 (
    if exist deps\tmp2 rmdir /s /q deps\tmp2
    mkdir deps\tmp2
    tar -xf deps\aria2.zip -C deps\tmp2
    for /d %%D in (deps\tmp2\*) do copy /y "%%D\aria2c.exe" deps\aria2c.exe >nul
    rmdir /s /q deps\tmp2
  )
  del deps\aria2.zip >nul 2>&1
)
exit /b 0

REM ---------- fetch: file url sum-url-or-hash [name] ----------
:fetch
set CURLOPT=-#
if defined CI set CURLOPT=--silent --show-error
curl -L --fail %CURLOPT% -o "%~1" "%~2"
if errorlevel 1 goto fetch_bad
echo   verifying SHA-256 ...
powershell -NoProfile -ExecutionPolicy Bypass -File verify.ps1 "%~1" "%~3" "%~4" >> %LOG% 2>&1
if errorlevel 1 goto fetch_bad
exit /b 0
:fetch_bad
del "%~1" >nul 2>&1
exit /b 1
