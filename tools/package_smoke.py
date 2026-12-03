"""Validate the actual release ZIP, not the executable in the build tree."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

archive = Path(sys.argv[1])
target = sys.argv[2]
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    if target.startswith('macos'):
        # Preserve framework symlinks and executable modes in app bundles.
        subprocess.run(['/usr/bin/ditto', '-x', '-k', str(archive.resolve()), str(root)], check=True)
    else:
        with zipfile.ZipFile(archive) as z:
            z.extractall(root)
    package = root / archive.stem
    if not (package / "LICENSE").is_file():
        raise SystemExit("Missing license or unexpected archive root")
    env = os.environ.copy()
    env["QT_QPA_PLATFORM"] = "offscreen"
    for name in ("QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QML2_IMPORT_PATH", "QML_IMPORT_PATH",
                 "DYLD_LIBRARY_PATH", "DYLD_FRAMEWORK_PATH"):
        env.pop(name, None)
    if target.startswith("windows"):
        exe = package / "bin/leoradar.exe"
        if not (exe.parent / "Qt6Core.dll").is_file():
            raise SystemExit("Qt6Core.dll was not deployed")
        if not list(package.rglob("qwindows.dll")):
            raise SystemExit("Windows platform plugin was not deployed")
        env["PATH"] = str(Path(env["SystemRoot"]) / "System32") + os.pathsep + env["SystemRoot"]
    elif target.startswith("macos"):
        bundle = package / "leoradar.app"
        exe = bundle / "Contents/MacOS/leoradar"
        if not (bundle / "Contents/Frameworks/QtCore.framework").exists():
            raise SystemExit("QtCore.framework was not deployed")
        if not list(bundle.rglob("libqcocoa.dylib")):
            raise SystemExit("Cocoa platform plugin was not deployed")
        env.pop("LD_LIBRARY_PATH", None)
        env["PATH"] = "/usr/bin:/bin:/usr/sbin:/sbin"
    else:
        exe = package / "bin/leoradar"
        # Linux archives intentionally depend on system Qt. CI supplies Qt;
        # clean distro installation still needs separate acceptance tests.
        env["QT_PLUGIN_PATH"] = os.environ.get("QT_PLUGIN_PATH", "")
    if not exe.is_file():
        raise SystemExit(f"Executable missing: {exe}")
    if os.name != "nt":
        exe.chmod(0o755)
    result = subprocess.run([str(exe), "--version"], cwd=exe.parent, env=env,
                            text=True, capture_output=True, timeout=30, check=True)
    print(result.stdout.strip())
    if "LeoRadar" not in result.stdout:
        raise SystemExit("Version output missing")
    # Launch the packaged main window (offscreen), then close without probing.
    subprocess.run([str(exe), "--smoke-test"], cwd=exe.parent, env=env,
                   timeout=30, check=True)
