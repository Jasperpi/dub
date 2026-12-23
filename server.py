"""Dub: turn a YouTube or SoundCloud link into an MP3 or WAV.

Runs only on this computer (127.0.0.1). Two ways to run it:

- As Dub.app (built by .github/workflows/release.yml) or Dub.exe (built by
  .github/workflows/windows.yml): a normal app with its own window (pywebview:
  WebKit on a Mac, WebView2 on Windows). The server runs inside it and stops
  when the window closes.
- From source: the launcher next to this file, or `python3 server.py`, which
  opens the page in your browser. Add `--window` to get the app's window
  instead (needs pywebview). Uses the system ffmpeg when there is one,
  otherwise the copy that imageio-ffmpeg ships.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import uuid
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse
from urllib.request import Request, urlopen

import updater

YTDLP_SOURCE = updater.prefer_updated() and "updated"
try:
    import yt_dlp
except Exception:  # a downloaded yt-dlp that won't import: use the bundled one
    updater.drop_updated()
    YTDLP_SOURCE = None
    import yt_dlp

VERSION = "1.3.0"
# What the Dub plug-in (plugin/) checks for: 2 adds search, a folder per job,
# a WAV sample rate and handing a file to Logic Pro.
API = 2
APP = updater.FROZEN
WINDOWED = APP or "--window" in sys.argv
if APP:
    HERE = Path(sys._MEIPASS)
    BIN = HERE / "bin"  # ffmpeg and deno, placed here by the build
else:
    HERE = Path(__file__).resolve().parent
    # The launcher installs Deno next to the venv's Python.
    BIN = Path(sys.executable).parent
# yt-dlp finds Deno (YouTube needs a JavaScript runtime) on PATH.
os.environ["PATH"] = str(BIN) + os.pathsep + os.environ.get("PATH", "")
PORT = int(os.environ.get("DUB_PORT", "8765"))
PORTS = range(PORT, PORT + 10)
BITRATES = (64, 96, 128, 160, 192, 256, 320)
FORMATS = ("mp3", "wav")
RATES = (44100, 48000)  # optional WAV sample rates; None keeps the source's
SEARCHES = {"youtube": "ytsearch", "soundcloud": "scsearch"}
AUDIO = {".mp3": "audio/mpeg", ".wav": "audio/wav"}
HOSTS = {
    "youtube.com": "YouTube",
    "www.youtube.com": "YouTube",
    "m.youtube.com": "YouTube",
    "music.youtube.com": "YouTube",
    "youtu.be": "YouTube",
    "soundcloud.com": "SoundCloud",
    "www.soundcloud.com": "SoundCloud",
    "m.soundcloud.com": "SoundCloud",
    "on.soundcloud.com": "SoundCloud",
}
WINDOW = None  # the pywebview window, in windowed mode


# ------------------------------------------------------------- settings

SETTINGS = updater.support_dir() / "settings.json"


def load_settings() -> dict:
    try:
        return json.loads(SETTINGS.read_text())
    except (OSError, ValueError):
        return {}


def save_settings(**changes) -> None:
    data = load_settings() | changes
    SETTINGS.parent.mkdir(parents=True, exist_ok=True)
    SETTINGS.write_text(json.dumps(data, indent=2))


def initial_out_dir() -> Path:
    if os.environ.get("DUB_DIR"):
        return Path(os.environ["DUB_DIR"]).expanduser()
    saved = load_settings().get("out_dir")
    if saved and Path(saved).is_dir():
        return Path(saved)
    return downloads_dir()


def downloads_dir() -> Path:
    if sys.platform == "win32":  # people move it, often to another drive
        import winreg

        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\Windows"
                                r"\CurrentVersion\Explorer\User Shell Folders") as key:
                raw, _ = winreg.QueryValueEx(key, "{374DE290-123F-4565-9164-39C4925E467B}")
            moved = Path(os.path.expandvars(raw))
            if moved.is_dir():
                return moved
        except OSError:
            pass  # never moved
    return Path.home() / "Downloads"


OUT_DIR = initial_out_dir()


def find_ffmpeg() -> str:
    if APP:
        bundled = sorted(BIN.glob("ffmpeg*"))
        if bundled:
            return str(bundled[0])
    found = shutil.which("ffmpeg")
    if found:
        return found
    import imageio_ffmpeg  # only needed when there is no system ffmpeg

    return imageio_ffmpeg.get_ffmpeg_exe()


FFMPEG = find_ffmpeg()
BASE_OPTS = {
    "noplaylist": True,
    "quiet": True,
    "no_warnings": True,
    "noprogress": True,
    "ffmpeg_location": FFMPEG,
    # YouTube needs a JavaScript runtime to unlock its formats; yt-dlp uses
    # whichever of these is installed.
    "js_runtimes": {"deno": {}, "node": {}, "bun": {}},
}


def source_of(url: str) -> str | None:
    try:
        host = (urlparse(url).hostname or "").lower()
    except ValueError:
        return None
    return HOSTS.get(host)


def clean_error(exc: Exception) -> str:
    text = re.sub(r"\x1b\[[0-9;]*m", "", str(exc))
    if "not a bot" in text:
        return ("YouTube is asking this network to prove it isn't a bot. "
                "Try again in a while, or on a different Wi-Fi network.")
    text = re.sub(r"^(ERROR:\s*)?(\[[^\]]+\]\s*)?([\w-]+:\s*)?", "", text.strip())
    return text.split("\n")[0][:300] or "Something went wrong."


def unique_path(folder: Path, name: str) -> Path:
    target = folder / name
    stem, suffix = target.stem, target.suffix
    n = 2
    while target.exists():
        target = folder / f"{stem} ({n}){suffix}"
        n += 1
    return target


def audio_file(raw: str) -> Path | None:
    """A finished MP3 or WAV that still exists, or None."""
    try:
        path = Path(raw).resolve()
    except (OSError, ValueError):
        return None
    return path if path.suffix.lower() in AUDIO and path.is_file() else None


# ---------------------------------------------------------------- probe

def refuse_playlist(info: dict) -> None:
    if info.get("_type") in ("playlist", "multi_video") or "entries" in info:
        raise ValueError("That is a playlist or a set. Paste a link to one track or video.")


def probe(url: str) -> dict:
    with yt_dlp.YoutubeDL(BASE_OPTS) as ydl:
        info = ydl.extract_info(url, download=False, process=False)
        refuse_playlist(info)
        info = ydl.process_ie_result(info, download=False)
    audio = [f for f in info.get("formats") or [] if f.get("acodec") not in (None, "none")]
    abr = info.get("abr") or max((f.get("abr") or 0 for f in audio), default=0) or None
    return {
        "title": info.get("title"),
        "by": info.get("uploader") or info.get("channel") or info.get("artist"),
        "duration": info.get("duration"),
        "abr": round(abr) if abr else None,
        "acodec": info.get("acodec"),
        "source": source_of(url),
    }


def thumb_of(entry: dict) -> str | None:
    if entry.get("thumbnail"):
        return entry["thumbnail"]
    thumbs = [t for t in entry.get("thumbnails") or [] if t.get("url")]
    # A small one is plenty for a results list.
    thumbs.sort(key=lambda t: t.get("width") or t.get("preference") or 0)
    for t in thumbs:
        if (t.get("width") or 0) >= 120:
            return t["url"]
    return thumbs[-1]["url"] if thumbs else None


def search(query: str, where: str, limit: int = 12) -> list[dict]:
    """Search YouTube or SoundCloud. Flat, so it takes a second or two."""
    opts = dict(BASE_OPTS, extract_flat="in_playlist")
    opts.pop("noplaylist", None)
    with yt_dlp.YoutubeDL(opts) as ydl:
        info = ydl.extract_info(f"{SEARCHES[where]}{limit}:{query}", download=False)
    results = []
    for e in info.get("entries") or []:
        if not e:
            continue
        url = e.get("webpage_url") or e.get("url") or ""
        if where == "youtube" and not url.startswith("http") and e.get("id"):
            url = f"https://www.youtube.com/watch?v={e['id']}"
        if not source_of(url):
            continue  # a channel, a playlist or an API link
        results.append({
            "title": e.get("title") or url,
            "by": e.get("uploader") or e.get("channel") or e.get("artist"),
            "duration": e.get("duration"),
            "url": url,
            "thumb": thumb_of(e),
            "source": source_of(url),
        })
    return results


def out_dir_from(raw) -> Path:
    """The folder a job asked for, or the app's own. Raises ValueError."""
    if not raw:
        return OUT_DIR
    folder = Path(str(raw)).expanduser()
    if not folder.is_absolute():
        raise ValueError("The folder has to be a full path.")
    if folder.exists() and not folder.is_dir():
        raise ValueError("That isn't a folder.")
    if not folder.exists() and not folder.parent.is_dir():
        raise ValueError("That folder doesn't exist.")
    return folder


