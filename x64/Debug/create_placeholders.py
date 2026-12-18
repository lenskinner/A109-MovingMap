#!/usr/bin/env python3
"""
create_placeholders.py  --  Create solid-colour placeholder PNG tiles for
                             ocean/empty tiles that tile servers don't serve.

Scans the tile directory for any tile that is in the expected range but
missing on disk, and creates a solid-colour 256x256 PNG in its place.

Usage:
    python create_placeholders.py [options]

Options:
    --out-dir   DIR     Tile layer root directory (required)
    --lat-min   FLOAT   South bound  (default: 48.5)
    --lat-max   FLOAT   North bound  (default: 62.0)
    --lon-min   FLOAT   West bound   (default: -11.0)
    --lon-max   FLOAT   East bound   (default:   3.0)
    --zoom-min  INT     Min zoom level (default: 4)
    --zoom-max  INT     Max zoom level (default: 10)
    --color     HEX     Fill colour as RRGGBB hex (default: 005b8a  sea blue)
    --dry-run           Report missing tiles without creating files

Examples:
    # Create ocean placeholders for OSM tiles
    python create_placeholders.py ^
        --out-dir C:\\$imProjects\\MovingMapMFC\\x64\\Debug\\tiles\\osm

    # Create placeholders for sat tiles with a different colour
    python create_placeholders.py ^
        --out-dir C:\\$imProjects\\MovingMapMFC\\x64\\Debug\\tiles\\sat ^
        --color 1a3a5c

    # Just report what's missing without creating anything
    python create_placeholders.py ^
        --out-dir C:\\$imProjects\\MovingMapMFC\\x64\\Debug\\tiles\\osm ^
        --dry-run
"""

import os
import math
import struct
import zlib
import argparse


def lon_to_x(lon: float, z: int) -> int:
    return int((lon + 180.0) / 360.0 * (1 << z))


def lat_to_y(lat: float, z: int) -> int:
    lat_r = math.radians(lat)
    return int(
        (1.0 - math.log(math.tan(lat_r) + 1.0 / math.cos(lat_r)) / math.pi)
        / 2.0
        * (1 << z)
    )


def make_png(r: int, g: int, b: int, size: int = 256) -> bytes:
    """Create a minimal valid solid-colour PNG of given size."""

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', crc)

    sig  = b'\x89PNG\r\n\x1a\n'
    ihdr = chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 2, 0, 0, 0))

    # One scanline: filter byte 0x00 + RGB pixels
    scanline = b'\x00' + bytes([r, g, b]) * size
    raw      = scanline * size
    idat     = chunk(b'IDAT', zlib.compress(raw, 6))
    iend     = chunk(b'IEND', b'')

    return sig + ihdr + idat + iend


def parse_color(hex_str: str):
    """Parse RRGGBB hex string to (r, g, b) tuple."""
    h = hex_str.lstrip('#')
    if len(h) != 6:
        raise ValueError(f"Color must be 6-digit hex RRGGBB, got: {hex_str}")
    return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)


def main():
    parser = argparse.ArgumentParser(
        description="Create placeholder PNG tiles for missing ocean/empty tiles.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )

    parser.add_argument("--out-dir",  required=True,
                        help="Tile layer root directory (e.g. tiles\\osm)")
    parser.add_argument("--lat-min",  type=float, default=48.5,
                        help="South latitude bound   (default: 48.5)")
    parser.add_argument("--lat-max",  type=float, default=62.0,
                        help="North latitude bound   (default: 62.0)")
    parser.add_argument("--lon-min",  type=float, default=-11.0,
                        help="West longitude bound   (default: -11.0)")
    parser.add_argument("--lon-max",  type=float, default=3.0,
                        help="East longitude bound   (default: 3.0)")
    parser.add_argument("--zoom-min", type=int,   default=4,
                        help="Minimum zoom level     (default: 4)")
    parser.add_argument("--zoom-max", type=int,   default=10,
                        help="Maximum zoom level     (default: 10)")
    parser.add_argument("--color",    default="005b8a",
                        help="Fill colour RRGGBB hex (default: 005b8a sea blue)")
    parser.add_argument("--dry-run",  action="store_true",
                        help="Report missing tiles without creating files")

    args = parser.parse_args()

    try:
        fill_r, fill_g, fill_b = parse_color(args.color)
    except ValueError as e:
        print(f"ERROR: {e}")
        raise SystemExit(1)

    print(f"Directory  : {args.out_dir}")
    print(f"Bounds     : lat {args.lat_min}-{args.lat_max}  "
          f"lon {args.lon_min}-{args.lon_max}")
    print(f"Zoom       : {args.zoom_min}-{args.zoom_max}")
    print(f"Fill colour: #{args.color}  ({fill_r},{fill_g},{fill_b})")
    print(f"Dry run    : {args.dry_run}")
    print()

    # Generate PNG once -- same for all tiles
    png_data = make_png(fill_r, fill_g, fill_b)

    total_missing = 0
    total_created = 0

    for z in range(args.zoom_min, args.zoom_max + 1):
        x0 = lon_to_x(args.lon_min, z)
        x1 = lon_to_x(args.lon_max, z)
        y0 = lat_to_y(args.lat_max, z)
        y1 = lat_to_y(args.lat_min, z)

        max_tile = (1 << z) - 1
        x0 = max(0, x0); x1 = min(max_tile, x1)
        y0 = max(0, y0); y1 = min(max_tile, y1)

        z_missing = 0
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1):
                path = os.path.join(args.out_dir, str(z), str(x), str(y) + ".png")
                if not os.path.exists(path):
                    total_missing += 1
                    z_missing += 1
                    if args.dry_run:
                        print(f"  MISSING z={z} x={x} y={y}")
                    else:
                        os.makedirs(os.path.dirname(path), exist_ok=True)
                        with open(path, "wb") as f:
                            f.write(png_data)
                        total_created += 1

        if z_missing:
            action = "would create" if args.dry_run else "created"
            print(f"z={z:2d}  {action} {z_missing} placeholders")

    print()
    if args.dry_run:
        print(f"Dry run complete.  {total_missing} tiles missing.")
    else:
        print(f"Done.  Created {total_created} placeholder tiles.")


if __name__ == "__main__":
    main()
