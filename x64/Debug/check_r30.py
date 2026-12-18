import json
with open('procedures.json', 'r') as f:
    d = json.load(f)
ap = d['airports']['EGFF']['APPCH']
print("R30 runways:", list(ap.get('R30', {}).keys()))
for rwy, wpts in ap.get('R30', {}).items():
    print(f"  {rwy}:")
    for w in wpts:
        print(f"    {w}")
