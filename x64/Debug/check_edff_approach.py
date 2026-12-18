import os
CIFP_DIR = r"C:\X-Plane 12\Resources\default data\CIFP"
path = os.path.join(CIFP_DIR, "EGFF.dat")
with open(path, 'r') as f:
    for line in f:
        if line.startswith('APPCH'):
            parts = line.strip().rstrip(';').split(',')
            if len(parts) >= 12:
                proc = parts[2]
                fix  = parts[4]
                leg  = parts[11]
                print(f"{proc:8s}  fix={fix:8s}  leg={leg}")
