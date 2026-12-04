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
    env["QT_DEBUG_PLUGINS"] = "1"
    for name in ("QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QML2_IMPORT_PATH", "QML_IMPORT_PATH",
                 "DYLD_LIBRARY_PATH", "DYLD_FRAMEWORK_PATH"):
        env.pop(name, None)
    if target.startswith("windows"):
        exe = package / "bin/leoradar.exe"
        if not (exe.parent / "Qt6Core.dll").is_file():
            raise SystemExit("Qt6Core.dll was not deployed")
        if not list(package.rglob("qwindows.dll")):
            raise SystemExit("Windows platform plugin was not deployed")
        # Python on Windows normalizes environment names to uppercase.
        system_root = os.environ.get("SystemRoot") or os.environ.get("WINDIR")
        if not system_root:
            raise SystemExit("Windows system directory is missing")
        env["PATH"] = str(Path(system_root) / "System32") + os.pathsep + system_root
        env["QT_QPA_PLATFORM"] = "windows"
    elif target.startswith("macos"):
        bundle = package / "leoradar.app"
        exe = bundle / "Contents/MacOS/leoradar"
        if not (bundle / "Contents/Frameworks/QtCore.framework").exists():
            raise SystemExit("QtCore.framework was not deployed")
        if not list(bundle.rglob("libqcocoa.dylib")):
            raise SystemExit("Cocoa platform plugin was not deployed")
        env.pop("LD_LIBRARY_PATH", None)
        env["PATH"] = "/usr/bin:/bin:/usr/sbin:/sbin"
        env["QT_QPA_PLATFORM"] = "cocoa"
    else:
        exe = package / "bin/leoradar"
        # Linux archives intentionally depend on system Qt. CI supplies Qt;
        # clean distro installation still needs separate acceptance tests.
        env["QT_PLUGIN_PATH"] = os.environ.get("QT_PLUGIN_PATH", "")
    if not exe.is_file():
        raise SystemExit(f"Executable missing: {exe}")
    if os.name != "nt":
        exe.chmod(0o755)
    def run(option):
        result = subprocess.run([str(exe), option], cwd=exe.parent, env=env,
                                text=True, errors="replace", capture_output=True, timeout=30)
        if result.returncode:
            print(result.stdout, file=sys.stderr)
            print(result.stderr, file=sys.stderr)
            raise SystemExit(f"{option} failed with exit code {result.returncode}")
        return result.stdout
    version = run("--version")
    print(version.strip())
    expected = archive.stem.removeprefix("leoradar-v").removesuffix("-" + target)
    if f"LeoRadar {expected}" not in version:
        raise SystemExit("Version output does not match the archive tag")
    # Use the packaged native platform plugin on Windows/macOS: Qt deployment
    # does not necessarily ship its development-only offscreen plugin.
    run("--smoke-test")
