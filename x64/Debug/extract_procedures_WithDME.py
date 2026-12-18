#!/usr/bin/env python3
"""
extract_procedures.py
---------------------
Extracts UK (EG*) SIDs, STARs and Approaches from X-Plane 12 CIFP files.
Resolves fix coordinates from earth_fix.dat and earth_nav.dat.
Outputs procedures.json to the specified output directory.

Usage:
    python extract_procedures.py

Edit the paths below if your X-Plane is installed elsewhere.
"""

import os
import json
import glob

# ---------------------------------------------------------------------------
# Paths -- edit if needed
XPLANE_DIR   = r"C:\X-Plane 12\Resources\default data"
CIFP_DIR     = os.path.join(XPLANE_DIR, "CIFP")
FIX_DAT      = os.path.join(XPLANE_DIR, "earth_fix.dat")
NAV_DAT      = os.path.join(XPLANE_DIR, "earth_nav.dat")
OUTPUT_FILE  = r"C:\$imProjects\MovingMapMFC2\x64\Debug\procedures.json"
# ---------------------------------------------------------------------------


def load_fixes(fix_path, nav_path):
    """
    Build a dict: ident -> (lat, lon)
    Loads both earth_fix.dat (intersections) and earth_nav.dat (navaids).
    If multiple fixes share an ident, keeps the first one encountered.
    """
    fixes = {}

    # earth_fix.dat format:
    # lat lon ident region_code airport_icao
    # e.g: 50.036111 -1.936111 ABBOT EG EGHI
    print(f"Loading fixes from {fix_path}...")
    try:
        with open(fix_path, 'r', encoding='utf-8', errors='replace') as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith('I') or line.startswith('A') or line == '99':
                    continue
                parts = line.split()
                if len(parts) < 3:
                    continue
                try:
                    lat  = float(parts[0])
                    lon  = float(parts[1])
                    ident = parts[2].strip()
                    if ident and ident not in fixes:
                        fixes[ident] = (lat, lon)
                except (ValueError, IndexError):
                    continue
    except FileNotFoundError:
        print(f"  WARNING: {fix_path} not found")

    print(f"  {len(fixes):,} fixes loaded")

    # earth_nav.dat format (VOR/NDB/ILS etc):
    # type lat lon elev freq range bearing ident ...
    # e.g: 3 51.477500 -0.461389 80 11270 130 0.000 LON ...
    print(f"Loading navaids from {nav_path}...")
    nav_count = 0
    try:
        with open(nav_path, 'r', encoding='utf-8', errors='replace') as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith('I') or line.startswith('A') or line == '99':
                    continue
                parts = line.split()
                if len(parts) < 8:
                    continue
                try:
                    lat   = float(parts[1])
                    lon   = float(parts[2])
                    ident = parts[7].strip()
                    if ident and ident not in fixes:
                        fixes[ident] = (lat, lon)
                        nav_count += 1
                except (ValueError, IndexError):
                    continue
    except FileNotFoundError:
        print(f"  WARNING: {nav_path} not found")

    print(f"  {nav_count:,} navaids added")
    print(f"  Total fix database: {len(fixes):,} entries")
    return fixes


def parse_cifp_file(path, fixes):
    """
    Parse one CIFP file and return a dict:
    {
      'SID':   { 'proc_name': { 'RW09L': [(lat,lon,ident), ...], ... }, ... },
      'STAR':  { ... },
      'APPCH': { ... },
    }
    """
    result = {'SID': {}, 'STAR': {}, 'APPCH': {}}
    unresolved = set()

    try:
        with open(path, 'r', encoding='utf-8', errors='replace') as f:
            lines = f.readlines()
    except Exception as e:
        print(f"  ERROR reading {path}: {e}")
        return result

    for line in lines:
        line = line.strip().rstrip(';')
        if not line:
            continue

        # Split record type from data
        if ':' not in line:
            continue
        rec_type, rest = line.split(':', 1)
        rec_type = rec_type.strip()

        if rec_type not in ('SID', 'STAR', 'APPCH'):
            continue

        parts = [p.strip() for p in rest.split(',')]
        if len(parts) < 12:
            continue

        proc_name = parts[2]  # e.g. BPK5K
        runway    = parts[3]  # e.g. RW09L
        fix_ident = parts[4]  # e.g. BPK, BAPAG, or empty
        leg_type  = parts[11] # e.g. TF, CF, CA, CI, DF

        if not proc_name:
            continue

        # Only track-to-fix, direct-to-fix legs have a meaningful fix to draw
        # Skip CA (course to altitude), CI (course to intercept) - no fix endpoint
        if fix_ident and leg_type in ('TF', 'CF', 'DF', 'IF', 'RF'):
            coord = fixes.get(fix_ident)
            if coord:
                cat = result[rec_type]
                if proc_name not in cat:
                    cat[proc_name] = {}
                if runway not in cat[proc_name]:
                    cat[proc_name][runway] = []
                # Avoid duplicate consecutive fixes
                wpts = cat[proc_name][runway]
                if not wpts or wpts[-1][2] != fix_ident:
                    wpts.append((coord[0], coord[1], fix_ident))
            else:
                unresolved.add(fix_ident)

    return result, unresolved


def main():
    print("=" * 60)
    print("X-Plane CIFP UK Procedure Extractor")
    print("=" * 60)

    # Load fix database
    fixes = load_fixes(FIX_DAT, NAV_DAT)

    # Find all UK CIFP files
    pattern = os.path.join(CIFP_DIR, "EG*.dat")
    cifp_files = sorted(glob.glob(pattern))
    print(f"\nFound {len(cifp_files)} UK CIFP files")

    if not cifp_files:
        print(f"ERROR: No EG*.dat files found in {CIFP_DIR}")
        return

    # Parse each airport
    all_airports = {}
    total_unresolved = set()
    total_procs = 0

    for i, path in enumerate(cifp_files):
        icao = os.path.splitext(os.path.basename(path))[0]
        data, unresolved = parse_cifp_file(path, fixes)
        total_unresolved.update(unresolved)

        # Count procedures
        n_sid   = sum(len(v) for v in data['SID'].values())
        n_star  = sum(len(v) for v in data['STAR'].values())
        n_appch = sum(len(v) for v in data['APPCH'].values())
        n_total = n_sid + n_star + n_appch
        total_procs += n_total

        if n_total > 0:
            all_airports[icao] = data
            print(f"  {icao:6s}  SIDs:{n_sid:3d}  STARs:{n_star:3d}  Approaches:{n_appch:3d}")

    print(f"\nTotal airports with procedures: {len(all_airports)}")
    print(f"Total procedure/runway combinations: {total_procs}")
    print(f"Unresolved fix idents: {len(total_unresolved)}")
    if total_unresolved:
        sample = sorted(total_unresolved)[:10]
        print(f"  Sample unresolved: {sample}")

    # Build output structure
    output = {
        "source": "X-Plane 12 CIFP",
        "region": "UK (EG*)",
        "airports": all_airports
    }

    # Write JSON
    os.makedirs(os.path.dirname(OUTPUT_FILE), exist_ok=True)
    with open(OUTPUT_FILE, 'w', encoding='utf-8') as f:
        json.dump(output, f, indent=2)

    size_kb = os.path.getsize(OUTPUT_FILE) / 1024
    print(f"\nWritten: {OUTPUT_FILE}")
    print(f"Size:    {size_kb:.0f} KB")
    print("\nDone.")


if __name__ == '__main__':
    main()