# ----------------------------------------------------------------- jobs

JOBS: dict[str, dict] = {}
LOCK = threading.Lock()


def update(job_id: str, **fields) -> None:
    with LOCK:
        JOBS[job_id].update(fields)


def run_job(job_id: str, url: str, fmt: str, kbps: int, out_dir: Path,
            rate: int | None = None) -> None:
    tmp = Path(tempfile.mkdtemp(prefix="dub-"))

    def on_download(d: dict) -> None:
        if d.get("status") == "downloading":
            total = d.get("total_bytes") or d.get("total_bytes_estimate") or 0
            got = d.get("downloaded_bytes") or 0
            update(job_id, state="downloading", percent=round(got / total * 100) if total else None)
        elif d.get("status") == "finished":
            update(job_id, state="converting", percent=100)

    def on_post(d: dict) -> None:
        if d.get("status") == "started":
            update(job_id, state="converting")

    post = [{"key": "FFmpegExtractAudio", "preferredcodec": fmt, "preferredquality": str(kbps)}]
    opts = dict(BASE_OPTS)
    opts.update(
        format="bestaudio/best",
        paths={"home": str(tmp), "temp": str(tmp)},
        outtmpl="%(title).180B.%(ext)s",
        windowsfilenames=True,
        progress_hooks=[on_download],
        postprocessor_hooks=[on_post],
    )
    if fmt == "mp3":
        # Title, artist and cover art, so it looks right in Music.
        opts["writethumbnail"] = True
        post = [
            {"key": "FFmpegThumbnailsConvertor", "format": "jpg", "when": "before_dl"},
            *post,
            {"key": "FFmpegMetadata", "add_metadata": True},
            {"key": "EmbedThumbnail"},
        ]
    else:
        post.append({"key": "FFmpegMetadata", "add_metadata": True})
        if rate:  # match the DAW session, so it doesn't play back at the wrong speed
            opts["postprocessor_args"] = {"extractaudio": ["-ar", str(rate)]}
    opts["postprocessors"] = post

    try:
        with yt_dlp.YoutubeDL(opts) as ydl:
            info = ydl.extract_info(url, download=False, process=False)
            refuse_playlist(info)
            ydl.process_ie_result(info, download=True)
        made = [p for p in tmp.iterdir() if p.suffix.lower() == f".{fmt}"]
        if not made:
            raise RuntimeError("The conversion finished but no file came out.")
        out_dir.mkdir(parents=True, exist_ok=True)
        final = unique_path(out_dir, made[0].name)
        shutil.move(str(made[0]), final)
        update(job_id, state="done", percent=100, path=str(final), filename=final.name,
               size=final.stat().st_size, title=info.get("title"))
    except Exception as exc:  # report every failure to the page
        update(job_id, state="error", error=clean_error(exc))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


