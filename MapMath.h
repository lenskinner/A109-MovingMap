#pragma once
#include <cmath>

// Web Mercator tile math
// All functions use standard slippy map convention:
//   tile origin top-left, y increases downward
//   zoom 0 = 1 tile covering whole world

namespace MapMath
{
    constexpr double PI = 3.14159265358979323846;
    constexpr int    TILE_PX  = 256;
    constexpr int    ZOOM_MIN = 4;
    constexpr int    ZOOM_MAX = 15;

    inline double DegToRad(double d) { return d * PI / 180.0; }
    inline double RadToDeg(double r) { return r * 180.0 / PI; }

    // Number of tiles along one axis at zoom z
    inline int NumTiles(int z) { return 1 << z; }
    inline int MaxTile(int z)  { return NumTiles(z) - 1; }

    // lat/lon -> fractional tile coordinates
    inline void LatLonToTileF(double lat, double lon, int z,
                               double& tx, double& ty)
    {
        double n = (double)NumTiles(z);
        tx = (lon + 180.0) / 360.0 * n;
        double latR = DegToRad(lat);
        ty = (1.0 - std::log(std::tan(latR) + 1.0 / std::cos(latR)) / PI) / 2.0 * n;
    }

    // fractional tile -> lat/lon
    inline void TileFToLatLon(double tx, double ty, int z,
                               double& lat, double& lon)
    {
        double n = (double)NumTiles(z);
        lon = tx / n * 360.0 - 180.0;
        double latR = std::atan(std::sinh(PI * (1.0 - 2.0 * ty / n)));
        lat = RadToDeg(latR);
    }

    // clamp lat/lon to valid range
    inline void Clamp(double& lat, double& lon)
    {
        if (lat >  85.0511) lat =  85.0511;
        if (lat < -85.0511) lat = -85.0511;
        if (lon >  180.0)   lon =  180.0;
        if (lon < -180.0)   lon = -180.0;
    }

    // metres per pixel at given lat/zoom
    inline double MetresPerPixel(double lat, int zoom)
    {
        return 156543.03392 * std::cos(DegToRad(lat)) / (double)(1 << zoom);
    }
}
