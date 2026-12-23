"""Offline smoke test. Uses temporary settings and does not open a microphone."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from build import VERSION

root = Path(__file__).resolve().parent
build = root / "build"
with tempfile.TemporaryDirectory(prefix="MicFlow-") as scratch:
    env = dict(os.environ, LOCALAPPDATA=scratch)
    binaries = [build / "Windows/MicFlowLite.exe"]
    if "--panel-test" in sys.argv:
        binaries.append(build / "panel/MicFlowTest.exe")
    for exe in binaries:
        subprocess.run([exe, "--check"], env=env, cwd=scratch, timeout=90, check=True,
                       creationflags=subprocess.CREATE_NO_WINDOW)
        status = (Path(scratch) / "MicFlow/Lite24.check").read_text(encoding="utf-8")
        print(status)
        required = ["active=0", "engine=1440 samples", "errors=0", "presets=7", f"version={VERSION}"]
        if exe == binaries[0]:
            required += ["voiceRegistered=0", "profileEnabled=0"]
        if any(key not in status for key in required):
            sys.exit("Unexpected offline test result")
    subprocess.run(["g++.exe", "-std=c++17", "-D_WIN32_WINNT=0x0601", "-DWINVER=0x0601",
                    "-Isrc", "-Ithird_party", "-static", "tests/host.cpp", "-lgdi32",
                    "-o", "build/host.exe"], cwd=root, check=True)
    subprocess.run([build / "host.exe"], env=env, cwd=root, check=True, timeout=30)
