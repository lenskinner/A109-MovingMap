#pragma once
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Airspace.h  --  GeoJSON airspace loader and data structures
//
// Source file: GeoJSON FeatureCollection from OpenAIP
//
// icaoClass:  1=A  2=B  3=C  4=D  5=E  6=F  7=G  8=unclassified/special
// type:       0=Other  1=Restricted  2=Danger  3=Prohibited
//             4=CTR    5=TMZ        6=RMZ      21=Glider  25=Wave
// ---------------------------------------------------------------------------

enum class AirspaceClass { A, B, C, D, E, F, G, Special };
enum class AirspaceType  { Other, Restricted, Danger, Prohibited, CTR, TMZ, RMZ, TMA, ATZ, MATZ, CTA, Glider, Wave };

struct AirspaceLimit
{
    int    value  = 0;
    int    unit   = 0;   // 1=ft  6=FL
    int    datum  = 0;   // 0=AGL  1=MSL  2=STD(FL)
};

struct Airspace
{
    std::wstring   name;
    AirspaceClass  cls   = AirspaceClass::Special;
    AirspaceType   type  = AirspaceType::Other;
    AirspaceLimit  upper, lower;
    std::vector<std::pair<double,double>> points;  // lon, lat pairs
};

class AirspaceDb
{
public:
    std::vector<Airspace> airspaces;

    // Load a single OpenAIP GeoJSON file. Silent on missing file.
    bool LoadGeoJSON(const std::wstring& path);

    // Load ALL .geojson files found in a directory (appends to airspaces).
    void LoadAllGeoJSON(const std::wstring& dir);
};
