#!/usr/bin/env python3
"""Legacy of the Chaos Soul - map maker.

Run:      python3 "map maker/map_maker.py"
          or use the prebuilt "LOTCS Map Maker.exe" / "lotcs-map-maker".
Then:     edit maps in your browser, press Save.
          Files go to <repo>/maps/*.lotcsmap (and are mirrored to bin/maps if it exists).

The game (LOTCS.EXE) scans "maps\\*.lotcsmap" next to the EXE and lists them in
the Maps menu, so rebuilding (or copying to bin/maps) makes new maps appear.

No third-party packages are used - only the Python standard library.
"""

import argparse
import json
import os
import re
import struct
import sys
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

# Frozen (PyInstaller) builds keep editor.html inside the executable, but maps
# must live next to the executable, not in the temporary extraction folder.
FROZEN = bool(getattr(sys, "frozen", False))
if FROZEN:
    BUNDLE_DIR = getattr(sys, "_MEIPASS", os.path.dirname(os.path.abspath(sys.executable)))
    EXE_DIR = os.path.dirname(os.path.abspath(sys.executable))

    def _project_dir(path):
        return (os.path.isdir(os.path.join(path, "maps")) or
                os.path.isdir(os.path.join(path, "bin")))

    # The exe normally sits in "map maker", one level below the repo root.
    # If it was copied next to the game / maps folder, use that folder instead.
    if _project_dir(EXE_DIR):
        ROOT = EXE_DIR
    elif _project_dir(os.path.dirname(EXE_DIR)):
        ROOT = os.path.dirname(EXE_DIR)
    else:
        ROOT = EXE_DIR
else:
    BUNDLE_DIR = os.path.dirname(os.path.abspath(__file__))
    ROOT = os.path.dirname(BUNDLE_DIR)

MAPS_DIR = os.path.join(ROOT, "maps")
BUILD_MAPS_DIR = os.path.join(ROOT, "bin", "maps")
EDITOR_HTML = os.path.join(BUNDLE_DIR, "editor.html")

MAGIC = b"LOTM"
VERSION = 1
HEADER_SIZE = 44
BOX_SIZE = 36
MAX_BOXES = 170          # map.c: MAP_MAX_BOXES
COORD_LIMIT = 1000.0
SKY_COLOR = 0xFF8899DD   # power3d.h SKYCOLOR
WHITE = 0xFFFFFFFF

HEADER = struct.Struct("<4sHHI6fII")   # magic version header_size count spawn*5 kill_y sky reserved
BOX = struct.Struct("<6fI3hBB")        # x0 z0 x1 z1 y0 y1 colour tex_x tex_z tex_top collide flags

TEXTURE_SLOTS = [
    {"slot": -1, "name": "Flat colour"},
    {"slot": 0, "name": "Wall (gym_wall.bmp)"},
    {"slot": 1, "name": "Crate (crate16.bmp)"},
    {"slot": 2, "name": "Floor (gym_floor.bmp)"},
    {"slot": 3, "name": "Ceiling (gym_top.bmp)"},
]


# ---------------------------------------------------------------------------
# map data
# ---------------------------------------------------------------------------

def new_map():
    return {
        "spawn": {"x": 0.0, "y": 0.0, "z": -12.0, "yaw": 0.0, "pitch": 0.0},
        "kill_y": -64.0,
        "sky_color": SKY_COLOR,
        "boxes": [
            box(-16, -16, 16, 16, -1, 0, tex_top=2, tex_x=2, tex_z=2),
        ],
    }


def box(x0, z0, x1, z1, y0, y1, tex_top=2, tex_x=2, tex_z=2, collide=True,
        bottom=True, color=WHITE):
    return {
        "x0": float(x0), "z0": float(z0), "x1": float(x1), "z1": float(z1),
        "y0": float(y0), "y1": float(y1),
        "color": int(color) & 0xFFFFFFFF,
        "tex_x": int(tex_x), "tex_z": int(tex_z), "tex_top": int(tex_top),
        "collide": bool(collide), "bottom": bool(bottom),
    }


