@echo off
rem ============================================================
rem BruceLee S60 v0.52.0 - build S60v3 FP1/FP2 + Symbian Anna/Belle (.sisx)
rem   BruceLee_Lite_GCC15.sisx = Engine binary + icon + resources (~420 KB)
rem                              (copy user-supplied game data to E:\Data\BruceLee\)
rem   BruceLee_GCC15.sisx      = Optional full bundle (only built if data\ assets exist)
rem Auto-stages source to C:\bl_build (bldmake requires C: drive without spaces)
rem ============================================================

setlocal EnableExtensions

rem ===== CONFIGURATION (edit paths for your machine) ==========
set "SDK=C:\S60\devices\S60_3rd_FP2_SDK_v1.1_2"
set "SDK_OTHER=C:\S60\devices\S60_3rd_FP2_SDK_v1.1"
set "GCC15=C:\gcc-15.2.0"
set "PERL=C:\Perl\bin"

rem 1 = build target, 0 = skip
set "BUILD_GCCE343=0"
set "BUILD_GCC15=1"

rem Compiler flags (OPTION GCCE in staged BruceLee.mmp is replaced during build)
rem -O2 keeps .text.hot ~12.86 KB (fits inside 16 KB L1I on Nokia E72 ARM1176JZF-S)
rem -march=armv6 guarantees 0 ARMv6K-only instructions (runs on both ARM1136JF-S FP1 & ARM1176JZF-S FP2/Anna/Belle)
set "FLAGS_GCCE343=-O2 -marm"
set "FLAGS_GCC15=-O2 -marm -march=armv6 -mtune=arm1176jzf-s -mno-apcs-frame -fomit-frame-pointer -std=gnu++98 -fpermissive -w"

rem Self-signed dev cert password (change if using your own cert/key)
set "CERT_PASS=12345678"

rem 1 = clean SDK build cache before compiling
set "CLEAN_SDK=1"
rem ============================================================

set "PLAT=gcce"
set "EPOCROOT=\S60\devices\S60_3rd_FP2_SDK_v1.1_2\"
set "ROOT=%~dp0"
set "STAGE=C:\bl_build"
set "PATH_BASE=%PATH%"
set "RES_GCCE343=SKIP"
set "RES_GCC15=SKIP"

echo.
echo ============================================
echo   BruceLee S60 v0.52.0 Build (S60v3 FP1/FP2 + Anna/Belle)
echo ============================================
echo SDK:  %SDK%
echo ROOT: %ROOT%
echo.

set "PATH=%SDK%\epoc32\gcc\bin;%PERL%;%SDK%\epoc32\tools;%PATH_BASE%"
where perl >nul 2>&1
if errorlevel 1 (
    echo ERROR: Perl not found. Check PERL path in BruceLee_build.bat.
    goto fail_all
)
where cpp >nul 2>&1
if errorlevel 1 (
    echo ERROR: GCCE cpp.exe not found. Check SDK path in BruceLee_build.bat.
    goto fail_all
)
if "%BUILD_GCC15%"=="1" if not exist "%GCC15%\bin\arm-none-symbianelf-gcc.exe" (
    echo ERROR: GCC 15 Symbian cross-compiler not found at %GCC15%
    goto fail_all
)

if "%CLEAN_SDK%"=="1" (
    call :cleansdk "%SDK%"
    call :cleansdk "%SDK_OTHER%"
)

if "%BUILD_GCCE343%"=="1" (
    set "TAG=GCCE343"
    set "FLAGS=%FLAGS_GCCE343%"
    set "VERBUILD=52"
    set "USE15=0"
    call :buildone
    if errorlevel 1 (set "RES_GCCE343=FAILED") else (set "RES_GCCE343=OK")
)

if "%BUILD_GCC15%"=="1" (
    set "TAG=GCC15"
    set "FLAGS=%FLAGS_GCC15%"
    set "VERBUILD=52"
    set "USE15=1"
    call :buildone
    if errorlevel 1 (set "RES_GCC15=FAILED") else (set "RES_GCC15=OK")
)

echo.
echo ============================================
echo   BUILD RESULTS
echo ============================================
echo   GCCE 3.4.3 : %RES_GCCE343%
echo   GCC 15.2.0 : %RES_GCC15%
echo   Logs       : build_GCCE343.log / build_GCC15.log
echo ============================================
goto end

:fail_all
echo.
echo ============================================
echo   BUILD FAILED
echo ============================================

:end
if not defined BL_NOPAUSE pause
endlocal
exit /b 0


rem ============================================================
rem  BUILD ONE TARGET
rem ============================================================
:buildone
echo.
echo ############################################
echo  BUILD: %TAG%
echo ############################################

if "%USE15%"=="1" (
    set "PATH=%GCC15%\bin;%SDK%\epoc32\gcc\bin;%PERL%;%SDK%\epoc32\tools;%PATH_BASE%"
) else (
    set "PATH=%SDK%\epoc32\gcc\bin;%PERL%;%SDK%\epoc32\tools;%PATH_BASE%"
)
arm-none-symbianelf-gcc --version | findstr /i "gcc"
echo Flags: %FLAGS%
echo.

call :cleansdk "%SDK%"
call :cleansdk "%SDK_OTHER%"

if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%\data"
xcopy /e /i /q /y "%ROOT%src" "%STAGE%\src" >nul
xcopy /e /i /q /y "%ROOT%inc" "%STAGE%\inc" >nul
xcopy /e /i /q /y "%ROOT%engine" "%STAGE%\engine" >nul
xcopy /e /i /q /y "%ROOT%group" "%STAGE%\group" >nul
xcopy /e /i /q /y "%ROOT%gfx" "%STAGE%\gfx" >nul
copy /y "%ROOT%data\BruceLee*.rss" "%STAGE%\data\" >nul