# -------------------------------------------------- the computer's side

def reveal(path: str) -> None:
    if sys.platform == "darwin":
        subprocess.Popen(["open", "-R", path])
    elif sys.platform == "win32":
        # As one string: Explorer wants quotes around the path only.
        subprocess.Popen(f'explorer /select,"{path}"')
    else:
        subprocess.Popen(["xdg-open", str(Path(path).parent)])


# Logic Pro has no scripting dictionary for importing audio, so Dub drives
# its own menu: File > Import > Audio File, then types the path into the
# Open panel. macOS asks once to let Dub control the computer (Privacy &
# Security > Accessibility). Logic places the file on the selected track at
# the playhead.
LOGIC_IMPORT = r'''
on run argv
    set thePath to item 1 of argv
    set theName to item 2 of argv
    tell application id "com.apple.logic10" to activate
    delay 0.5
    tell application "System Events"
        tell (first process whose bundle identifier is "com.apple.logic10")
            set frontmost to true
            set opened to false
            try
                set fileMenu to menu 1 of menu bar item 3 of menu bar 1
                set importItem to (first menu item of fileMenu whose name starts with "Import")
                click (first menu item of menu 1 of importItem whose name starts with "Audio File")
                set opened to true
            end try
            if not opened then keystroke "i" using {command down, shift down}
            delay 1
            keystroke "g" using {command down, shift down}
            delay 0.6
            keystroke thePath
            delay 0.4
            keystroke return
            delay 1
            keystroke return
        end tell
    end tell
end run
'''


