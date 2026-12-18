#!/usr/bin/env python3
"""
download_osm.py  --  Download OpenStreetMap standard tiles for offline use.

Usage:
    python download_osm.py [options]

Options:
    --out-dir   DIR     Output directory (default: tiles\osm alongside this script)
    --lat-min   FLOAT   South bound  (default: 48.5)
    --lat-max   FLOAT   North bound  (default: 62.0)
    --lon-min   FLOAT   West bound   (default: -11.0)
    --lon-max   FLOAT   East bound   (default:   3.0)
    --zoom-min  INT     Min zoom level (default: 4)
    --zoom-max  INT     Max zoom level (default: 10)
    --delay     FLOAT   Seconds between requests (default: 0.1)
    --force             Re-download tiles even if they exist on disk

Examples:
    # Full UK + Ireland, z4-10 (default)
    python download_osm.py

    # Custom output dir
    python download_osm.py --out-dir C:\\$imProjects\\MovingMapMFC\\x64\\Debug\\tiles\\osm

    # Re-download everything
    python download_osm.py --force

    # Only patch missing tiles at z6-8
    python download_osm.py --zoom-min 6 --zoom-max 8

Notes:
    OSM tile usage policy requires a valid User-Agent and rate limiting.
    Default delay of 0.1s keeps requests well within acceptable limits.
    See https://operations.osmfoundation.org/policies/tiles/ for full policy.
"""

import os
import sys
import math
import time
import argparse
import urllib.request
import urllib.error

# ---------------------------------------------------------------------------
# OSM tile servers -- round-robin across a/b/c subdomains
OSM_SERVERS = [
    "https://a.tile.openstreetmap.org/{z}/{x}/{y}.png",
    "https://b.tile.openstreetmap.org/{z}/{x}/{y}.png",
    "https://c.tile.openstreetmap.org/{z}/{x}/{y}.png",
]
HEADERS = {
    "User-Agent": "MovingMapMFC/1.0 offline-tile-downloader (educational FTD use)"
}
# ---------------------------------------------------------------------------


def lon_to_x(lon: float, z: int) -> int:
    return int((lon + 180.0) / 360.0 * (1 << z))


def lat_to_y(lat: float, z: int) -> int:
    lat_r = math.radians(lat)
    return int(
        (1.0 - math.log(math.tan(lat_r) + 1.0 / math.cos(lat_r)) / math.pi)
        / 2.0
        * (1 << z)
    )


def tile_path(out_dir: str, z: int, x: int, y: int) -> str:
    return os.path.join(out_dir, str(z), str(x), str(y) + ".png")


_server_idx = 0

def next_server(z: int, x: int, y: int) -> str:
    global _server_idx
    url = OSM_SERVERS[_server_idx % len(OSM_SERVERS)].format(z=z, x=x, y=y)
    _server_idx += 1
    return url


def download_tile(out_dir: str, z: int, x: int, y: int,
                  delay: float, force: bool) -> str:
    """Download one tile. Returns 'ok', 'skip', or 'fail'."""
    path = tile_path(out_dir, z, x, y)

    if not force and os.path.exists(path):
        return "skip"

    os.makedirs(os.path.dirname(path), exist_ok=True)

    url = next_server(z, x, y)
    try:
        req = urllib.request.Request(url, headers=HEADERS)
        with urllib.request.urlopen(req, timeout=15) as resp:
            data = resp.read()

        with open(path, "wb") as f:
            f.write(data)

        time.sleep(delay)
        return "ok"

    except urllib.error.HTTPError as e:
        print(f"  HTTP {e.code}  z={z} x={x} y={y}", flush=True)
        time.sleep(delay * 2)  # back off on error
        return "fail"
    except Exception as e:
        print(f"  ERR  z={z} x={x} y={y} : {e}", flush=True)
        return "fail"


def main():
    parser = argparse.ArgumentParser(
        description="Download OpenStreetMap tiles for offline use.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )

    script_dir = os.path.dirname(os.path.abspath(__file__))
    default_out = os.path.join(script_dir, "tiles", "osm")

    parser.add_argument("--out-dir",   default=default_out,
                        help="Output root directory  (default: tiles\\osm next to script)")
    parser.add_argument("--lat-min",   type=float, default=48.5,
                        help="South latitude bound   (default: 48.5)")
    parser.add_argument("--lat-max",   type=float, default=62.0,
                        help="North latitude bound   (default: 62.0)")
    parser.add_argument("--lon-min",   type=float, default=-11.0,
                        help="West longitude bound   (default: -11.0)")
    parser.add_argument("--lon-max",   type=float, default=3.0,
                        help="East longitude bound   (default: 3.0)")
    parser.add_argument("--zoom-min",  type=int,   default=4,
                        help="Minimum zoom level     (default: 4)")
    parser.add_argument("--zoom-max",  type=int,   default=10,
                        help="Maximum zoom level     (default: 10)")
    parser.add_argument("--delay",     type=float, default=0.1,
                        help="Seconds between requests (default: 0.1 -- respect OSM policy)")
    parser.add_argument("--force",     action="store_true",
                        help="Re-download tiles that already exist on disk")

    args = parser.parse_args()

    print(f"Output dir : {args.out_dir}")
    print(f"Bounds     : lat {args.lat_min}-{args.lat_max}  "
          f"lon {args.lon_min}-{args.lon_max}")
    print(f"Zoom       : {args.zoom_min}-{args.zoom_max}")
    print(f"Delay      : {args.delay}s   Force: {args.force}")
    print()

    total_ok = total_skip = total_fail = 0

    for z in range(args.zoom_min, args.zoom_max + 1):
        x0 = lon_to_x(args.lon_min, z)
        x1 = lon_to_x(args.lon_max, z)
        y0 = lat_to_y(args.lat_max, z)   # lat_max -> smaller y (north)
        y1 = lat_to_y(args.lat_min, z)   # lat_min -> larger  y (south)

        # Clamp to valid tile range
        max_tile = (1 << z) - 1
        x0 = max(0, x0); x1 = min(max_tile, x1)
        y0 = max(0, y0); y1 = min(max_tile, y1)

        count = (x1 - x0 + 1) * (y1 - y0 + 1)
        print(f"z={z:2d}  x={x0}-{x1}  y={y0}-{y1}  ({count} tiles)")

        done = 0
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1):
                result = download_tile(
                    args.out_dir, z, x, y, args.delay, args.force
                )
                done += 1
                if result == "ok":
                    total_ok += 1
                    if done % 50 == 0:
                        print(f"  {done}/{count}  ok={total_ok} "
                              f"skip={total_skip} fail={total_fail}",
                              flush=True)
                elif result == "skip":
                    total_skip += 1
                else:
                    total_fail += 1

        print(f"  z={z} done.  ok={total_ok} skip={total_skip} fail={total_fail}")

    print()
    print(f"Finished.  ok={total_ok}  skipped={total_skip}  failed={total_fail}")


if __name__ == "__main__":
    main()