def demo_map():
    """A small arena so there is something to walk around in immediately."""
    boxes = [
        box(-20, -20, 20, 20, -1, 0, tex_top=2, tex_x=2, tex_z=2),          # floor
        box(-21, 20, 21, 21, 0, 4, tex_top=0, tex_x=0, tex_z=0),           # +Z wall
        box(-21, -21, 21, -20, 0, 4, tex_top=0, tex_x=0, tex_z=0),         # -Z wall
        box(20, -20, 21, 20, 0, 4, tex_top=0, tex_x=0, tex_z=0),           # +X wall
        box(-21, -20, -20, 20, 0, 4, tex_top=0, tex_x=0, tex_z=0),         # -X wall
        box(-2, 6, 2, 10, 0, 2, tex_top=1, tex_x=1, tex_z=1),              # crate
    ]
    # four stairs climbing the -X side of the crate
    for s in range(4):
        boxes.append(box(-6 + s, 6, -5 + s, 10, 0, 0.5 * (s + 1),
                         tex_top=1, tex_x=1, tex_z=1))
    return {
        "spawn": {"x": 0.0, "y": 0.0, "z": -10.0, "yaw": 0.0, "pitch": 0.0},
        "kill_y": -64.0,
        "sky_color": SKY_COLOR,
        "boxes": boxes,
    }


def _num(value, what):
    try:
        n = float(value)
    except (TypeError, ValueError):
        raise ValueError("%s must be a number" % what)
    if n != n or abs(n) > COORD_LIMIT:
        raise ValueError("%s is out of range" % what)
    return n


def _tex(value, what):
    try:
        n = int(value)
    except (TypeError, ValueError):
        raise ValueError("%s must be a texture slot" % what)
    if n < -1 or n > 3:
        raise ValueError("%s must be -1..3" % what)
    return n


def normalize_map(data):
    """Validate/normalise the JSON structure used by the editor and API."""
    if not isinstance(data, dict):
        raise ValueError("map must be an object")
    raw_boxes = data.get("boxes")
    if not isinstance(raw_boxes, list):
        raise ValueError("boxes must be a list")
    if len(raw_boxes) > MAX_BOXES:
        raise ValueError("a map can hold at most %d boxes" % MAX_BOXES)

    out_boxes = []
    for i, b in enumerate(raw_boxes):
        if not isinstance(b, dict):
            raise ValueError("box %d is not an object" % i)
        x0 = _num(b.get("x0"), "box %d x0" % i)
        z0 = _num(b.get("z0"), "box %d z0" % i)
        x1 = _num(b.get("x1"), "box %d x1" % i)
        z1 = _num(b.get("z1"), "box %d z1" % i)
        y0 = _num(b.get("y0"), "box %d y0" % i)
        y1 = _num(b.get("y1"), "box %d y1" % i)
        if not (x0 < x1 and z0 < z1 and y0 < y1):
            raise ValueError("box %d must have min < max on every axis" % i)
        try:
            color = int(b.get("color", WHITE)) & 0xFFFFFFFF
        except (TypeError, ValueError):
            raise ValueError("box %d colour must be a number" % i)
        out_boxes.append({
            "x0": x0, "z0": z0, "x1": x1, "z1": z1, "y0": y0, "y1": y1,
            "color": color,
            "tex_x": _tex(b.get("tex_x", 0), "box %d tex_x" % i),
            "tex_z": _tex(b.get("tex_z", 0), "box %d tex_z" % i),
            "tex_top": _tex(b.get("tex_top", 2), "box %d tex_top" % i),
            "collide": bool(b.get("collide", True)),
            "bottom": bool(b.get("bottom", True)),
        })

    spawn = data.get("spawn") or {}
    out_spawn = {
        "x": _num(spawn.get("x", 0.0), "spawn x"),
        "y": _num(spawn.get("y", 0.0), "spawn y"),
        "z": _num(spawn.get("z", 0.0), "spawn z"),
        "yaw": _num(spawn.get("yaw", 0.0), "spawn yaw"),
        "pitch": _num(spawn.get("pitch", 0.0), "spawn pitch"),
    }
    kill_y = _num(data.get("kill_y", -64.0), "kill_y")
    try:
        sky = int(data.get("sky_color", SKY_COLOR)) & 0xFFFFFFFF
    except (TypeError, ValueError):
        raise ValueError("sky colour must be a number")

    return {
        "spawn": out_spawn,
        "kill_y": kill_y,
        "sky_color": sky,
        "boxes": out_boxes,
    }


# ---------------------------------------------------------------------------
# binary format (keep in sync with map.c)
# ---------------------------------------------------------------------------

