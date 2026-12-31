# Build on Windows

The Android module targets one specific ARM64 build of UE 4.27.2. The builder checks both the input APK and its libUE4.so before compiling the native bridge. Changing a version string cannot make another build ABI-compatible.

## Toolchain

Use Python 3.11 or newer, JDK 17, Android SDK Platform 34, Build Tools 35.0.0, NDK r26d and platform-tools. Set `JAVA_HOME` to the JDK directory. Set `HN_SDK` to the folder containing the following directories. These are the names from the extracted Windows packages used for this project.

```text
HNCoopSDK/
  android-34/android.jar
  android-15/aapt2.exe
  android-15/zipalign.exe
  android-15/lib/{apksigner.jar,d8.jar}
  android-ndk-r26d/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe
  platform-tools/adb.exe
```

The default is `%LOCALAPPDATA%\HNCoopSDK`. The two launcher helpers also expect a local AVD named Attic or Hall, a Python environment under `env` and an Android emulator. A physical phone needs none of those helpers.

## Build and verify

Run in PowerShell from the checkout. Supply a local, compatible base game. Keep the APK and the generated signing directory outside Git.

```powershell
$env:HN_BASE_APK = (Resolve-Path .\hello-neighbor-v2-3-55_mod.apk).Path
python tools/build.py
python tools/package.py 0.1
.\tools\test.ps1
```

The first build creates a signing key under `HN_SDK\local-signing`. Keep that directory private and backed up. A locally generated key cannot update a game signed with another key.

- `dist/HelloNeighbor-LAN-2.3.55-arm64.apk` is the complete, locally signed game for personal testing.
- `dist/releases/HelloNeighbor-LAN-0.1.apk` is the offline installer. The packaging test reconstructs the complete output stream and verifies its SHA-256 against the local build.
- The Java tests use real local sockets and four lobby members. With a running Android emulator that supports ARM64 binaries, use `.\tools\test.ps1 -Emulator emulator-5580` to also execute the native packet tests.
- `adb logcat -s HNCoop` shows mod diagnostics. A QA build can be created with `python tools/build.py --qa`. It is excluded from releases.

## Source map

| Path | Purpose |
| --- | --- |
| `src/lan` | Android overlay, lifecycle, discovery, lobby and network threads |
| `src/ue` | Native game-thread integration, world snapshots and character state |
| `installer` | Offline installer, Android document picker and verified reconstruction |
| `tools/stubs` | Compile-time declaration of the original application superclass |
| `tests` | Java socket and reconstruction tests, ARM64 protocol tests |

The bridge calls build-specific exported UE functions on the game thread. The protocol is custom and independent of UE's built-in network replication. Never publish your base game, extracted engine files, full local APK, personal settings or signing material.
