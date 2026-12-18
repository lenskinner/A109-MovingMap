#!/usr/bin/env python3
"""
download_stadia.py  --  Download Stadia Maps Stamen Terrain tiles for offline use.

Usage:
    python download_stadia.py --api-key YOUR_KEY [options]

Options:
    --api-key   KEY     Stadia Maps API key (required)
    --out-dir   DIR     Output directory (default: tiles\topo alongside this script)
    --lat-min   FLOAT   South bound  (default: 51.0)
    --lat-max   FLOAT   North bound  (default: 53.5)
    --lon-min   FLOAT   West bound   (default: -5.5)
    --lon-max   FLOAT   East bound   (default: -1.0)
    --zoom-min  INT     Min zoom level (default: 7)
    --zoom-max  INT     Max zoom level (default: 14)
    --delay     FLOAT   Seconds between requests (default: 0.1)
    --force             Re-download tiles even if they exist on disk
"""

import os
import math
import time
import argparse
import urllib.request
import urllib.error

STADIA_URL = "https://tiles.stadiamaps.com/tiles/stamen_terrain/{z}/{x}/{y}.png?api_key={key}"

HEADERS = {
    "User-Agent": "MovingMapFTD/1.0 offline-tile-downloader (educational FTD use)"
}

# ---------------------------------------------------------------------------
def lon_to_x(lon: float, z: int) -> int:
    return int((lon + 180.0) / 360.0 * (1 << z))

def lat_to_y(lat: float, z: int) -> int:
    lat_r = math.radians(lat)
    return int(
        (1.0 - math.log(math.tan(lat_r) + 1.0 / math.cos(lat_r)) / math.pi)
        / 2.0 * (1 << z)
    )

def tile_path(out_dir: str, z: int, x: int, y: int) -> str:
    return os.path.join(out_dir, str(z), str(x), str(y) + ".png")

def download_tile(out_dir: str, z: int, x: int, y: int,
                  api_key: str, delay: float, force: bool) -> str:
    path = tile_path(out_dir, z, x, y)
    if not force and os.path.exists(path):
        return "skip"

    os.makedirs(os.path.dirname(path), exist_ok=True)
    url = STADIA_URL.format(z=z, x=x, y=y, key=api_key)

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
        if e.code == 429:
            print("  Rate limited -- sleeping 5s", flush=True)
            time.sleep(5)
        else:
            time.sleep(delay * 2)
        return "fail"
    except Exception as e:
        print(f"  ERR  z={z} x={x} y={y} : {e}", flush=True)
        return "fail"

# ---------------------------------------------------------------------------
def main():
    parser = argparse.ArgumentParser(
        description="Download Stadia Stamen Terrain tiles for offline use.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )

    script_dir = os.path.dirname(os.path.abspath(__file__))
    default_out = os.path.join(script_dir, "tiles", "topo")

    parser.add_argument("--api-key",  required=True)
    parser.add_argument("--out-dir",  default=default_out)
    parser.add_argument("--lat-min",  type=float, default=51.0)
    parser.add_argument("--lat-max",  type=float, default=53.5)
    parser.add_argument("--lon-min",  type=float, default=-5.5)
    parser.add_argument("--lon-max",  type=float, default=-1.0)
    parser.add_argument("--zoom-min", type=int,   default=7)
    parser.add_argument("--zoom-max", type=int,   default=14)
    parser.add_argument("--delay",    type=float, default=0.1)
    parser.add_argument("--force",    action="store_true")

    args = parser.parse_args()

    print(f"Output dir : {args.out_dir}")
    print(f"Bounds     : lat {args.lat_min}-{args.lat_max}  lon {args.lon_min}-{args.lon_max}")
    print(f"Zoom       : {args.zoom_min}-{args.zoom_max}")
    print(f"Delay      : {args.delay}s   Force: {args.force}")
    print()

    total_ok = total_skip = total_fail = 0

    for z in range(args.zoom_min, args.zoom_max + 1):
        x0 = lon_to_x(args.lon_min, z)
        x1 = lon_to_x(args.lon_max, z)
        y0 = lat_to_y(args.lat_max, z)
        y1 = lat_to_y(args.lat_min, z)

        max_tile = (1 << z) - 1
        x0 = max(0, x0); x1 = min(max_tile, x1)
        y0 = max(0, y0); y1 = min(max_tile, y1)

        count = (x1 - x0 + 1) * (y1 - y0 + 1)
        print(f"z={z:2d}  x={x0}-{x1}  y={y0}-{y1}  ({count} tiles)")

        done = 0
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1):
                result = download_tile(
                    args.out_dir, z, x, y, args.api_key, args.delay, args.force
                )
                done += 1
                if   result == "ok":   total_ok   += 1
                elif result == "skip": total_skip += 1
                else:                  total_fail += 1

                if done % 100 == 0:
                    print(f"  {done}/{count}  ok={total_ok} skip={total_skip} fail={total_fail}",
                          flush=True)

        print(f"  z={z} done.  ok={total_ok} skip={total_skip} fail={total_fail}")

    print()
    print(f"Finished.  ok={total_ok}  skipped={total_skip}  failed={total_fail}")

if __name__ == "__main__":
    main()
