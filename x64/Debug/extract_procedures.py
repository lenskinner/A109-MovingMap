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
import re

# ---------------------------------------------------------------------------
# Paths -- edit if needed
XPLANE_DIR   = r"C:\X-Plane 12\Resources\default data"
CIFP_DIR     = os.path.join(XPLANE_DIR, "CIFP")
FIX_DAT      = os.path.join(XPLANE_DIR, "earth_fix.dat")
NAV_DAT      = os.path.join(XPLANE_DIR, "earth_nav.dat")
APT_DAT      = r"C:\X-Plane 12\Global Scenery\Global Airports\Earth nav data\apt.dat"
OUTPUT_FILE  = r"C:\$imProjects\MovingMapMFC2\x64\Debug\procedures.json"
# ---------------------------------------------------------------------------


def load_fixes(fix_path, nav_path):
    """Build global fix dict: ident -> (lat, lon)"""
    fixes = {}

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
                    lat   = float(parts[0])
                    lon   = float(parts[1])
                    ident = parts[2].strip()
                    if ident and ident not in fixes:
                        fixes[ident] = (lat, lon)
                except (ValueError, IndexError):
                    continue
    except FileNotFoundError:
        print(f"  WARNING: {fix_path} not found")

    print(f"  {len(fixes):,} fixes loaded")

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


def load_all_runway_thresholds(apt_path):
    """
    Parse apt.dat and build per-airport runway threshold dict.
    Returns: { 'EGFF': { 'RW30': (lat, lon), 'RW12': (lat, lon), ... }, ... }
    Only for UK (EG*) airports.
    """
    print(f"Loading runway thresholds from {apt_path}...")
    airport_rwys = {}
    current_icao = ''
    is_uk = False
    count = 0

    try:
        with open(apt_path, 'r', encoding='utf-8', errors='replace') as f:
            for line in f:
                line = line.strip()
                if line.startswith(('1 ', '16 ', '17 ')):
                    parts = line.split()
                    if len(parts) >= 5:
                        current_icao = parts[4]
                        is_uk = current_icao.startswith('EG')
                    continue

                if not is_uk:
                    continue

                if line.startswith('100 '):
                    parts = line.split()
                    if len(parts) < 20:
                        continue
                    try:
                        rwy1 = 'RW' + parts[8]
                        lat1 = float(parts[9])
                        lon1 = float(parts[10])
                        rwy2 = 'RW' + parts[17]
                        lat2 = float(parts[18])
                        lon2 = float(parts[19])
                        if current_icao not in airport_rwys:
                            airport_rwys[current_icao] = {}
                        airport_rwys[current_icao][rwy1] = (lat1, lon1)
                        airport_rwys[current_icao][rwy2] = (lat2, lon2)
                        count += 2
                    except (ValueError, IndexError):
                        continue
    except FileNotFoundError:
        print(f"  WARNING: {apt_path} not found")

    print(f"  {count} runway thresholds loaded for {len(airport_rwys)} UK airports")
    return airport_rwys


