"""Keep yt-dlp current inside the packaged app.

YouTube changes often, and a yt-dlp frozen into the app would stop working
within weeks. So the app checks PyPI in the background, downloads the newest
yt-dlp wheel (and the yt-dlp-ejs version it pins), checks the SHA-256 PyPI
publishes, and unpacks both into Application Support. The next launch imports
that copy instead of the bundled one, and falls back to the bundled one if the
new copy fails to import.

Outside the packaged app this module does nothing: the launcher script runs
pip instead.
"""

from __future__ import annotations

import hashlib
import importlib
import importlib.machinery
import json
import os
import re
import shutil
import ssl
import sys
import zipfile
from pathlib import Path
from urllib.request import Request, urlopen

FROZEN = bool(getattr(sys, "frozen", False))
PACKAGES = ("yt_dlp", "yt_dlp_ejs")


def support_dir() -> Path:
    if sys.platform == "darwin":
        base = Path.home() / "Library" / "Application Support"
    elif sys.platform == "win32":
        base = Path(os.environ.get("LOCALAPPDATA") or Path.home())
    else:
        base = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local" / "share")
    return base / "Dub"


LIB = support_dir() / "pylib"
STAMP = LIB / "versions.json"


def vtuple(version: str) -> tuple[int, ...]:
    return tuple(int(x) for x in re.findall(r"\d+", version or "0"))


def bundled_version() -> str:
    from importlib.metadata import PackageNotFoundError, version

    try:
        return version("yt-dlp")
    except PackageNotFoundError:
        return "0"


def cached_version() -> str:
    try:
        return json.loads(STAMP.read_text()).get("yt-dlp", "0")
    except (OSError, ValueError):
        return "0"


class _PreferCache:
    """Import finder that serves yt_dlp and yt_dlp_ejs from LIB."""

    def find_spec(self, name, path=None, target=None):
        if name.split(".")[0] not in PACKAGES:
            return None
        return importlib.machinery.PathFinder.find_spec(name, path or [str(LIB)])


_FINDER = _PreferCache()


def prefer_updated() -> str | None:
    """Use the downloaded yt-dlp if it is newer than the bundled one."""
    if not FROZEN:
        return None
    cached = cached_version()
    if vtuple(cached) <= vtuple(bundled_version()):
        return None
    if not all((LIB / p / "__init__.py").is_file() for p in PACKAGES):
        return None
    sys.meta_path.insert(0, _FINDER)
    return cached


def drop_updated() -> None:
    """Forget the downloaded copy for this run (it failed to import)."""
    if _FINDER in sys.meta_path:
        sys.meta_path.remove(_FINDER)
    for name in [m for m in sys.modules if m.split(".")[0] in PACKAGES]:
        del sys.modules[name]
    importlib.invalidate_caches()


def _context() -> ssl.SSLContext:
    try:
        import certifi

        return ssl.create_default_context(cafile=certifi.where())
    except ImportError:
        return ssl.create_default_context()


def _get(url: str, ctx: ssl.SSLContext) -> bytes:
    req = Request(url, headers={"User-Agent": "Dub-updater/1"})
    with urlopen(req, timeout=30, context=ctx) as r:
        return r.read()


def _wheel(release: dict) -> dict:
    for f in release["urls"]:
        if f["packagetype"] == "bdist_wheel" and f["filename"].endswith("-none-any.whl"):
            return f
    raise RuntimeError(f"No pure-Python wheel for {release['info']['name']}")


def _unpack(blob: bytes, sha256: str, into: Path) -> None:
    if hashlib.sha256(blob).hexdigest() != sha256:
        raise RuntimeError("Downloaded wheel does not match PyPI's checksum")
    import io

    with zipfile.ZipFile(io.BytesIO(blob)) as zf:
        for name in zf.namelist():
            if name.startswith(("/", "\\")) or ".." in Path(name).parts:
                raise RuntimeError(f"Unsafe path in wheel: {name}")
        zf.extractall(into)


def check_for_update(log=print) -> str | None:
    """Download a newer yt-dlp for the next launch. Returns the new version."""
    if not FROZEN:
        return None
    ctx = _context()
    release = json.loads(_get("https://pypi.org/pypi/yt-dlp/json", ctx))
    latest = release["info"]["version"]
    have = max(cached_version(), bundled_version(), key=vtuple)
    if vtuple(latest) <= vtuple(have):
        return None

    pins = [r for r in release["info"].get("requires_dist") or [] if r.startswith("yt-dlp-ejs")]
    match = re.search(r"==\s*([\w.]+)", pins[0]) if pins else None
    ejs_url = f"https://pypi.org/pypi/yt-dlp-ejs/{match.group(1)}/json" if match else \
        "https://pypi.org/pypi/yt-dlp-ejs/json"
    ejs = json.loads(_get(ejs_url, ctx))

    fresh = LIB.with_name("pylib.new")
    old = LIB.with_name("pylib.old")
    shutil.rmtree(fresh, ignore_errors=True)
    fresh.mkdir(parents=True)
    for rel in (release, ejs):
        whl = _wheel(rel)
        _unpack(_get(whl["url"], ctx), whl["digests"]["sha256"], fresh)
    (fresh / "versions.json").write_text(json.dumps(
        {"yt-dlp": latest, "yt-dlp-ejs": ejs["info"]["version"]}))

    shutil.rmtree(old, ignore_errors=True)
    if LIB.exists():
        LIB.rename(old)
    fresh.rename(LIB)
    shutil.rmtree(old, ignore_errors=True)
    log(f"Downloaded yt-dlp {latest}; it will be used from the next launch.")
    return latest