def logic_running() -> bool:
    if sys.platform != "darwin":
        return False
    r = subprocess.run(["pgrep", "-x", "Logic Pro"], capture_output=True)
    if r.returncode == 0:
        return True
    return subprocess.run(["pgrep", "-x", "Logic Pro X"], capture_output=True).returncode == 0


def import_into_logic(path: Path) -> str | None:
    """Put a file into the open Logic project. Returns an error, or None."""
    if sys.platform != "darwin":
        return "Importing into Logic works only on a Mac."
    if not logic_running():
        return "Logic Pro isn't open."
    r = subprocess.run(["osascript", "-", str(path), path.name], input=LOGIC_IMPORT,
                       capture_output=True, text=True, timeout=30)
    if r.returncode != 0:
        err = r.stderr.strip()
        print(f"Logic import failed: {err}", flush=True)
        if "-1719" in err or "-25211" in err or "assistive" in err or "not allowed" in err:
            return ("Let Dub control Logic: System Settings > Privacy & Security > "
                    "Accessibility, turn on Dub, then try again.")
        if "-1743" in err:
            return ("Let Dub control System Events: System Settings > Privacy & Security > "
                    "Automation, turn it on under Dub, then try again.")
        return "Couldn't import into Logic. Drag the file in instead."
    return None


# Windows starts a second copy when an open app is opened again (macOS brings
# the first one back), so there Dub looks after that itself.

_MUTEX = None  # held for as long as Dub runs


def first_copy() -> bool:
    """False if a Dub window is already open. Windows only."""
    global _MUTEX
    import ctypes

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.CreateMutexW.restype = ctypes.c_void_p
    _MUTEX = kernel32.CreateMutexW(None, False, "Local\\com.jaspermeller.dub")
    return ctypes.get_last_error() != 183  # ERROR_ALREADY_EXISTS


def show_first_copy() -> None:
    """Bring the Dub that is already open to the front."""
    import ctypes

    ctypes.windll.user32.AllowSetForegroundWindow(-1)  # let it take the focus
    for _ in range(20):  # it may still be starting
        port = running_port()
        if port:
            req = Request(f"http://127.0.0.1:{port}/api/show", data=b"{}",
                          headers={"Content-Type": "application/json"})
            urlopen(req, timeout=5).close()
            return
        time.sleep(0.5)


def show_window() -> None:
    import ctypes

    user32 = ctypes.windll.user32
    hwnd = ctypes.c_void_p(WINDOW.native.Handle.ToInt64())
    if user32.IsIconic(hwnd):
        user32.ShowWindow(hwnd, 9)  # SW_RESTORE
    user32.SetForegroundWindow(hwnd)


def remember_where() -> None:
    """Note where Dub.exe is, so the plug-in's "Open Dub" can find it."""
    import winreg

    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, r"Software\Dub") as key:
        winreg.SetValueEx(key, "App", 0, winreg.REG_SZ, sys.executable)


def can_choose_folder() -> bool:
    return WINDOWED or sys.platform == "darwin"


def choose_folder() -> Path | None:
    """Ask for a folder with the system's own picker. None if cancelled."""
    if WINDOW is not None:
        import webview

        kind = getattr(getattr(webview, "FileDialog", None), "FOLDER", None)
        if kind is None:
            kind = webview.FOLDER_DIALOG
        picked = WINDOW.create_file_dialog(kind, directory=str(OUT_DIR))
        return Path(picked[0]) if picked else None
    if sys.platform == "darwin":
        script = ('POSIX path of (choose folder with prompt "Save Dub files to:" '
                  f'default location (POSIX file "{OUT_DIR}"))')
        r = subprocess.run(["osascript", "-e", script], capture_output=True, text=True)
        return Path(r.stdout.strip()) if r.returncode == 0 and r.stdout.strip() else None
    return None


# --------------------------------------------------------------- server

