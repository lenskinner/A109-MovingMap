"""
download_tiles.py  --  Pre-download map tiles for MovingMapMFC
Skips tiles already on disk (valid PNG). Deletes and re-downloads bad/corrupt tiles.

Usage:
    python download_tiles.py --layer osm --zoom-min 4 --zoom-max 10
    python download_tiles.py --layer sat --zoom-min 5 --zoom-max 10
    python download_tiles.py --layer aero --zoom-min 7 --zoom-max 10
"""

import argparse, math, os, time, urllib.request, urllib.error

OPENAIP_API_KEY = "0da346f6ac6331b2163adff89d1ad787"
PNG_SIG = b'\x89PNG\r\n\x1a\n'

def is_valid_png(path):
    try:
        with open(path, 'rb') as f:
            return f.read(8) == PNG_SIG
    except Exception:
        return False

def tile_url(layer, z, x, y):
    if layer == "osm":
        return f"https://tile.openstreetmap.org/{z}/{x}/{y}.png"
    elif layer == "sat":
        return (f"https://server.arcgisonline.com/arcgis/rest/services/"
                f"World_Imagery/MapServer/tile/{z}/{y}/{x}")
    elif layer == "aero":
        return (f"https://a.api.tiles.openaip.net/api/data/openaip/"
                f"{z}/{x}/{y}.png?apiKey={OPENAIP_API_KEY}")
    raise ValueError(f"Unknown layer: {layer}")

def lat_lon_to_tile(lat, lon, z):
    n = 2 ** z
    x = int((lon + 180.0) / 360.0 * n)
    lat_r = math.radians(lat)
    y = int((1.0 - math.log(math.tan(lat_r) + 1.0/math.cos(lat_r)) / math.pi) / 2.0 * n)
    return max(0, min(x, n-1)), max(0, min(y, n-1))

def tile_range(lat_min, lat_max, lon_min, lon_max, z):
    x_min, y_min = lat_lon_to_tile(lat_max, lon_min, z)
    x_max, y_max = lat_lon_to_tile(lat_min, lon_max, z)
    return x_min, x_max, y_min, y_max

HEADERS = {"User-Agent": "MovingMapMFC/1.0 tile downloader (educational)"}

def download_tile(layer, z, x, y, out_dir, delay=0.15):
    path = os.path.join(out_dir, layer, str(z), str(x), str(y) + ".png")

    # Delete corrupt/bad existing file so we re-download it
    if os.path.exists(path):
        if os.path.getsize(path) == 0 or not is_valid_png(path):
            print(f"\n  Removing bad tile: z={z} x={x} y={y}", end="", flush=True)
            os.remove(path)
        else:
            return True  # valid, skip

    os.makedirs(os.path.dirname(path), exist_ok=True)
    url = tile_url(layer, z, x, y)

    for attempt in range(3):
        try:
            req = urllib.request.Request(url, headers=HEADERS)
            with urllib.request.urlopen(req, timeout=15) as resp:
                data = resp.read()
            if data[:8] != PNG_SIG:
                print(f"\n  Bad PNG response z={z} x={x} y={y}", flush=True)
                return False
            with open(path, "wb") as f:
                f.write(data)
            time.sleep(delay)
            return True
        except urllib.error.HTTPError as e:
            if e.code == 429:
                wait = 5 * (attempt + 1)
                print(f"\n  Rate limited, waiting {wait}s...", end="", flush=True)
                time.sleep(wait)
            else:
                print(f"\n  HTTP {e.code} z={z} x={x} y={y}", flush=True)
                return False
        except Exception as e:
            if attempt < 2:
                time.sleep(2)
            else:
                print(f"\n  Failed z={z} x={x} y={y}: {e}", flush=True)
                return False
    return False

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--layer",    default="osm",  choices=["osm","sat","aero"])
    parser.add_argument("--lat-min",  type=float, default=49.5)
    parser.add_argument("--lat-max",  type=float, default=61.0)
    parser.add_argument("--lon-min",  type=float, default=-8.5)
    parser.add_argument("--lon-max",  type=float, default=2.0)
    parser.add_argument("--zoom-min", type=int,   default=5)
    parser.add_argument("--zoom-max", type=int,   default=10)
    parser.add_argument("--out-dir",  default="tiles")
    parser.add_argument("--delay",    type=float, default=0.15)
    args = parser.parse_args()

    if args.layer == "aero" and args.zoom_min < 7:
        args.zoom_min = 7

    plan = []
    total = 0
    for z in range(args.zoom_min, args.zoom_max + 1):
        x_min, x_max, y_min, y_max = tile_range(
            args.lat_min, args.lat_max, args.lon_min, args.lon_max, z)
        count = (x_max - x_min + 1) * (y_max - y_min + 1)
        plan.append((z, x_min, x_max, y_min, y_max, count))
        total += count

    print(f"Layer:  {args.layer}")
    print(f"Bounds: lat {args.lat_min}..{args.lat_max}  lon {args.lon_min}..{args.lon_max}")
    print(f"Zoom:   {args.zoom_min}..{args.zoom_max}")
    print(f"Output: {os.path.abspath(args.out_dir)}")
    print(f"Tiles:  {total} total (skips valid existing, removes bad)")
    print()

    done = skipped = failed = 0

    for z, x_min, x_max, y_min, y_max, count in plan:
        print(f"Zoom {z:2d}: {count} tiles  ({x_min}..{x_max} x {y_min}..{y_max})")
        for x in range(x_min, x_max + 1):
            for y in range(y_min, y_max + 1):
                path = os.path.join(args.out_dir, args.layer, str(z), str(x), str(y)+".png")
                already = (os.path.exists(path) and
                           os.path.getsize(path) > 0 and
                           is_valid_png(path))
                if already:
                    skipped += 1
                else:
                    ok = download_tile(args.layer, z, x, y, args.out_dir, delay=args.delay)
                    if not ok:
                        failed += 1
                done += 1
                pct = done * 100 // total
                bar = "#" * (pct // 2) + "." * (50 - pct // 2)
                print(f"\r  [{bar}] {pct:3d}%  {done}/{total}  skip={skipped} fail={failed}",
                      end="", flush=True)
        print()

    print()
    print(f"Done. New: {done-skipped-failed}  Skipped: {skipped}  Failed: {failed}")
    print(f"Tiles saved to: {os.path.abspath(args.out_dir)}")

if __name__ == "__main__":
    main()