def parse_cifp_file(path, fixes, rwy_thresholds):
    """
    Parse one CIFP file.
    rwy_thresholds: per-airport runway dict e.g. {'RW30': (lat,lon), ...}
    """
    result = {'SID': {}, 'STAR': {}, 'APPCH': {}}
    unresolved = set()

    # Merge airport-specific runway thresholds into a local fix lookup
    local_fixes = dict(fixes)
    if rwy_thresholds:
        local_fixes.update(rwy_thresholds)

    try:
        with open(path, 'r', encoding='utf-8', errors='replace') as f:
            lines = f.readlines()
    except Exception as e:
        print(f"  ERROR reading {path}: {e}")
        return result, unresolved

    for line in lines:
        line = line.strip().rstrip(';')
        if not line:
            continue

        if ':' not in line:
            continue
        rec_type, rest = line.split(':', 1)
        rec_type = rec_type.strip()

        if rec_type not in ('SID', 'STAR', 'APPCH'):
            continue

        parts = [p.strip() for p in rest.split(',')]
        if len(parts) < 12:
            continue

        proc_name = parts[2]
        runway    = parts[3]

        if rec_type == 'APPCH':
            m = re.search(r'([0-9]{2}[LRC]?)', proc_name)
            runway = ('RW' + m.group(1)) if m else ''

        fix_ident = parts[4]
        leg_type  = parts[11]

        if not proc_name:
            continue

        if fix_ident and not fix_ident.startswith('D') and leg_type in ('TF', 'CF', 'DF', 'IF', 'RF'):
            coord = local_fixes.get(fix_ident)
            if coord:
                cat = result[rec_type]
                if proc_name not in cat:
                    cat[proc_name] = {}

                if rec_type == 'APPCH':
                    # Collect transitions -- each IF starts a new one
                    key = proc_name + '_transitions'
                    if key not in cat:
                        cat[key] = [[]]
                    transitions = cat[key]
                    if leg_type == 'IF' and transitions[-1]:
                        transitions.append([])
                    last = transitions[-1]
                    if not last or last[-1][2] != fix_ident:
                        last.append((coord[0], coord[1], fix_ident))
                else:
                    if runway not in cat[proc_name]:
                        cat[proc_name][runway] = []
                    wpts = cat[proc_name][runway]
                    if not wpts or wpts[-1][2] != fix_ident:
                        wpts.append((coord[0], coord[1], fix_ident))
            else:
                unresolved.add(fix_ident)

    # Post-process approaches: merge last two transitions
    # Transition structure: [...IAFs...] [IF->FAF->RW] [missed approach]
    # We want: last_IAF -> IF -> FAF -> RW (skip missed approach)
    for proc_name in list(result['APPCH'].keys()):
        key = proc_name + '_transitions'
        if key in result['APPCH']:
            transitions = result['APPCH'].pop(key)
            m = re.search(r'([0-9]{2}[LRC]?)', proc_name)
            rwy = ('RW' + m.group(1)) if m else ''

            if proc_name not in result['APPCH']:
                result['APPCH'][proc_name] = {}

            # Find the transition that ends at the runway threshold
            final = []
            for t in transitions:
                # Check if this transition contains the runway fix
                idents = [w[2] for w in t]
                if rwy in idents:
                    # Keep from beginning of this transition to runway
                    idx = idents.index(rwy)
                    final = t[:idx+1]
                    break

            # If no transition ends at runway, use last transition
            if not final and transitions:
                final = transitions[-1]

            if final:
                result['APPCH'][proc_name][rwy] = final

    return result, unresolved


def main():
    print("=" * 60)
    print("X-Plane CIFP UK Procedure Extractor")
    print("=" * 60)

    fixes = load_fixes(FIX_DAT, NAV_DAT)
    all_rwy_thresholds = load_all_runway_thresholds(APT_DAT)

    pattern = os.path.join(CIFP_DIR, "EG*.dat")
    cifp_files = sorted(glob.glob(pattern))
    print(f"\nFound {len(cifp_files)} UK CIFP files")

    if not cifp_files:
        print(f"ERROR: No EG*.dat files found in {CIFP_DIR}")
        return

    all_airports = {}
    total_unresolved = set()
    total_procs = 0

    for path in cifp_files:
        icao = os.path.splitext(os.path.basename(path))[0]
        rwy_thresholds = all_rwy_thresholds.get(icao, {})
        data, unresolved = parse_cifp_file(path, fixes, rwy_thresholds)
        total_unresolved.update(unresolved)

        n_sid   = sum(len(v) for v in data['SID'].values())
        n_star  = sum(len(v) for v in data['STAR'].values())
        n_appch = sum(len(v) for v in data['APPCH'].values())
        n_total = n_sid + n_star + n_appch
        total_procs += n_total

        # Add runway thresholds
        if rwy_thresholds:
            data['RUNWAYS'] = {rwy: list(coords) for rwy, coords in rwy_thresholds.items()}

        if n_total > 0 or rwy_thresholds:
            all_airports[icao] = data
            print(f"  {icao:6s}  SIDs:{n_sid:3d}  STARs:{n_star:3d}  Approaches:{n_appch:3d}")

    print(f"\nTotal airports with procedures: {len(all_airports)}")
    print(f"Total procedure/runway combinations: {total_procs}")
    print(f"Unresolved fix idents: {len(total_unresolved)}")
    if total_unresolved:
        sample = sorted(total_unresolved)[:10]
        print(f"  Sample unresolved: {sample}")

    output = {
        "source": "X-Plane 12 CIFP",
        "region": "UK (EG*)",
        "airports": all_airports
    }

    os.makedirs(os.path.dirname(OUTPUT_FILE), exist_ok=True)
    with open(OUTPUT_FILE, 'w', encoding='utf-8') as f:
        json.dump(output, f, indent=2)

    size_kb = os.path.getsize(OUTPUT_FILE) / 1024
    print(f"\nWritten: {OUTPUT_FILE}")
    print(f"Size:    {size_kb:.0f} KB")
    print("\nDone.")


if __name__ == '__main__':
    main()
