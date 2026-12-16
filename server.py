"""Dub: turn a YouTube or SoundCloud link into an MP3 or WAV in ~/Downloads.

Runs only on this computer (127.0.0.1). Start it with the launcher next to this
file, or `python3 server.py`. Needs the packages in requirements.txt; uses the
system ffmpeg when there is one, otherwise the copy that imageio-ffmpeg ships.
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
import uuid
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse
from urllib.request import urlopen

import yt_dlp

HERE = Path(__file__).resolve().parent
# The launcher installs Deno (YouTube needs a JavaScript runtime) next to this
# Python; put that folder on PATH so yt-dlp finds it without an activated venv.
os.environ["PATH"] = str(Path(sys.executable).parent) + os.pathsep + os.environ.get("PATH", "")
PORT = int(os.environ.get("DUB_PORT", "8765"))
OUT_DIR = Path(os.environ.get("DUB_DIR", Path.home() / "Downloads")).expanduser()
BITRATES = (64, 96, 128, 160, 192, 256, 320)
FORMATS = ("mp3", "wav")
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


def find_ffmpeg() -> str:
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


# ----------------------------------------------------------------- jobs

JOBS: dict[str, dict] = {}
LOCK = threading.Lock()


def update(job_id: str, **fields) -> None:
    with LOCK:
        JOBS[job_id].update(fields)


def run_job(job_id: str, url: str, fmt: str, kbps: int) -> None:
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
    opts["postprocessors"] = post

    try:
        with yt_dlp.YoutubeDL(opts) as ydl:
            info = ydl.extract_info(url, download=False, process=False)
            refuse_playlist(info)
            ydl.process_ie_result(info, download=True)
        made = [p for p in tmp.iterdir() if p.suffix.lower() == f".{fmt}"]
        if not made:
            raise RuntimeError("The conversion finished but no file came out.")
        OUT_DIR.mkdir(parents=True, exist_ok=True)
        final = unique_path(OUT_DIR, made[0].name)
        shutil.move(str(made[0]), final)
        update(job_id, state="done", percent=100, path=str(final), filename=final.name,
               size=final.stat().st_size)
    except Exception as exc:  # report every failure to the page
        update(job_id, state="error", error=clean_error(exc))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def reveal(path: str) -> None:
    if sys.platform == "darwin":
        subprocess.Popen(["open", "-R", path])
    elif sys.platform == "win32":
        subprocess.Popen(["explorer", f"/select,{path}"])
    else:
        subprocess.Popen(["xdg-open", str(Path(path).parent)])


# --------------------------------------------------------------- server

class Handler(BaseHTTPRequestHandler):
    server_version = "Dub/1"

    def log_message(self, fmt, *args):  # keep the terminal quiet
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

    def do_GET(self):
        if not self.allowed_host():
            return self.send_error(403)
        path = urlparse(self.path).path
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
                                 "platform": sys.platform})
        elif path.startswith("/api/jobs/"):
            with LOCK:
                job = dict(JOBS.get(path.rsplit("/", 1)[-1]) or {})
            self.send_json(200 if job else 404, job or {"error": "No such job."})
        else:
            self.send_error(404)

    def do_POST(self):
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

        if path == "/api/jobs":
            fmt = str(body.get("format") or "mp3").lower()
            kbps = int(body.get("kbps") or 192)
            if not source_of(url):
                return self.send_json(400, {"error": "Paste a YouTube or SoundCloud link."})
            if fmt not in FORMATS or kbps not in BITRATES:
                return self.send_json(400, {"error": "Pick MP3 or WAV and a listed bitrate."})
            job_id = uuid.uuid4().hex[:12]
            with LOCK:
                JOBS[job_id] = {"id": job_id, "state": "queued", "percent": 0,
                                "format": fmt, "kbps": kbps}
            threading.Thread(target=run_job, args=(job_id, url, fmt, kbps), daemon=True).start()
            return self.send_json(202, {"id": job_id})

        if path == "/api/reveal":
            target = Path(str(body.get("path") or ""))
            try:
                inside = target.resolve().parent == OUT_DIR.resolve()
            except OSError:
                inside = False
            if not inside or not target.exists():
                return self.send_json(404, {"error": "That file has moved or been deleted."})
            reveal(str(target))
            return self.send_json(200, {"ok": True})

        self.send_error(404)


def already_running(port: int) -> bool:
    try:
        with urlopen(f"http://127.0.0.1:{port}/api/ping", timeout=1) as r:
            return json.load(r).get("dub") is True
    except Exception:
        return False


def main() -> None:
    url = f"http://127.0.0.1:{PORT}/"
    if already_running(PORT):
        print(f"Dub is already running at {url}")
        webbrowser.open(url)
        return
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    print(f"Dub is running at {url}")
    print(f"Files go to {OUT_DIR}")
    print("Close this window (or press Ctrl+C) to stop it.")
    if "--no-browser" not in sys.argv:
        threading.Timer(0.4, webbrowser.open, args=(url,)).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
