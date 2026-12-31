@echo off
setlocal
set "ANDROID_HOME=%LOCALAPPDATA%\HNCoopSDK"
set "ANDROID_SDK_ROOT=%ANDROID_HOME%"
set "ANDROID_USER_HOME=%ANDROID_HOME%\user"
set "ANDROID_AVD_HOME=%ANDROID_HOME%\avd"
set "ADB=%ANDROID_HOME%\platform-tools\adb.exe"
set "AVD=emulator-5582"
set "GAME=local.hncoop.house648"
if not exist "%ADB%" goto missing
if not exist "%ANDROID_HOME%\emulator\emulator.exe" goto missing
if not exist "%ANDROID_HOME%\env\Scripts\python.exe" goto missing
if not exist "%~dp0tools\wait_android.py" goto missing
if not exist "%ANDROID_AVD_HOME%\Attic.ini" goto missing
"%ADB%" start-server || goto fail
"%ADB%" devices | findstr /B /L /C:"%AVD%" >nul
if not errorlevel 1 goto waitboot
echo Starting the Android emulator...
start "" /b "%ANDROID_HOME%\emulator\emulator.exe" -avd Attic -port 5582 -no-audio -no-snapshot -gpu host -cores 6 -memory 6144 -feature GuestAngle,Vulkan,VulkanAstcLdrEmulation -no-metrics -no-location-ui >"%ANDROID_HOME%\Attic-launch.log" 2>&1
:waitboot
"%ANDROID_HOME%\env\Scripts\python.exe" "%~dp0tools\wait_android.py"
if errorlevel 2 exit /b 0
if errorlevel 1 goto fail
"%ADB%" -s %AVD% emu avd name | findstr /B /L /C:"Attic" >nul
if errorlevel 1 goto fail
"%ADB%" -s %AVD% shell pm path %GAME% | findstr /B /L /C:"package:" >nul
if not errorlevel 1 goto launch
"%ADB%" -s %AVD% install --no-incremental "%~dp0dist\HelloNeighbor-LAN-2.3.55-arm64.apk" || goto fail
:launch
"%ADB%" -s %AVD% shell dumpsys window | findstr /C:"mCurrentFocus" | findstr /L /C:"%GAME%" >nul
if not errorlevel 1 exit /b 0
"%ADB%" -s %AVD% shell am start -n %GAME%/com.epicgames.ue4.SplashActivity || goto fail
exit /b 0
:missing
echo This launcher uses the local HNCoopSDK and Attic device on this PC.
:fail
echo Unable to open the emulator. Check %ANDROID_HOME%\Attic-launch.log
pause
exit /b 1
