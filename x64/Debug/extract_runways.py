#!/usr/bin/env python3
"""
extract_runways.py -- Extract UK runway data from X-Plane 12 apt.dat

Produces runways.csv alongside this script:
  icao,ident,hdg1,hdg2,lat1,lon1,lat2,lon2,len_ft,width_ft

X-Plane apt.dat record 100 format:
  100 width surface ... hdg1 lat1 lon1 ... hdg2 lat2 lon2 ...
  Fields (0-based after split):
    0:  100
    1:  width_m
    2:  surface
    3:  shoulder
    4:  smoothness
    5:  centre_lights
    6:  edge_lights
    7:  dist_remaining
    -- End 1 --
    8:  rwy_end_1_id      e.g. "09"
    9:  lat1
    10: lon1
    11: displaced_threshold_ft
    12: overrun_ft
    13: markings
    14: approach_lights
    15: touchdown_zone_lights
    16: REIL
    -- End 2 --
    17: rwy_end_2_id      e.g. "27"
    18: lat2
    19: lon2
    20: displaced_threshold_ft
    21: overrun_ft
    22: markings
    23: approach_lights
    24: touchdown_zone_lights
    25: REIL

Usage:
    python extract_runways.py [--apt PATH] [--out PATH] [--lat-min F] [--lat-max F] [--lon-min F] [--lon-max F]
"""

import os
import math
import argparse

APT_DAT = r"C:\X-Plane 12\Global Scenery\Global Airports\Earth nav data\apt.dat"

# ---------------------------------------------------------------------------
def bearing(lat1, lon1, lat2, lon2):
    """True bearing from point 1 to point 2 in degrees."""
    lat1, lon1, lat2, lon2 = map(math.radians, [lat1, lon1, lat2, lon2])
    dlon = lon2 - lon1
    x = math.sin(dlon) * math.cos(lat2)
    y = math.cos(lat1) * math.sin(lat2) - math.sin(lat1) * math.cos(lat2) * math.cos(dlon)
    b = math.degrees(math.atan2(x, y))
    return (b + 360) % 360

def distance_ft(lat1, lon1, lat2, lon2):
    """Approximate distance in feet between two lat/lon points."""
    R = 20925524.9  # Earth radius in feet
    lat1, lon1, lat2, lon2 = map(math.radians, [lat1, lon1, lat2, lon2])
    dlat = lat2 - lat1
    dlon = lon2 - lon1
    a = math.sin(dlat/2)**2 + math.cos(lat1)*math.cos(lat2)*math.sin(dlon/2)**2
    return 2 * R * math.asin(math.sqrt(a))

# ---------------------------------------------------------------------------
def main():
    parser = argparse.ArgumentParser(description="Extract UK runways from X-Plane apt.dat")
    parser.add_argument("--apt",     default=APT_DAT,   help="Path to apt.dat")
    parser.add_argument("--out",     default="runways.csv", help="Output CSV file")
    parser.add_argument("--lat-min", type=float, default=49.0,  help="South bound")
    parser.add_argument("--lat-max", type=float, default=61.0,  help="North bound")
    parser.add_argument("--lon-min", type=float, default=-9.0,  help="West bound")
    parser.add_argument("--lon-max", type=float, default=2.5,   help="East bound")
    args = parser.parse_args()

    print(f"Reading: {args.apt}")
    print(f"Bounds:  lat {args.lat_min}-{args.lat_max}  lon {args.lon_min}-{args.lon_max}")
    print(f"Output:  {args.out}")
    print()

    airports = {}   # icao -> (lat, lon, elev_ft)
    runways  = []   # list of row dicts

    current_icao = None
    current_lat  = 0.0
    current_lon  = 0.0
    in_bounds    = False

    with open(args.apt, 'r', encoding='utf-8', errors='replace') as f:
        for line in f:
            line = line.rstrip('\n')
            if not line:
                continue

            code = line.split()[0] if line.split() else ''

            # Airport header records
            if code in ('1', '16', '17'):
                parts = line.split()
                if len(parts) >= 5:
                    current_icao = parts[4]
                    try:
                        current_lat = float(parts[1]) if code == '1' else 0.0
                    except:
                        current_lat = 0.0
                    current_lon = 0.0
                    in_bounds = False  # reset until we see a runway to confirm

            # Land runway record
            elif code == '100' and current_icao:
                parts = line.split()
                if len(parts) < 26:
                    continue

                try:
                    width_m = float(parts[1])
                    end1_id = parts[8]
                    lat1    = float(parts[9])
                    lon1    = float(parts[10])
                    end2_id = parts[17]
                    lat2    = float(parts[18])
                    lon2    = float(parts[19])
                except (ValueError, IndexError):
                    continue

                # Check if airport is within bounds
                mid_lat = (lat1 + lat2) / 2
                mid_lon = (lon1 + lon2) / 2
                if not (args.lat_min <= mid_lat <= args.lat_max and
                        args.lon_min <= mid_lon <= args.lon_max):
                    continue

                in_bounds = True

                # Compute headings and length from threshold positions
                hdg1 = round(bearing(lat1, lon1, lat2, lon2), 1)
                hdg2 = round(bearing(lat2, lon2, lat1, lon1), 1)
                len_ft = int(distance_ft(lat1, lon1, lat2, lon2))
                wid_ft = int(width_m * 3.28084)

                ident = f"{end1_id}/{end2_id}"

                runways.append({
                    'icao':   current_icao,
                    'ident':  ident,
                    'hdg1':   hdg1,
                    'hdg2':   hdg2,
                    'lat1':   lat1,
                    'lon1':   lon1,
                    'lat2':   lat2,
                    'lon2':   lon2,
                    'len_ft': len_ft,
                    'wid_ft': wid_ft,
                })

                if current_icao not in airports:
                    airports[current_icao] = (mid_lat, mid_lon)

    print(f"Found {len(airports)} airports with {len(runways)} runways in bounds")

    # Write CSV
    with open(args.out, 'w', encoding='utf-8') as f:
        f.write("icao,ident,hdg1,hdg2,lat1,lon1,lat2,lon2,len_ft,width_ft\n")
        for r in runways:
            f.write(f"{r['icao']},{r['ident']},"
                    f"{r['hdg1']},{r['hdg2']},"
                    f"{r['lat1']:.6f},{r['lon1']:.6f},"
                    f"{r['lat2']:.6f},{r['lon2']:.6f},"
                    f"{r['len_ft']},{r['wid_ft']}\n")

    print(f"Written {args.out}")

if __name__ == "__main__":
    main()
