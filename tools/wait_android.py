"""Wait for the Attic UI, not just Android's boot property, before launching UE4."""
import os
import subprocess
import time

CHECK = """if [ "$(getprop sys.boot_completed)" = 1 ] && [ "$(getprop init.svc.bootanim)" = stopped ]; then
pidof com.android.systemui
dumpsys window | grep mCurrentFocus
dumpsys activity services com.android.systemui | grep -E 'SystemUIService|executeNesting='
fi"""

def ready_pid(report):
    lines = report.strip().splitlines()
    if not lines or not lines[0].strip().isdigit():
        return None
    if "SystemUIService" not in report or "executeNesting=" in report:
        return None
    if not any("mCurrentFocus=Window{" in s and "ANR" not in s and "Application Not Responding" not in s for s in lines):
        return None
    return lines[0].strip()

def wait():
    adb = os.environ["ADB"]
    serial = os.environ["AVD"]
    def run(*cmd):
        return subprocess.run([adb, *cmd], capture_output=True, timeout=6,
                              encoding="utf-8", errors="replace").stdout
    print("Waiting for Android and System UI...", flush=True)
    deadline = time.monotonic() + 180
    seen = False
    previous = None
    while time.monotonic() < deadline:
        try:
            devices = run("devices").splitlines()
            connected = [s.split() for s in devices if s.startswith(serial + "\t")]
            if seen and not connected:
                return 2  # Window closed while booting. Do not relaunch.
            if connected and connected[0][-1] == "device":
                seen = True
                name = run("-s", serial, "emu", "avd", "name").strip().splitlines()
                if name and name[0].strip() == "Attic":
                    pid = ready_pid(run("-s", serial, "shell", CHECK))
                    if pid and pid == previous:
                        return 0
                    previous = pid
        except subprocess.TimeoutExpired:
            previous = None
        time.sleep(1.25)
    print("Android UI did not become ready in time.")
    return 1

if __name__ == "__main__":
    raise SystemExit(wait())
