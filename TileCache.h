#pragma once
#include "pch.h"
#include "MapMath.h"
#include <gdiplus.h>
#include <string>
#include <unordered_map>
#include <vector>
#pragma comment(lib, "gdiplus.lib")
// ---------------------------------------------------------------------------
enum class MapLayer { Street = 0, Satellite = 1, Aero = 2, Aviation = 3, Topo = 4 };
inline void GetLayerZoomLimits(MapLayer layer, int& zMin, int& zMax)
{
    switch (layer) {
    case MapLayer::Satellite: zMin = 7; zMax = 11; break;
    case MapLayer::Aero:      zMin = 7; zMax = 10; break;
    case MapLayer::Aviation:  zMin = 7; zMax = 14; break;
    case MapLayer::Topo:      zMin = 7; zMax = 14; break;
    default:                  zMin = 7; zMax = 15; break;  // Street/OSM
    }
}
inline const wchar_t* LayerFolder(MapLayer layer)
{
    switch (layer) {
    case MapLayer::Satellite: return L"sat";
    case MapLayer::Aero:      return L"aero";
    case MapLayer::Aviation:  return L"aip";
    case MapLayer::Topo:      return L"topo";
    default:                  return L"osm";
    }
}
// ---------------------------------------------------------------------------
struct TileKey {
    MapLayer layer; int z, x, y;
    bool operator==(const TileKey& o) const
    {
        return layer == o.layer && z == o.z && x == o.x && y == o.y;
    }
};
struct TileKeyHash {
    size_t operator()(const TileKey& k) const {
        size_t h = (size_t)k.layer;
        h = h * 31 + (size_t)k.z; h = h * 31 + (size_t)k.x; h = h * 31 + (size_t)k.y;
        return h;
    }
};
// ---------------------------------------------------------------------------
enum class TileState { Pending, Ready, Missing, Error };
struct TileSlot {
    TileState        state = TileState::Pending;
    Gdiplus::Bitmap* bmp = nullptr;
};
// ---------------------------------------------------------------------------
class TileCache
{
public:
    explicit TileCache(std::wstring tileRootDir);
    ~TileCache();
    void SetNotifyWnd(HWND h) { m_notifyWnd = h; }
    struct TileResult { TileState state; Gdiplus::Bitmap* bmp; };
    TileResult Request(MapLayer layer, int z, int x, int y);
    void Preload(MapLayer layer, int zMin, int zMax,
        double latMin, double latMax, double lonMin, double lonMax);
    void WaitForDrain();
    int  Size()        const;
    int  ReadyCount()  const;
    int  TotalQueued() const { return m_totalQueued; }
    void Clear();
private:
    std::wstring TilePath(MapLayer layer, int z, int x, int y) const;
    void         Load(int slotIndex, TileKey key);
    void         LoadOnDemand(int slotIndex, TileKey key);

    std::wstring m_rootDir;
    HWND         m_notifyWnd = nullptr;

    CRITICAL_SECTION                            m_cs;
    std::vector<TileSlot>                       m_slots;
    std::unordered_map<TileKey, int, TileKeyHash> m_index;
    std::unordered_map<int, TileKey>             m_reverseIndex;
    std::vector<int>                            m_onDemandQueue;

    int  m_activeDl = 0;
    int  m_onDemandDl = 0;
    int  m_drainCursor = 0;
    int  m_readyCount = 0;
    int  m_totalQueued = 0;
    bool m_shutdown = false;

    static constexpr int MAX_CACHE = 500000;
    static constexpr int MAX_ACTIVE_DL = 8;
    static constexpr int MAX_ONDEMAND_DL = 16;
};