class Handler(BaseHTTPRequestHandler):
    server_version = "Dub/1"

    def log_message(self, fmt, *args):  # keep the log quiet
        pass

    def allowed_host(self) -> bool:
        host = (self.headers.get("Host") or "").split(":")[0]
        return host in ("127.0.0.1", "localhost")

    def send_json(self, code: int, body: dict) -> None:
        data = json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def read_json(self) -> dict | None:
        if self.headers.get("Content-Type", "").split(";")[0] != "application/json":
            return None
        length = int(self.headers.get("Content-Length") or 0)
        try:
            return json.loads(self.rfile.read(min(length, 10_000)) or b"{}")
        except json.JSONDecodeError:
            return None

    def send_audio(self, path: Path) -> None:
        """Serve a file with Range support, which WebKit needs to play and seek."""
        size = path.stat().st_size
        start, end = 0, size - 1
        m = re.match(r"bytes=(\d*)-(\d*)$", self.headers.get("Range") or "")
        if m and (m.group(1) or m.group(2)):
            if m.group(1):
                start = int(m.group(1))
                end = min(int(m.group(2)), size - 1) if m.group(2) else size - 1
            else:  # the last N bytes
                start = max(size - int(m.group(2)), 0)
            if start > end:
                self.send_response(416)
                self.send_header("Content-Range", f"bytes */{size}")
                self.end_headers()
                return
            self.send_response(206)
            self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
        else:
            self.send_response(200)
        length = end - start + 1
        self.send_header("Content-Type", AUDIO[path.suffix.lower()])
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Length", str(length))
        self.end_headers()
        with path.open("rb") as f:
            f.seek(start)
            while length > 0:
                chunk = f.read(min(length, 256 * 1024))
                if not chunk:
                    break
                try:
                    self.wfile.write(chunk)
                except (BrokenPipeError, ConnectionResetError):
                    return  # the player moved on
                length -= len(chunk)

    def do_GET(self):
        if not self.allowed_host():
            return self.send_error(403)
        parsed = urlparse(self.path)
        path = parsed.path
        if path in ("/", "/index.html"):
            data = (HERE / "index.html").read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(data)
        elif path == "/api/ping":
            self.send_json(200, {"dub": True, "out": str(OUT_DIR), "home": str(Path.home()),
                                 "platform": sys.platform, "app": APP, "window": WINDOWED,
                                 "canChoose": can_choose_folder(), "version": VERSION, "api": API,
                                 "formats": FORMATS, "bitrates": BITRATES, "rates": RATES,
                                 "ytdlp": yt_dlp.version.__version__})
        elif path.startswith("/api/jobs/"):
            with LOCK:
                job = dict(JOBS.get(path.rsplit("/", 1)[-1]) or {})
            self.send_json(200 if job else 404, job or {"error": "No such job."})
        elif path == "/api/audio":
            target = audio_file((parse_qs(parsed.query).get("path") or [""])[0])
            if not target:
                return self.send_error(404)
            self.send_audio(target)
        else:
            self.send_error(404)

    def do_POST(self):
        global OUT_DIR
        if not self.allowed_host():
            return self.send_error(403)
        body = self.read_json()
        if body is None:
            return self.send_json(415, {"error": "Send JSON."})
        path = urlparse(self.path).path
        url = str(body.get("url") or "").strip()

        if path == "/api/probe":
            if not source_of(url):
                return self.send_json(400, {"error": "Paste a YouTube or SoundCloud link."})
            try:
                return self.send_json(200, probe(url))
            except Exception as exc:
                return self.send_json(422, {"error": clean_error(exc)})

        if path == "/api/search":
            query = str(body.get("query") or "").strip()[:200]
            where = str(body.get("source") or "youtube").lower()
            if not query:
                return self.send_json(400, {"error": "Type something to search for."})
            if where not in SEARCHES:
                return self.send_json(400, {"error": "Search YouTube or SoundCloud."})
            try:
                limit = min(max(int(body.get("limit") or 12), 1), 25)
                return self.send_json(200, {"results": search(query, where, limit)})
            except Exception as exc:
                return self.send_json(422, {"error": clean_error(exc)})

        if path == "/api/jobs":
            fmt = str(body.get("format") or "mp3").lower()
            try:
                kbps = int(body.get("kbps") or 192)
                rate = int(body["rate"]) if body.get("rate") else None
                out_dir = out_dir_from(body.get("dir"))
            except ValueError as exc:
                return self.send_json(400, {"error": str(exc) if "folder" in str(exc)
                                            else "Pick a listed bitrate and sample rate."})
            if not source_of(url):
                return self.send_json(400, {"error": "Paste a YouTube or SoundCloud link."})
            if fmt not in FORMATS or kbps not in BITRATES or (rate and rate not in RATES):
                return self.send_json(400, {"error": "Pick MP3 or WAV and a listed bitrate."})
            job_id = uuid.uuid4().hex[:12]
            with LOCK:
                JOBS[job_id] = {"id": job_id, "state": "queued", "percent": 0,
                                "format": fmt, "kbps": kbps, "rate": rate, "url": url}
            threading.Thread(target=run_job, args=(job_id, url, fmt, kbps, out_dir, rate),
                             daemon=True).start()
            return self.send_json(202, {"id": job_id})

        if path == "/api/logic":
            target = audio_file(str(body.get("path") or ""))
            if not target:
                return self.send_json(404, {"error": "That file has moved or been deleted."})
            error = import_into_logic(target)
            return self.send_json(409 if error else 200, {"error": error} if error else {"ok": True})

        if path == "/api/folder":
            if not can_choose_folder():
                return self.send_json(501, {"error": "Not available here."})
            picked = choose_folder()
            if not picked:
                return self.send_json(200, {"out": str(OUT_DIR), "cancelled": True})
            if not picked.is_dir():
                return self.send_json(400, {"error": "That folder doesn't exist."})
            OUT_DIR = picked
            save_settings(out_dir=str(picked))
            return self.send_json(200, {"out": str(OUT_DIR)})

        if path == "/api/reveal":
            target = audio_file(str(body.get("path") or ""))
            if not target:
                return self.send_json(404, {"error": "That file has moved or been deleted."})
            reveal(str(target))
            return self.send_json(200, {"ok": True})

        if path == "/api/show" and WINDOW is not None and sys.platform == "win32":
            show_window()
            return self.send_json(200, {"ok": True})

        if path == "/api/quit" and WINDOW is not None:
            self.send_json(200, {"ok": True})
            threading.Timer(0.2, WINDOW.destroy).start()
            return

        self.send_error(404)


