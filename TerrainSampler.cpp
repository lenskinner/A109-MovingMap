#include "pch.h"
#include "framework.h"
#include "TerrainSampler.h"
#include <fstream>
#include <cmath>

static const uint32_t TERRAIN_MAGIC   = 0x54455252;  // "TERR"
static const uint32_t TERRAIN_VERSION = 1;

TerrainSampler::GridKey TerrainSampler::MakeKey(double lat, double lon)
{
    double slat = std::floor(lat / GRID_DEG) * GRID_DEG;
    double slon = std::floor(lon / GRID_DEG) * GRID_DEG;
    // Use 1000 multiplier -- matches GRID_DEG=0.05 (stored as integer * 1000)
    //return { (int)std::round(slat * 1000), (int)std::round(slon * 1000) };
    // Use 10000 multiplier -- matches GRID_DEG=0.005 (stored as integer * 10000)
    return { (int)std::round(slat * 10000), (int)std::round(slon * 10000) };
}

int TerrainSampler::LoadCache(const std::wstring& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return 0;

    uint32_t magic = 0, version = 0, count = 0;
    f.read((char*)&magic,   4);
    f.read((char*)&version, 4);
    f.read((char*)&count,   4);
    if (magic != TERRAIN_MAGIC || version != TERRAIN_VERSION) return 0;

    std::lock_guard<std::mutex> lk(m_mutex);
    m_cache.clear();

    int loaded = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        double lat, lon; float elev;
        f.read((char*)&lat,  8);
        f.read((char*)&lon,  8);
        f.read((char*)&elev, 4);
        if (!f) break;

        GridKey key = MakeKey(lat, lon);
        ElevSample s;
        s.lat = lat; s.lon = lon; s.elevM = elev; s.ready = true;
        m_cache[key] = s;
        loaded++;
    }
    return loaded;
}

const ElevSample* TerrainSampler::Request(double lat, double lon) const
{
    GridKey key = MakeKey(lat, lon);
    std::lock_guard<std::mutex> lk(m_mutex);
    auto it = m_cache.find(key);
    return (it != m_cache.end()) ? &it->second : nullptr;
}

void TerrainSampler::GetSamples(std::vector<ElevSample>& out) const
{
    std::lock_guard<std::mutex> lk(m_mutex);
    out.clear();
    out.reserve(m_cache.size());
    for (const auto& kv : m_cache)
        if (kv.second.ready) out.push_back(kv.second);
}

void TerrainSampler::Clear()
{
    std::lock_guard<std::mutex> lk(m_mutex);
    m_cache.clear();
}

int TerrainSampler::CacheSize() const
{
    std::lock_guard<std::mutex> lk(m_mutex);
    return (int)m_cache.size();
}
