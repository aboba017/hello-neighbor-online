param([ValidateSet("Hall", "Attic")][string]$Name="Hall")
$ErrorActionPreference = 'Stop'
$sdk = if ($env:HN_SDK) { $env:HN_SDK } else { Join-Path $env:LOCALAPPDATA 'HNCoopSDK' }
$env:ANDROID_SDK_ROOT = $sdk
$env:ANDROID_HOME = $sdk
$env:ANDROID_AVD_HOME = "$sdk\avd"
$env:ANDROID_USER_HOME = "$sdk\user"
$port = if ($Name -eq "Hall") { 5580 } else { 5582 }
$device = "emulator-$port"
$adb = "$sdk\platform-tools\adb.exe"
if (-not (Test-Path -LiteralPath "$sdk\avd\$Name.ini")) { throw "Local AVD $Name not found" }
if ((& $adb devices) -match "^$device\s") { throw "Port $port already occupied by an emulator" }
Start-Process -WindowStyle Hidden -FilePath "$sdk\emulator\emulator.exe" -ArgumentList @(
    "-avd",$Name,"-port",$port,"-no-window","-no-audio","-no-snapshot","-no-boot-anim",
    "-gpu","host","-feature","GuestAngle,Vulkan,VulkanAstcLdrEmulation","-no-metrics","-no-location-ui"
) -RedirectStandardOutput "$sdk\$Name-out.txt" -RedirectStandardError "$sdk\$Name-error.txt"
for ($n = 0; $n -lt 100; $n++) {
    Start-Sleep -Seconds 2
    if ((& $adb devices) -match "^$device\s+device") {
        if ((& $adb -s $device shell getprop sys.boot_completed) -eq "1") {
            if ((& $adb -s $device emu avd name) -notcontains $Name) { throw 'Unexpected emulator' }
            & $adb -s $device shell am start -n 'local.hncoop.house648/com.epicgames.ue4.SplashActivity'
            return
        }
    }
}
throw "Timed out waiting for $Name"
