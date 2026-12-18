#!/usr/bin/env python3
"""
check_procedures.py
-------------------
Debug script to inspect procedure structure for a given airport.
Run from x64\Debug\ folder alongside procedures.json
"""

import json

# Change this to check a different airport
ICAO = "EGBJ"

with open("procedures.json", "r") as f:
    data = json.load(f)

airports = data["airports"]

if ICAO not in airports:
    print(f"{ICAO} not found in procedures.json")
else:
    ap = airports[ICAO]

    print(f"=== {ICAO} ===")
    print(f"SIDs:  {list(ap['SID'].keys())}")
    print(f"STARs: {list(ap['STAR'].keys())}")
    print(f"APPCH: {list(ap['APPCH'].keys())}")
    print()

    print("--- Approach details (name -> runways/transitions) ---")
    for name, rwydict in ap["APPCH"].items():
        print(f"  {name}: {list(rwydict.keys())}")

    print()
    print("--- STAR details ---")
    for name, rwydict in ap["STAR"].items():
        print(f"  {name}: {list(rwydict.keys())}")
