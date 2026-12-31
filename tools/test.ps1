param([ValidatePattern('^emulator-[0-9]+$')][string]$Emulator)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    $sdk = if ($env:HN_SDK) { $env:HN_SDK } else { Join-Path $env:LOCALAPPDATA 'HNCoopSDK' }
    $jdk = if ($env:JAVA_HOME) { $env:JAVA_HOME } else { 'C:\Program Files\Java\jdk-17' }
    $null = New-Item -ItemType Directory -Force -Path build/test
    & "$jdk\bin\javac.exe" -encoding UTF-8 --release 8 -d build/test src/lan/Lan.java tests/LanTest.java
    if ($LASTEXITCODE) { throw 'Java test build failed' }
    & "$jdk\bin\java.exe" -cp build/test lan.LanTest
    if ($LASTEXITCODE) { throw 'Lobby tests failed' }
    if ($Emulator) {
        $adb = Join-Path $sdk 'platform-tools\adb.exe'
        $ndk = Join-Path $sdk 'android-ndk-r26d\toolchains\llvm\prebuilt\windows-x86_64\bin'
        & "$ndk\clang++.exe" --target=aarch64-linux-android26 -std=c++17 -O2 -Wall -Wextra -static-libstdc++ -o build/wiretest tests/WireTest.cpp
        if ($LASTEXITCODE) { throw 'ARM64 test build failed' }
        & $adb -s $Emulator push build/wiretest /data/local/tmp/hn648-wiretest
        if ($LASTEXITCODE) { throw 'Test emulator not ready' }
        & $adb -s $Emulator shell chmod 700 /data/local/tmp/hn648-wiretest
        if ($LASTEXITCODE) { throw 'Could not set test permissions' }
        & $adb -s $Emulator shell /data/local/tmp/hn648-wiretest
        if ($LASTEXITCODE) { throw 'ARM64 tests failed' }
    }
} finally { Pop-Location }