powershell -NoProfile -Command "(Get-Content '%STAGE%\group\BruceLee.mmp') -replace '^OPTION GCCE.*$', 'OPTION GCCE     %FLAGS%' | Set-Content -Encoding ASCII '%STAGE%\group\BruceLee.mmp'"
if errorlevel 1 (
    rmdir /s /q "%STAGE%" 2>nul
    exit /b 1
)

cd /d "%STAGE%\group"
if errorlevel 1 (
    rmdir /s /q "%STAGE%" 2>nul
    exit /b 1
)

call bldmake bldfiles
if errorlevel 1 (
    cd /d "%ROOT%"
    rmdir /s /q "%STAGE%" 2>nul
    exit /b 1
)

call abld build -v %PLAT% urel > "%ROOT%build_%TAG%.log" 2>&1
set "ABLD_ERR=%ERRORLEVEL%"
cd /d "%ROOT%"
rmdir /s /q "%STAGE%" 2>nul
if not "%ABLD_ERR%"=="0" (
    echo BUILD FAILED - last 40 lines of build_%TAG%.log:
    powershell -NoProfile -Command "Get-Content '%ROOT%build_%TAG%.log' -Tail 40"
    exit /b 1
)

cd /d "%ROOT%sis"
if errorlevel 1 exit /b 1

if exist BruceLee_%TAG%.sis del BruceLee_%TAG%.sis
if exist BruceLee_%TAG%.sisx del BruceLee_%TAG%.sisx
if exist BruceLee_Lite_%TAG%.sis del BruceLee_Lite_%TAG%.sis
if exist BruceLee_Lite_%TAG%.sisx del BruceLee_Lite_%TAG%.sisx
if exist BruceLee_build.pkg del BruceLee_build.pkg
if exist BruceLee_Lite_build.pkg del BruceLee_Lite_build.pkg

if not exist my.key (
    makekeys -cert -password %CERT_PASS% -len 2048 -dname "CN=BruceLeePort CO=VN" my.key my.cer
    if errorlevel 1 exit /b 1
)

rem 1) Always build LITE sisx (~420 KB: engine binary + icon + resources only)
powershell -NoProfile -Command "(Get-Content 'BruceLee_Lite_template.pkg') -replace '@SDK@', '%SDK%' -replace '@PLAT@', '%PLAT%' -replace '@VERBUILD@', '%VERBUILD%' | Set-Content -Encoding ASCII 'BruceLee_Lite_build.pkg'"
if errorlevel 1 exit /b 1
makesis BruceLee_Lite_build.pkg BruceLee_Lite_%TAG%.sis
if errorlevel 1 exit /b 1
signsis BruceLee_Lite_%TAG%.sis BruceLee_Lite_%TAG%.sisx my.cer my.key %CERT_PASS%
if errorlevel 1 exit /b 1
del /q BruceLee_Lite_%TAG%.sis BruceLee_Lite_build.pkg 2>nul
echo [OK] %TAG% LITE -^> %ROOT%sis\BruceLee_Lite_%TAG%.sisx

rem 2) Optional FULL sisx (only if user placed their own converted assets in data\)
if exist "%ROOT%data\templeyarda.bls" if exist "%ROOT%data\guitex.bgt" (
    powershell -NoProfile -Command "(Get-Content 'BruceLee_template.pkg') -replace '@SDK@', '%SDK%' -replace '@PLAT@', '%PLAT%' -replace '@VERBUILD@', '%VERBUILD%' | Set-Content -Encoding ASCII 'BruceLee_build.pkg'"
    if errorlevel 1 exit /b 1
    makesis BruceLee_build.pkg BruceLee_%TAG%.sis
    if errorlevel 1 exit /b 1
    signsis BruceLee_%TAG%.sis BruceLee_%TAG%.sisx my.cer my.key %CERT_PASS%
    if errorlevel 1 exit /b 1
    del /q BruceLee_%TAG%.sis BruceLee_build.pkg 2>nul
    echo [OK] %TAG% FULL -^> %ROOT%sis\BruceLee_%TAG%.sisx
) else (
    echo [INFO] Game assets not found in data\ - skipped FULL bundle (copy user-owned assets to E:\Data\BruceLee\ on device).
)
exit /b 0


:cleansdk
set "S=%~1"
if not exist "%S%\epoc32" exit /b 0
if exist "%S%\epoc32\release\gcce\urel" (
    rmdir /s /q "%S%\epoc32\release\gcce\urel" 2>nul
    mkdir "%S%\epoc32\release\gcce\urel" 2>nul
)
for /d %%D in ("%S%\epoc32\build\*bruce*") do rmdir /s /q "%%D" 2>nul
for %%V in (urel udeb) do for %%T in (gcce armv5 winscw) do del /q /f "%S%\epoc32\release\%%T\%%V\BruceLee.*" 2>nul
del /q /f "%S%\epoc32\data\z\resource\apps\BruceLee*" 2>nul
del /q /f "%S%\epoc32\data\z\private\10003a3f\apps\BruceLee*" 2>nul
del /q /f "%S%\epoc32\data\z\private\10003a3f\import\apps\BruceLee*" 2>nul
del /q /f "%S%\epoc32\include\BruceLee*" 2>nul
exit /b 0
