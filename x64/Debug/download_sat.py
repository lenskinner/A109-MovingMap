#!/usr/bin/env python3
"""
download_sat.py  --  Download Esri World Imagery satellite tiles for offline use.

Usage:
    python download_sat.py [options]

Options:
    --out-dir   DIR     Output directory (default: tiles\sat alongside this script)
    --lat-min   FLOAT   South bound  (default: 49.0)
    --lat-max   FLOAT   North bound  (default: 61.5)
    --lon-min   FLOAT   West bound   (default: -11.0)
    --lon-max   FLOAT   East bound   (default:   2.5)
    --zoom-min  INT     Min zoom level (default: 5)
    --zoom-max  INT     Max zoom level (default: 10)
    --delay     FLOAT   Seconds between requests (default: 0.05)
    --skip-existing     Skip tiles already on disk (default: True)
    --force             Re-download tiles even if they exist

Examples:
    # Full UK + Ireland, z5-10 (default)
    python download_sat.py

    # Custom output dir
    python download_sat.py --out-dir C:\$imProjects\MovingMapMFC\x64\Debug\tiles\sat

    # Only high zoom around London
    python download_sat.py --lat-min 51.2 --lat-max 51.8 --lon-min -0.6 --lon-max 0.4 --zoom-min 9 --zoom-max 10

    # Re-download everything (ignore existing)
    python download_sat.py --force
"""

import os
import sys
import math
import time
import argparse
import urllib.request
import urllib.error

# ---------------------------------------------------------------------------
ESRI_URL = (
    "https://server.arcgisonline.com/ArcGIS/rest/services"
    "/World_Imagery/MapServer/tile/{z}/{y}/{x}"
)
HEADERS = {"User-Agent": "Mozilla/5.0 (compatible; tile-downloader/1.0)"}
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


def download_tile(out_dir: str, z: int, x: int, y: int,
                  delay: float, force: bool) -> str:
    """Download one tile. Returns 'ok', 'skip', or 'fail'."""
    path = tile_path(out_dir, z, x, y)

    if not force and os.path.exists(path):
        return "skip"

    os.makedirs(os.path.dirname(path), exist_ok=True)

    url = ESRI_URL.format(z=z, x=x, y=y)
    try:
        req = urllib.request.Request(url, headers=HEADERS)
        with urllib.request.urlopen(req, timeout=15) as resp:
            data = resp.read()

        # Esri returns a 1x1 blank PNG (~68 bytes) for ocean tiles -- save
        # it anyway so we don't keep re-requesting it
        with open(path, "wb") as f:
            f.write(data)

        time.sleep(delay)
        return "ok"

    except urllib.error.HTTPError as e:
        print(f"  HTTP {e.code}  z={z} x={x} y={y}", flush=True)
        return "fail"
    except Exception as e:
        print(f"  ERR  z={z} x={x} y={y} : {e}", flush=True)
        return "fail"


def main():
    parser = argparse.ArgumentParser(
        description="Download Esri World Imagery satellite tiles.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )

    script_dir = os.path.dirname(os.path.abspath(__file__))
    default_out = os.path.join(script_dir, "tiles", "sat")

    parser.add_argument("--out-dir",   default=default_out,
                        help="Output root directory  (default: tiles\\sat next to script)")
    parser.add_argument("--lat-min",   type=float, default=49.0,
                        help="South latitude bound   (default: 49.0)")
    parser.add_argument("--lat-max",   type=float, default=61.5,
                        help="North latitude bound   (default: 61.5)")
    parser.add_argument("--lon-min",   type=float, default=-11.0,
                        help="West longitude bound   (default: -11.0)")
    parser.add_argument("--lon-max",   type=float, default=2.5,
                        help="East longitude bound   (default: 2.5)")
    parser.add_argument("--zoom-min",  type=int,   default=5,
                        help="Minimum zoom level     (default: 5)")
    parser.add_argument("--zoom-max",  type=int,   default=10,
                        help="Maximum zoom level     (default: 10)")
    parser.add_argument("--delay",     type=float, default=0.05,
                        help="Seconds between requests (default: 0.05)")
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
