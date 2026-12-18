#!/usr/bin/env python3
"""
download_airways.py
-------------------
Downloads X-Plane earth_awy.dat (free, open data) and extracts
UK lower airways as airways.geojson.

Output: airways.geojson alongside this script (copy to x64\Debug\)

Usage:
    python download_airways.py

Requires: Python 3.6+, no extra packages.
"""

import urllib.request
import json
import os
import sys
from collections import defaultdict

# ---------------------------------------------------------------------------
# Source -- X-Plane nav data on GitHub (GPL, free to use)
AWY_URL = (
    "https://raw.githubusercontent.com/nicholasserra/"
    "x-plane-navdata/master/earth_awy.dat"
)

# Fallback mirror
AWY_URL_FALLBACK = (
    "https://raw.githubusercontent.com/mcantsin/"
    "x-plane-navdata/master/earth_awy.dat"
)

# ---------------------------------------------------------------------------
# UK bounding box (with margin)
LAT_MIN = 49.0
LAT_MAX = 61.5
LON_MIN = -11.0
LON_MAX =  3.5

# Only lower airways (type 1). type 2 = upper (ignored).
TYPE_LOW = 1

# ---------------------------------------------------------------------------

def download(url):
    print(f"Downloading: {url}")
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    with urllib.request.urlopen(req, timeout=60) as r:
        data = r.read().decode("utf-8", errors="replace")
    print(f"  {len(data):,} bytes received")
    return data


def in_uk(lat1, lon1, lat2, lon2):
    """True if either endpoint is within the UK bbox."""
    def inside(la, lo):
        return LAT_MIN <= la <= LAT_MAX and LON_MIN <= lo <= LON_MAX
    return inside(lat1, lon1) or inside(lat2, lon2)


def parse_awy(text):
    """
    Parse earth_awy.dat and return segments.

    Each line (after headers):
      fix1  lat1  lon1  fix2  lat2  lon2  type  lowerFL  upperFL  name  [extra]

    Returns list of dicts.
    """
    segments = []
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("I") or line.startswith("A"):
            continue
        if line == "99":
            break
        # Version header line (e.g. "1100 Version ...")
        if not line[0].isalpha() and not line[0].isdigit():
            continue
        parts = line.split()
        if len(parts) < 10:
            continue
        try:
            fix1  = parts[0]
            lat1  = float(parts[1])
            lon1  = float(parts[2])
            fix2  = parts[3]
            lat2  = float(parts[4])
            lon2  = float(parts[5])
            atype = int(parts[6])
            lofl  = int(parts[7])
            hifl  = int(parts[8])
            name  = parts[9]
        except (ValueError, IndexError):
            continue

        if atype != TYPE_LOW:
            continue
        if not in_uk(lat1, lon1, lat2, lon2):
            continue

        segments.append({
            "name":  name,
            "loFL":  lofl,
            "hiFL":  hifl,
            "fix1":  fix1,
            "lat1":  lat1,
            "lon1":  lon1,
            "fix2":  fix2,
            "lat2":  lat2,
            "lon2":  lon2,
        })

    return segments


def stitch_airways(segments):
    """
    Group segments by airway name, then stitch into ordered polylines.

    Returns dict: name -> {"loFL": int, "hiFL": int, "coords": [[lon,lat],...]}
    """
    by_name = defaultdict(list)
    for seg in segments:
        by_name[seg["name"]].append(seg)

    airways = {}
    for name, segs in by_name.items():
        loFL = min(s["loFL"] for s in segs)
        hiFL = max(s["hiFL"] for s in segs)

        # Build adjacency: fix -> list of (neighbour_fix, lat, lon)
        adj = defaultdict(list)
        for s in segs:
            adj[s["fix1"]].append((s["fix2"], s["lat2"], s["lon2"]))
            adj[s["fix2"]].append((s["fix1"], s["lat1"], s["lon1"]))

        # Find endpoints (degree 1 nodes) or just pick any start
        endpoints = [f for f, nbrs in adj.items() if len(nbrs) == 1]
        start_fix = endpoints[0] if endpoints else segs[0]["fix1"]

        # Find lat/lon for start
        start_lat, start_lon = None, None
        for s in segs:
            if s["fix1"] == start_fix:
                start_lat, start_lon = s["lat1"], s["lon1"]
                break
            if s["fix2"] == start_fix:
                start_lat, start_lon = s["lat2"], s["lon2"]
                break
        if start_lat is None:
            continue

        # Walk the chain
        coords = [[start_lon, start_lat]]
        visited = {start_fix}
        current = start_fix

        for _ in range(len(segs) + 1):
            moved = False
            for (nbr, nlat, nlon) in adj[current]:
                if nbr not in visited:
                    coords.append([nlon, nlat])
                    visited.add(nbr)
                    current = nbr
                    moved = True
                    break
            if not moved:
                break

        if len(coords) >= 2:
            airways[name] = {"loFL": loFL, "hiFL": hiFL, "coords": coords}

    return airways


def to_geojson(airways):
    features = []
    for name, data in sorted(airways.items()):
        feat = {
            "type": "Feature",
            "properties": {
                "name":    name,
                "lowerFL": data["loFL"],
                "upperFL": data["hiFL"],
            },
            "geometry": {
                "type": "LineString",
                "coordinates": data["coords"],
            }
        }
        features.append(feat)

    return {
        "type": "FeatureCollection",
        "features": features,
    }


def main():
    # Try primary URL, then fallback
    text = None
    for url in [AWY_URL, AWY_URL_FALLBACK]:
        try:
            text = download(url)
            break
        except Exception as e:
            print(f"  Failed ({e}), trying fallback...")

    if text is None:
        print("ERROR: Could not download earth_awy.dat")
        print("Manual option: download from")
        print("  https://github.com/nicholasserra/x-plane-navdata")
        print("and place earth_awy.dat alongside this script, then re-run.")
        # Try local file
        if os.path.exists("earth_awy.dat"):
            print("Found local earth_awy.dat, using that.")
            with open("earth_awy.dat", "r", encoding="utf-8", errors="replace") as f:
                text = f.read()
        else:
            sys.exit(1)

    print("Parsing segments...")
    segments = parse_awy(text)
    print(f"  {len(segments)} UK lower airway segments found")

    if not segments:
        print("ERROR: No segments found. Check bbox or file format.")
        sys.exit(1)

    print("Stitching airways...")
    airways = stitch_airways(segments)
    print(f"  {len(airways)} airways stitched")

    # Print summary
    for name, data in sorted(airways.items()):
        print(f"  {name:8s}  FL{data['loFL']:03d}-FL{data['hiFL']:03d}"
              f"  {len(data['coords'])} fixes")

    out_path = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "airways.geojson")
    gj = to_geojson(airways)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(gj, f, indent=2)

    print(f"\nWritten: {out_path}")
    print(f"  {len(airways)} airways, {len(segments)} total segments")
    print("\nCopy airways.geojson to your x64\\Debug\\ folder.")


if __name__ == "__main__":
    main()
