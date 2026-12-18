"""
check_tiles.py  --  Audit the existing tile cache

Scans the tiles\ folder and reports:
  - Which layers exist
  - Which zoom levels exist per layer
  - Total tile count per layer/zoom
  - Any zero-byte or corrupt PNG files
  - Coverage gaps (missing tiles in the grid)

Run from the x64\Debug directory alongside the exe:
    python check_tiles.py

Or specify the tiles directory:
    python check_tiles.py --dir C:\path\to\tiles
"""

import argparse
import math
import os
import struct

# -----------------------------------------------------------------------
# Minimal PNG validity check -- just verify the 8-byte PNG signature
# -----------------------------------------------------------------------
PNG_SIG = b'\x89PNG\r\n\x1a\n'

def is_valid_png(path: str) -> bool:
    try:
        with open(path, 'rb') as f:
            sig = f.read(8)
        return sig == PNG_SIG
    except Exception:
        return False

# -----------------------------------------------------------------------
# Web Mercator: lat/lon -> tile x,y at zoom z
# -----------------------------------------------------------------------
def lat_lon_to_tile(lat: float, lon: float, z: int):
    n = 2 ** z
    x = int((lon + 180.0) / 360.0 * n)
    lat_r = math.radians(lat)
    y = int((1.0 - math.log(math.tan(lat_r) + 1.0 / math.cos(lat_r)) / math.pi) / 2.0 * n)
    return max(0, min(x, n-1)), max(0, min(y, n-1))

def tile_range_for_bbox(lat_min, lat_max, lon_min, lon_max, z):
    x_min, y_min = lat_lon_to_tile(lat_max, lon_min, z)
    x_max, y_max = lat_lon_to_tile(lat_min, lon_max, z)
    return x_min, x_max, y_min, y_max

# -----------------------------------------------------------------------
def scan_tiles(tiles_dir: str, check_bbox=None):
    if not os.path.isdir(tiles_dir):
        print(f"ERROR: tiles directory not found: {tiles_dir}")
        return

    print(f"Scanning: {os.path.abspath(tiles_dir)}")
    print()

    layers = sorted([d for d in os.listdir(tiles_dir)
                     if os.path.isdir(os.path.join(tiles_dir, d))])

    if not layers:
        print("No layer folders found. Expected: osm, sat, aero")
        return

    total_files = 0
    total_bad   = 0

    for layer in layers:
        layer_dir = os.path.join(tiles_dir, layer)
        zoom_dirs = sorted([d for d in os.listdir(layer_dir)
                            if os.path.isdir(os.path.join(layer_dir, d))
                            and d.isdigit()], key=int)

        if not zoom_dirs:
            print(f"Layer '{layer}': empty")
            continue

        print(f"{'='*60}")
        print(f"Layer: {layer}")
        print(f"{'='*60}")

        layer_total = 0
        layer_bad   = 0

        for z_str in zoom_dirs:
            z = int(z_str)
            z_dir = os.path.join(layer_dir, z_str)

            x_dirs = sorted([d for d in os.listdir(z_dir)
                             if os.path.isdir(os.path.join(z_dir, d))
                             and d.isdigit()], key=int)

            tile_count  = 0
            bad_count   = 0
            x_vals      = []
            y_vals_all  = []

            for x_str in x_dirs:
                x = int(x_str)
                x_dir = os.path.join(z_dir, x_str)
                pngs = [f for f in os.listdir(x_dir) if f.endswith('.png')]
                for png in pngs:
                    y = int(png[:-4])  # strip .png
                    path = os.path.join(x_dir, png)
                    sz = os.path.getsize(path)
                    if sz == 0 or not is_valid_png(path):
                        bad_count += 1
                        print(f"  BAD: z={z} x={x} y={y} size={sz}")
                    else:
                        tile_count += 1
                    x_vals.append(x)
                    y_vals_all.append(y)

            if tile_count == 0 and bad_count == 0:
                print(f"  z={z:2d}: (empty)")
                continue

            x_range = f"{min(x_vals)}..{max(x_vals)}" if x_vals else "-"
            y_range = f"{min(y_vals_all)}..{max(y_vals_all)}" if y_vals_all else "-"

            # Coverage check against UK bbox if requested
            gap_info = ""
            if check_bbox:
                lat_min, lat_max, lon_min, lon_max = check_bbox
                xm, xM, ym, yM = tile_range_for_bbox(lat_min, lat_max, lon_min, lon_max, z)
                expected = (xM - xm + 1) * (yM - ym + 1)
                # Count tiles we actually have within the bbox
                have = sum(1 for xi, yi in zip(x_vals, y_vals_all)
                           if xm <= xi <= xM and ym <= yi <= yM)
                pct = 100 * have // expected if expected > 0 else 0
                gap_info = f"  UK coverage: {have}/{expected} ({pct}%)  bbox x={xm}..{xM} y={ym}..{yM}"

            bad_str = f"  BAD={bad_count}" if bad_count else ""
            print(f"  z={z:2d}: {tile_count:5d} tiles  x={x_range}  y={y_range}{bad_str}{gap_info}")

            layer_total += tile_count
            layer_bad   += bad_count

        print(f"  Total: {layer_total} valid tiles, {layer_bad} bad")
        print()
        total_files += layer_total
        total_bad   += layer_bad

    print(f"{'='*60}")
    print(f"Grand total: {total_files} valid tiles, {total_bad} bad/corrupt")

# -----------------------------------------------------------------------
def main():
    parser = argparse.ArgumentParser(description="Audit tile cache for MovingMapMFC")
    parser.add_argument("--dir", default="tiles", help="Path to tiles folder (default: tiles)")
    parser.add_argument("--check-uk", action="store_true",
                        help="Check coverage against UK bounding box")
    args = parser.parse_args()

    bbox = (49.5, 61.0, -8.5, 2.0) if args.check_uk else None
    scan_tiles(args.dir, check_bbox=bbox)

if __name__ == "__main__":
    main()
