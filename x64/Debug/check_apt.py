path = r"C:\X-Plane 12\Global Scenery\Global Airports\Earth nav data\apt.dat"
found = 0
with open(path, 'r', encoding='utf-8', errors='replace') as f:
    airport = ''
    for line in f:
        if line.startswith('1 ') or line.startswith('16 ') or line.startswith('17 '):
            parts = line.split()
            if len(parts) >= 5:
                airport = parts[4]
        if airport == 'EGFF' and line.startswith('100 '):
            print(line.strip())
            found += 1
            if found > 3: break
