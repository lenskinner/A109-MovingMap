#!/usr/bin/env python3
"""
DownloadAirspace.py  --  Downloads airspace data from OpenAIP REST API
and saves as GeoJSON file compatible with MovingMapMFC.

Usage:
    python DownloadAirspace.py <country_code> <output_dir> [api_key]

Examples:
    python DownloadAirspace.py GB C:\$imProjects\MovingMapMFC\x64\Debug
    python DownloadAirspace.py IE C:\$imProjects\MovingMapMFC\x64\Debug
    python DownloadAirspace.py FR C:\$imProjects\MovingMapMFC\x64\Debug

Country codes: GB=UK, IE=Ireland, FR=France, DE=Germany, NL=Netherlands etc.

API key is read from OPENAIP_KEY environment variable, or passed as 3rd argument.
"""

import sys, os, json, urllib.request, urllib.error, time

API_KEY  = "0da346f6ac6331b2163adff89d1ad787"
BASE_URL = "https://api.core.openaip.net/api/airspaces"

def fetch_airspaces(country: str, api_key: str) -> list:
    """Fetch all airspace features for a country, handling pagination."""
    features = []
    page = 1
    limit = 100  # max per page

    while True:
        url = f"{BASE_URL}?country={country}&limit={limit}&page={page}"
        req = urllib.request.Request(url, headers={
            "x-openaip-api-key": api_key,
            "User-Agent": "MovingMapMFC/1.0"
        })

        try:
            with urllib.request.urlopen(req, timeout=30) as resp:
                data = json.loads(resp.read())
        except urllib.error.HTTPError as e:
            body = e.read().decode('utf-8', errors='replace')
            print(f"  HTTP {e.code}: {body[:200]}")
            break
        except Exception as e:
            print(f"  Error: {e}")
            break

        items = data.get("items", [])
        total = data.get("totalCount", 0)

        print(f"  Page {page}: got {len(items)} items (total={total})")

        for item in items:
            # Convert API item to GeoJSON Feature
            geom = item.get("geometry")
            if not geom:
                continue

            feat = {
                "type": "Feature",
                "id": item.get("_id", ""),
                "properties": {
                    "name":       item.get("name", ""),
                    "type":       item.get("type", 0),
                    "icaoClass":  item.get("icaoClass", 8),
                    "country":    item.get("country", country),
                    "upperLimit": item.get("upperLimit", {}),
                    "lowerLimit": item.get("lowerLimit", {}),
                },
                "geometry": geom
            }
            features.append(feat)

        # Check if we have all pages
        if len(features) >= total or len(items) == 0:
            break

        page += 1
        time.sleep(0.2)  # be polite to the API

    return features


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(1)

    country    = sys.argv[1].upper()
    output_dir = sys.argv[2]
    api_key    = sys.argv[3] if len(sys.argv) > 3 else os.environ.get("OPENAIP_KEY", API_KEY)

    print(f"Downloading airspace for country: {country}")
    print(f"API endpoint: {BASE_URL}")

    features = fetch_airspaces(country, api_key)

    if not features:
        print("No features returned. Check your API key and country code.")
        sys.exit(1)

    # Build GeoJSON FeatureCollection
    geojson = {
        "type": "FeatureCollection",
        "features": features
    }

    # Save
    os.makedirs(output_dir, exist_ok=True)
    out_path = os.path.join(output_dir, f"Airspace_{country}.geojson")
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(geojson, f)

    print(f"\nSaved {len(features)} airspace features to:")
    print(f"  {out_path}")
    print(f"\nDrop this file in your x64\\Debug\\ folder alongside the other data files.")
    print("The app loads all .geojson files in that folder automatically.")


if __name__ == "__main__":
    main()