def map_to_bytes(data):
    d = normalize_map(data)
    sp = d["spawn"]
    out = bytearray(HEADER.pack(
        MAGIC, VERSION, HEADER_SIZE, len(d["boxes"]),
        sp["x"], sp["y"], sp["z"], sp["yaw"], sp["pitch"],
        d["kill_y"], d["sky_color"], 0,
    ))
    for b in d["boxes"]:
        out += BOX.pack(
            b["x0"], b["z0"], b["x1"], b["z1"], b["y0"], b["y1"],
            b["color"], b["tex_x"], b["tex_z"], b["tex_top"],
            1 if b["collide"] else 0,
            1 if b["bottom"] else 0,
        )
    return bytes(out)


def map_from_bytes(blob):
    if len(blob) < HEADER_SIZE:
        raise ValueError("file is too short")
    magic, version, header_size, count = struct.unpack_from("<4sHHI", blob, 0)
    if magic != MAGIC:
        raise ValueError("not a LOTCS map file")
    if version != VERSION or header_size != HEADER_SIZE:
        raise ValueError("unsupported map version")
    if count > MAX_BOXES:
        raise ValueError("too many boxes")
    need = HEADER_SIZE + count * BOX_SIZE
    if len(blob) < need:
        raise ValueError("file ends early")

    sx, sy, sz, syaw, spitch, kill_y, sky, _reserved = struct.unpack_from("<6fII", blob, 12)
    boxes = []
    off = HEADER_SIZE
    for _ in range(count):
        (x0, z0, x1, z1, y0, y1, color,
         tx, tz, tt, collide, flags) = BOX.unpack_from(blob, off)
        off += BOX_SIZE
        boxes.append({
            "x0": x0, "z0": z0, "x1": x1, "z1": z1, "y0": y0, "y1": y1,
            "color": color, "tex_x": tx, "tex_z": tz, "tex_top": tt,
            "collide": bool(collide), "bottom": bool(flags & 1),
        })
    return {
        "spawn": {"x": sx, "y": sy, "z": sz, "yaw": syaw, "pitch": spitch},
        "kill_y": kill_y,
        "sky_color": sky,
        "boxes": boxes,
    }


# ---------------------------------------------------------------------------
# files
# ---------------------------------------------------------------------------

def safe_name(name):
    if not isinstance(name, str):
        raise ValueError("map name must be text")
    name = name.strip()
    if name.lower().endswith(".lotcsmap"):
        name = name[:-len(".lotcsmap")]
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 _.-]{0,59}", name or ""):
        raise ValueError("map name must be 1-60 letters, digits, spaces, _ . or -")
    if ".." in name:
        raise ValueError("invalid map name")
    return name


def map_filename(name):
    return safe_name(name) + ".lotcsmap"


def list_maps():
    seen = set()
    maps = []
    for folder, where in ((MAPS_DIR, "maps"), (BUILD_MAPS_DIR, "bin/maps")):
        if not os.path.isdir(folder):
            continue
        for fname in sorted(os.listdir(folder), key=str.lower):
            if not fname.lower().endswith(".lotcsmap"):
                continue
            label = fname[:-len(".lotcsmap")]
            if label.lower() in seen:
                continue
            seen.add(label.lower())
            path = os.path.join(folder, fname)
            maps.append({
                "name": label,
                "where": where,
                "bytes": os.path.getsize(path) if os.path.isfile(path) else 0,
            })
    return maps


def find_map(name):
    fname = map_filename(name)
    for folder in (MAPS_DIR, BUILD_MAPS_DIR):
        path = os.path.join(folder, fname)
        if os.path.isfile(path):
            return path
    return None


def write_bytes(path, blob):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(blob)
    os.replace(tmp, path)


def save_map(name, data):
    fname = map_filename(name)
    blob = map_to_bytes(data)
    paths = [os.path.join(MAPS_DIR, fname)]
    if os.path.isdir(BUILD_MAPS_DIR):
        paths.append(os.path.join(BUILD_MAPS_DIR, fname))
    for path in paths:
        write_bytes(path, blob)
    return paths


def delete_map(name):
    fname = map_filename(name)
    removed = []
    for folder in (MAPS_DIR, BUILD_MAPS_DIR):
        path = os.path.join(folder, fname)
        if os.path.isfile(path):
            os.remove(path)
            removed.append(path)
    return removed


