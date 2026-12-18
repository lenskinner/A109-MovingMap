#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <mutex>

// ---------------------------------------------------------------------------
// TerrainSampler -- loads elevation from pre-downloaded binary cache.
//
// Cache file downloaded by:  python download_terrain.py
// Default filename:  terrain.bin  alongside the exe.
//
// Binary format:
//   Header: magic(u32=0x54455252) version(u32=1) count(u32)
//   Records: lat(f64) lon(f64) elevM(f32)  -- 20 bytes each
//
// Grid resolution must match --grid used when downloading.
// ---------------------------------------------------------------------------

static const double GRID_DEG = 0.005;   // ~500m -- match WalesOxford_Terrain.bin --grid 0.005

struct ElevSample
{
    double  lat, lon;
    float   elevM = 0;
    bool    ready = false;
    bool    error = false;
};

class TerrainSampler
{
public:
    TerrainSampler() {}
    ~TerrainSampler() {}

    void SetNotifyWnd(HWND hwnd) { m_notifyWnd = hwnd; }  // kept for MapView compat

    // Load from binary cache file. Returns number of points loaded.
    int  LoadCache(const std::wstring& path);

    // Lookup elevation at nearest grid point. Returns nullptr if not in cache.
    const ElevSample* Request(double lat, double lon) const;

    void GetSamples(std::vector<ElevSample>& out) const;
    void Clear();
    int  CacheSize() const;

private:
    struct GridKey {
        int ilat, ilon;
        bool operator<(const GridKey& o) const {
            if (ilat != o.ilat) return ilat < o.ilat;
            return ilon < o.ilon;
        }
    };
    static GridKey MakeKey(double lat, double lon);

    std::map<GridKey, ElevSample> m_cache;
    mutable std::mutex            m_mutex;
    HWND                          m_notifyWnd = nullptr;
};