def running_port() -> int | None:
    for port in PORTS:
        try:
            with urlopen(f"http://127.0.0.1:{port}/api/ping", timeout=0.5) as r:
                if json.load(r).get("dub") is True:
                    return port
        except Exception:
            continue
    return None


class Server(ThreadingHTTPServer):
    # On Windows this flag would let two programs share one port.
    allow_reuse_address = sys.platform != "win32"


def bind() -> ThreadingHTTPServer:
    for port in PORTS:
        try:
            return Server(("127.0.0.1", port), Handler)
        except OSError:
            continue
    raise SystemExit(f"Ports {PORTS.start} to {PORTS.stop - 1} are all in use.")


def log_to_file() -> None:
    """An app opened by its icon has nowhere to print; keep a log instead."""
    if sys.platform == "darwin":
        log = Path.home() / "Library" / "Logs" / "Dub.log"
    else:
        log = updater.support_dir() / "dub.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    sys.stdout = sys.stderr = open(log, "a", buffering=1, encoding="utf-8")


def update_in_background() -> None:
    try:
        updater.check_for_update(log=print)
    except Exception as exc:
        print(f"yt-dlp update check failed: {exc}")


def run_window(url: str) -> None:
    global WINDOW
    import webview

    WINDOW = webview.create_window(
        "Dub", url, width=920, height=960, min_size=(420, 560),
        background_color="#F6ECB0", text_select=True,
        minimized="--minimized" in sys.argv,  # how the plug-in opens it on Windows
    )
    # Keep localStorage (the list of copies) between launches.
    webview.start(private_mode=False, storage_path=str(updater.support_dir() / "webview"))


def main() -> None:
    if APP:
        log_to_file()
    if APP and sys.platform == "win32":
        if not first_copy():
            if "--minimized" not in sys.argv:
                show_first_copy()
            return
        remember_where()
    if not WINDOWED:
        port = running_port()
        if port:
            print(f"Dub is already running at http://127.0.0.1:{port}/")
            if "--no-browser" not in sys.argv:
                webbrowser.open(f"http://127.0.0.1:{port}/")
            return

    server = bind()
    url = f"http://127.0.0.1:{server.server_address[1]}/"
    print(f"Dub {VERSION} at {url}", flush=True)
    print(f"yt-dlp {yt_dlp.version.__version__} ({YTDLP_SOURCE or 'bundled'}) from "
          f"{Path(yt_dlp.__file__).parent}", flush=True)
    print(f"Files go to {OUT_DIR}", flush=True)
    if APP:
        threading.Thread(target=update_in_background, daemon=True).start()

    if WINDOWED:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        run_window(url)  # returns when the window closes
        print("Window closed; quitting.", flush=True)
        os._exit(0)

    print("Close this window (or press Ctrl+C) to stop it.")
    if "--no-browser" not in sys.argv:
        threading.Timer(0.4, webbrowser.open, args=(url,)).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
