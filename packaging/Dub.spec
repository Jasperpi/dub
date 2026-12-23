# PyInstaller spec for Dub.app and Dub.exe.  From the repo root:
#   pip install -r requirements.txt pywebview pyinstaller
#   pyinstaller --noconfirm packaging/Dub.spec
# Produces dist/Dub.app on macOS and dist/Dub/Dub.exe on Windows, which
# packaging/Dub.iss turns into an installer (dist/Dub elsewhere, for testing).
import os
import shutil
import sys
from pathlib import Path

import imageio_ffmpeg
from PyInstaller.utils.hooks import collect_all, copy_metadata

ROOT = Path(SPECPATH).parent
VERSION = os.environ.get("DUB_VERSION", "1.0.0").lstrip("v")

# ffmpeg and deno go in bin/, which server.py puts on PATH.
deno = shutil.which("deno", path=str(Path(sys.executable).parent)) or shutil.which("deno")
if not deno:
    raise SystemExit("deno not found: pip install deno")
binaries = [(imageio_ffmpeg.get_ffmpeg_exe(), "bin"), (deno, "bin")]
datas = [(str(ROOT / "index.html"), ".")]
hiddenimports = ["updater"]
# pywebview gives the app its window (WebKit on macOS, WebView2 on Windows).
for pkg in ("yt_dlp", "yt_dlp_ejs", "certifi", "webview"):
    d, b, h = collect_all(pkg)
    datas += d
    binaries += b
    hiddenimports += h
# updater.py reads the bundled yt-dlp version from its metadata.
datas += copy_metadata("yt-dlp") + copy_metadata("yt-dlp-ejs")

a = Analysis(
    [str(ROOT / "server.py")],
    pathex=[str(ROOT)],
    binaries=binaries,
    datas=datas,
    hiddenimports=hiddenimports,
    excludes=["imageio_ffmpeg", "tkinter"],
)
pyz = PYZ(a.pure)
exe = EXE(pyz, a.scripts, [], exclude_binaries=True, name="Dub", console=False,
          icon=str(ROOT / "packaging" / "Dub.ico") if sys.platform == "win32" else None)
coll = COLLECT(exe, a.binaries, a.datas, name="Dub")

if sys.platform == "darwin":
    icon = ROOT / "packaging" / "Dub.icns"
    app = BUNDLE(
        coll,
        name="Dub.app",
        icon=str(icon) if icon.exists() else None,
        bundle_identifier="com.jaspermeller.dub",
        version=VERSION,
        info_plist={
            "CFBundleDisplayName": "Dub",
            "CFBundleShortVersionString": VERSION,
            "CFBundleVersion": VERSION,
            "NSHighResolutionCapable": True,
            "LSMinimumSystemVersion": "11.0",
            "NSHumanReadableCopyright": "Dub, by Jasper Meller.",
        },
    )