# ---------------------------------------------------------------------------
# local web server
# ---------------------------------------------------------------------------

class Handler(BaseHTTPRequestHandler):
    server_version = "LOTCSMapMaker/1.0"

    def log_message(self, fmt, *args):
        pass

    def _json(self, obj, status=200):
        body = json.dumps(obj).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _error(self, message, status=400):
        self._json({"ok": False, "error": str(message)}, status)

    def _body(self):
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            raise ValueError("bad request length")
        if length < 0 or length > 4 * 1024 * 1024:
            raise ValueError("request too large")
        raw = self.rfile.read(length) if length else b"{}"
        try:
            return json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            raise ValueError("request body is not valid JSON")

    def do_GET(self):
        url = urlparse(self.path)
        query = parse_qs(url.query)
        try:
            if url.path in ("/", "/index.html"):
                try:
                    with open(EDITOR_HTML, "rb") as f:
                        body = f.read()
                except OSError as exc:
                    self._error("cannot read editor.html: %s" % exc, 500)
                    return
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(body)))
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                self.wfile.write(body)
                return

            if url.path == "/api/list":
                self._json({
                    "ok": True,
                    "maps": list_maps(),
                    "maps_dir": MAPS_DIR,
                    "build_dir": BUILD_MAPS_DIR,
                    "build_exists": os.path.isdir(BUILD_MAPS_DIR),
                    "max_boxes": MAX_BOXES,
                    "textures": TEXTURE_SLOTS,
                })
                return

            if url.path == "/api/new":
                self._json({"ok": True, "map": new_map()})
                return

            if url.path == "/api/load":
                name = (query.get("name") or [""])[0]
                path = find_map(name)
                if not path:
                    self._error("map not found")
                    return
                with open(path, "rb") as f:
                    data = map_from_bytes(f.read())
                data["name"] = safe_name(name)
                self._json({"ok": True, "map": data})
                return

            if url.path == "/favicon.ico":
                self.send_response(204)
                self.end_headers()
                return
        except ValueError as exc:
            self._error(exc)
            return
        except OSError as exc:
            self._error(exc, 500)
            return
        self._error("not found", 404)

    def do_POST(self):
        url = urlparse(self.path)
        try:
            data = self._body()
            if url.path == "/api/save":
                name = data.get("name", "")
                blob_map = data.get("map", {})
                paths = save_map(name, blob_map)
                self._json({"ok": True, "name": safe_name(name), "paths": paths})
                return
            if url.path == "/api/delete":
                removed = delete_map(data.get("name", ""))
                self._json({"ok": True, "removed": removed})
                return
            if url.path == "/api/demo":
                name = data.get("name") or "arena"
                paths = save_map(name, demo_map())
                self._json({"ok": True, "name": safe_name(name), "paths": paths})
                return
        except ValueError as exc:
            self._error(exc)
            return
        except OSError as exc:
            self._error(exc, 500)
            return
        self._error("not found", 404)


def serve(host, port, open_browser):
    os.makedirs(MAPS_DIR, exist_ok=True)
    httpd = ThreadingHTTPServer((host, port), Handler)
    url = "http://%s:%d/" % (host, httpd.server_address[1])
    print("LOTCS map maker:", url)
    print("  maps folder :", MAPS_DIR)
    print("  build copy  :", BUILD_MAPS_DIR, "(mirrored on save when present)")
    print("  Ctrl+C to stop")
    if open_browser:
        webbrowser.open(url)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nbye")
    finally:
        httpd.server_close()


def main(argv=None):
    ap = argparse.ArgumentParser(description="Legacy of the Chaos Soul map maker")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=8765)
    ap.add_argument("--no-browser", action="store_true", help="do not open a browser")
    ap.add_argument("--demo", nargs="?", const="arena", metavar="NAME",
                    help="write the sample arena map and exit")
    ap.add_argument("--list", action="store_true", help="list maps and exit")
    args = ap.parse_args(argv)

    if args.list:
        for m in list_maps():
            print("%-24s %6d bytes  (%s)" % (m["name"], m["bytes"], m["where"]))
        return 0

    if args.demo:
        paths = save_map(args.demo, demo_map())
        for p in paths:
            print("wrote", p)
        return 0

    serve(args.host, args.port, not args.no_browser)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except ValueError as exc:
        print("error:", exc, file=sys.stderr)
        sys.exit(1)
