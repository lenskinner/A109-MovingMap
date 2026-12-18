#!/usr/bin/env python3
"""
download_aero.py  --  Download OpenAIP aeronautical chart tiles for offline use.

Usage:
    python download_aero.py [options]

Options:
    --out-dir   DIR     Output directory (default: tiles\aero alongside this script)
    --api-key   KEY     OpenAIP API key (required -- get free key at www.openaip.net)
    --lat-min   FLOAT   South bound  (default: 48.5)
    --lat-max   FLOAT   North bound  (default: 62.0)
    --lon-min   FLOAT   West bound   (default: -11.0)
    --lon-max   FLOAT   East bound   (default:   3.0)
    --zoom-min  INT     Min zoom level (default: 7)   -- OpenAIP minimum is 7
    --zoom-max  INT     Max zoom level (default: 10)
    --delay     FLOAT   Seconds between requests (default: 0.1)
    --force             Re-download tiles even if they exist on disk

Examples:
    # Full UK + Ireland, z7-10
    python download_aero.py --api-key YOUR_KEY_HERE

    # Custom output dir
    python download_aero.py --api-key YOUR_KEY_HERE ^
        --out-dir C:\\$imProjects\\MovingMapMFC\\x64\\Debug\\tiles\\aero

    # Re-download everything
    python download_aero.py --api-key YOUR_KEY_HERE --force

Notes:
    OpenAIP tiles require a free API key from https://www.openaip.net
    Tiles are only available at zoom 7 and above.
    Tiles are transparent PNG overlays -- render on top of OSM base tiles.
"""

import os
import math
import time
import argparse
import urllib.request
import urllib.error

# ---------------------------------------------------------------------------
# OpenAIP tile URL -- requires api_key parameter
AERO_URL = "https://api.tiles.openaip.net/api/data/openaip/{z}/{x}/{y}.png?apiKey={key}"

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


def download_tile(out_dir: str, z: int, x: int, y: int,
                  api_key: str, delay: float, force: bool) -> str:
    """Download one tile. Returns 'ok', 'skip', or 'fail'."""
    path = tile_path(out_dir, z, x, y)

    if not force and os.path.exists(path):
        return "skip"

    os.makedirs(os.path.dirname(path), exist_ok=True)

    url = AERO_URL.format(z=z, x=x, y=y, key=api_key)
    try:
        req = urllib.request.Request(url, headers=HEADERS)
        with urllib.request.urlopen(req, timeout=15) as resp:
            data = resp.read()

        with open(path, "wb") as f:
            f.write(data)

        time.sleep(delay)
        return "ok"

    except urllib.error.HTTPError as e:
        if e.code == 401:
            print(f"\n  ERROR: Invalid API key. Get a free key at https://www.openaip.net\n")
            raise SystemExit(1)
        print(f"  HTTP {e.code}  z={z} x={x} y={y}", flush=True)
        time.sleep(delay * 2)
        return "fail"
    except Exception as e:
        print(f"  ERR  z={z} x={x} y={y} : {e}", flush=True)
        return "fail"


def main():
    parser = argparse.ArgumentParser(
        description="Download OpenAIP aeronautical tiles for offline use.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )

    script_dir = os.path.dirname(os.path.abspath(__file__))
    default_out = os.path.join(script_dir, "tiles", "aero")

    parser.add_argument("--out-dir",   default=default_out,
                        help="Output root directory  (default: tiles\\aero next to script)")
    parser.add_argument("--api-key",   required=True,
                        help="OpenAIP API key  (required -- free at www.openaip.net)")
    parser.add_argument("--lat-min",   type=float, default=48.5,
                        help="South latitude bound   (default: 48.5)")
    parser.add_argument("--lat-max",   type=float, default=62.0,
                        help="North latitude bound   (default: 62.0)")
    parser.add_argument("--lon-min",   type=float, default=-11.0,
                        help="West longitude bound   (default: -11.0)")
    parser.add_argument("--lon-max",   type=float, default=3.0,
                        help="East longitude bound   (default: 3.0)")
    parser.add_argument("--zoom-min",  type=int,   default=7,
                        help="Minimum zoom level     (default: 7 -- OpenAIP minimum)")
    parser.add_argument("--zoom-max",  type=int,   default=10,
                        help="Maximum zoom level     (default: 10)")
    parser.add_argument("--delay",     type=float, default=0.1,
                        help="Seconds between requests (default: 0.1)")
    parser.add_argument("--force",     action="store_true",
                        help="Re-download tiles that already exist on disk")

    args = parser.parse_args()

    print(f"Output dir : {args.out_dir}")
    print(f"API key    : {args.api_key[:6]}{'*' * (len(args.api_key)-6)}")
    print(f"Bounds     : lat {args.lat_min}-{args.lat_max}  "
          f"lon {args.lon_min}-{args.lon_max}")
    print(f"Zoom       : {args.zoom_min}-{args.zoom_max}")
    print(f"Delay      : {args.delay}s   Force: {args.force}")
    print()

    if args.zoom_min < 7:
        print("WARNING: OpenAIP tiles not available below zoom 7. Setting zoom-min to 7.")
        args.zoom_min = 7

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
