#!/usr/bin/env python3
"""
NavParser.py  --  Converts the binary ARINC-style .nav database to
                  navaids.csv and airports.csv for MovingMapMFC.

Usage:
    python NavParser.py  <input.nav>  <output_dir>

Output files:
    navaids.csv   -- VOR, VORDME, NDB records
    airports.csv  -- Airport/aerodrome records
"""

import struct, re, csv, sys, os

SCALE = 4194304.0   # 2^22 -- lat/lon divisor

# Section boundaries (byte offsets in file)
VOR_START, VOR_END   = 141,     173852
NDB_START, NDB_END   = 173852,  2065932
APT_START, APT_END   = 2065932, 4216443

def extract_vors(data):
    records = []
    pat = re.compile(b'2[A-Z][A-Za-z0-9 ]{2,30}(?:VOR/DME|VOR DME|VOR)')
    for m in pat.finditer(data, VOR_START, VOR_END):
        p = m.start()
        if p < 30: continue
        try:
            freq_raw = struct.unpack('<H', data[p-25:p-23])[0]
            lat = struct.unpack('<i', data[p-20:p-16])[0] / SCALE
            lon = struct.unpack('<i', data[p-16:p-12])[0] / SCALE
        except:
            continue
        if not (-90 < lat < 90 and -180 < lon < 180 and abs(lat) > 1):
            continue

        raw_name = m.group()[1:].rstrip(b'\x00').decode('ascii', 'replace').strip()
        nav_type = 'VORDME' if ('VOR/DME' in raw_name or 'VOR DME' in raw_name) else 'VOR'
        name = (raw_name.replace(' VOR/DME','').replace(' VOR DME','')
                        .replace(' VOR','').strip())
        freq = freq_raw / 100.0

        # ident: 3 uppercase chars at name-27
        ident = ''
        for off in [-27, -28, -26]:
            ib = data[p+off:p+off+3]
            s = ''.join(chr(b) if 65 <= b <= 90 else '' for b in ib)
            if len(s) >= 2: ident = s; break

        records.append((nav_type, ident, name, f'{lat:.6f}', f'{lon:.6f}', f'{freq:.2f}'))
    return records

def extract_ndbs(data):
    records = []
    pat = re.compile(b'[A-Z][A-Za-z0-9 ]{2,28} NDB\x00')
    for m in pat.finditer(data, NDB_START, NDB_END):
        p = m.start()
        if p < 20: continue
        try:
            lat = struct.unpack('<i', data[p-16:p-12])[0] / SCALE
            lon = struct.unpack('<i', data[p-12:p-8])[0] / SCALE
            freq_raw = struct.unpack('<i', data[p-8:p-4])[0]
        except:
            continue
        if not (-90 < lat < 90 and -180 < lon < 180 and abs(lat) > 1):
            continue
        freq = freq_raw / 10.0
        if not (100 < freq < 2000):
            continue

        name = m.group()[:-1].decode('ascii', 'replace').replace(' NDB', '').strip()
        ident = ''
        for off in [-27, -28, -26]:
            ib = data[p+off:p+off+3]
            s = ''.join(chr(b) if 65 <= b <= 90 else '' for b in ib)
            if len(s) >= 2: ident = s; break

        records.append(('NDB', ident, name, f'{lat:.6f}', f'{lon:.6f}', f'{freq:.1f}'))
    return records

def extract_airports(data):
    records = []
    pat = re.compile(b'[A-Z][A-Z0-9]{3}\x00')
    for m in pat.finditer(data, APT_START, APT_END):
        p = m.start()
        if p + 70 > len(data): continue
        region = data[p:p+70]
        try:
            lat  = struct.unpack('<i', region[11:15])[0] / SCALE
            lon  = struct.unpack('<i', region[15:19])[0] / SCALE
            elev = struct.unpack('<H', region[19:21])[0]
        except:
            continue
        if not (-90 < lat < 90 and -180 < lon < 180 and abs(lat) > 1):
            continue

        icao = region[:4].decode('ascii', 'replace')
        name_bytes = bytearray()
        for i in range(30, 62):
            if region[i] == 0: break
            if 32 <= region[i] <= 126: name_bytes.append(region[i])
        name = name_bytes.decode('ascii', 'replace').strip()
        if len(name) < 2:
            continue

        records.append((icao, name, f'{lat:.6f}', f'{lon:.6f}', str(elev)))
    return records

def main():
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)

    nav_path = sys.argv[1]
    out_dir  = sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)

    print(f'Reading {nav_path} ...')
    with open(nav_path, 'rb') as f:
        data = f.read()
    print(f'  {len(data):,} bytes')

    print('Extracting VOR/DME ...')
    vors = extract_vors(data)
    print(f'  {len(vors)} records')

    print('Extracting NDB ...')
    ndbs = extract_ndbs(data)
    print(f'  {len(ndbs)} records')

    print('Extracting Airports ...')
    apts = extract_airports(data)
    print(f'  {len(apts)} records')

    nav_path_out = os.path.join(out_dir, 'navaids.csv')
    with open(nav_path_out, 'w', newline='', encoding='utf-8') as f:
        w = csv.writer(f)
        w.writerow(['type','ident','name','lat','lon','freq'])
        w.writerows(vors)
        w.writerows(ndbs)
    print(f'Written: {nav_path_out}')

    apt_path_out = os.path.join(out_dir, 'airports.csv')
    with open(apt_path_out, 'w', newline='', encoding='utf-8') as f:
        w = csv.writer(f)
        w.writerow(['icao','name','lat','lon','elev_ft'])
        w.writerows(apts)
    print(f'Written: {apt_path_out}')

    print('Done.')

if __name__ == '__main__':
    main()
