#!/usr/bin/env python3
"""
download_terrain.py -- Download SRTM90m elevation data and save as binary cache.

Usage:
    python download_terrain.py [options]

Options:
    --lat-min   Southern boundary (default: 51.3)
    --lat-max   Northern boundary (default: 53.5)
    --lon-min   Western boundary  (default: -5.4)
    --lon-max   Eastern boundary  (default: -2.8)
    --grid      Grid spacing in degrees (default: 0.01 = ~1km)
    --output    Output file (default: Wales_Terrain.bin)
    --dataset   OpenTopoData dataset (default: srtm90m)

Examples:
    # Wales at 1km
    python download_terrain.py

    # Snowdon area at 100m
    python download_terrain.py --lat-min 53.04 --lat-max 53.10 --lon-min -4.10 --lon-max -3.95 --grid 0.001 --output Snowdon_Terrain.bin

    # UK at 1km
    python download_terrain.py --lat-min 49.5 --lat-max 61.0 --lon-min -8.0 --lon-max 2.0 --output UK_Terrain.bin
"""

import struct, time, math, argparse, sys
import urllib.request, urllib.error, json

MAGIC   = 0x54455252   # 'TERR'
VERSION = 1
BATCH   = 100          # OpenTopoData max locations per request
RATE_S  = 1.1          # seconds between requests (free tier: 1 req/sec)
MAX_RETRY = 3

def build_points(lat_min, lat_max, lon_min, lon_max, grid):
    pts = []
    lat = lat_min
    while lat <= lat_max + 1e-9:
        lon = lon_min
        while lon <= lon_max + 1e-9:
            pts.append((round(lat, 6), round(lon, 6)))
            lon = round(lon + grid, 6)
        lat = round(lat + grid, 6)
    return pts

def fetch_batch(pts, dataset):
    locations = '|'.join(f'{lat},{lon}' for lat, lon in pts)
    url = f'https://api.opentopodata.org/v1/{dataset}?locations={locations}'
    for attempt in range(MAX_RETRY):
        try:
            req = urllib.request.Request(url, headers={'User-Agent': 'MovingMapMFC/1.0'})
            with urllib.request.urlopen(req, timeout=30) as r:
                data = json.loads(r.read())
            if data.get('status') == 'OK':
                return [r['elevation'] or 0.0 for r in data['results']]
            else:
                print(f'  API error: {data.get("error", "unknown")}', flush=True)
        except urllib.error.HTTPError as e:
            if e.code == 429:
                print(f'  Rate limited, waiting 5s...', flush=True)
                time.sleep(5)
            else:
                print(f'  HTTP {e.code}, retry {attempt+1}', flush=True)
                time.sleep(2)
        except Exception as e:
            print(f'  Error: {e}, retry {attempt+1}', flush=True)
            time.sleep(2)
    return [0.0] * len(pts)   # return zeros on persistent failure

def save_bin(path, results):
    """
    Binary format:
      Header: magic(u32) version(u32) count(u32)
      Records: lat(f64) lon(f64) elevM(f32)  -- 20 bytes each
    """
    count = len(results)
    with open(path, 'wb') as f:
        f.write(struct.pack('<III', MAGIC, VERSION, count))
        for lat, lon, elev in results:
            f.write(struct.pack('<ddf', lat, lon, elev))
    size_kb = (12 + count * 20) / 1024
    print(f'\nSaved {count} points to {path} ({size_kb:.1f} KB)', flush=True)

def main():
    p = argparse.ArgumentParser(description='Download terrain elevation cache')
    p.add_argument('--lat-min',  type=float, default=51.3)
    p.add_argument('--lat-max',  type=float, default=53.5)
    p.add_argument('--lon-min',  type=float, default=-5.4)
    p.add_argument('--lon-max',  type=float, default=-2.8)
    p.add_argument('--grid',     type=float, default=0.01)
    p.add_argument('--output',   type=str,   default='Wales_Terrain.bin')
    p.add_argument('--dataset',  type=str,   default='srtm90m')
    args = p.parse_args()

    pts = build_points(args.lat_min, args.lat_max, args.lon_min, args.lon_max, args.grid)
    total = len(pts)
    batches = math.ceil(total / BATCH)
    eta_s = batches * RATE_S
    eta_m = eta_s / 60

    print(f'Area:    {args.lat_min:.4f}N to {args.lat_max:.4f}N, {args.lon_min:.4f}E to {args.lon_max:.4f}E')
    print(f'Grid:    {args.grid}° (~{args.grid * 111:.0f}m)')
    print(f'Points:  {total:,}')
    print(f'Batches: {batches} x {BATCH} pts')
    print(f'ETA:     ~{eta_m:.1f} min ({eta_s:.0f}s)')
    print(f'Dataset: {args.dataset}')
    print(f'Output:  {args.output}')
    print()

    results = []
    t0 = time.time()
    for i in range(0, total, BATCH):
        batch = pts[i:i+BATCH]
        elevs = fetch_batch(batch, args.dataset)
        for (lat, lon), elev in zip(batch, elevs):
            results.append((lat, lon, float(elev)))
        done = min(i + BATCH, total)
        pct  = done * 100 // total
        elapsed = time.time() - t0
        rem = elapsed / done * (total - done) if done > 0 else 0
        bar = '█' * (pct // 5) + '░' * (20 - pct // 5)
        print(f'\r  [{bar}] {pct:3d}%  {done:,}/{total:,}  ETA {rem:.0f}s    ', end='', flush=True)
        if i + BATCH < total:
            time.sleep(RATE_S)

    print()
    save_bin(args.output, results)
    print('Done.')

if __name__ == '__main__':
    main()
