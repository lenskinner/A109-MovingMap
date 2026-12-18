#include "pch.h"
#include "TileCache.h"
#include <thread>
#include <cmath>

struct CsLock {
    CRITICAL_SECTION& cs;
    CsLock(CRITICAL_SECTION& c) : cs(c) { EnterCriticalSection(&cs); }
    ~CsLock() { LeaveCriticalSection(&cs); }
};

TileCache::TileCache(std::wstring tileRootDir)
    : m_rootDir(std::move(tileRootDir))
{ InitializeCriticalSection(&m_cs); }

TileCache::~TileCache()
{
    EnterCriticalSection(&m_cs);
    m_shutdown = true;
    LeaveCriticalSection(&m_cs);

    for (int i = 0; i < 200; i++)
    {
        EnterCriticalSection(&m_cs);
        int active = m_activeDl + m_onDemandDl;
        LeaveCriticalSection(&m_cs);
        if (active == 0) break;
        Sleep(20);
    }

    Clear();
    DeleteCriticalSection(&m_cs);
}

std::wstring TileCache::TilePath(MapLayer layer, int z, int x, int y) const
{
    wchar_t buf[512];
    swprintf_s(buf, L"%s\\%s\\%d\\%d\\%d.png",
        m_rootDir.c_str(), LayerFolder(layer), z, x, y);
    return buf;
}

int TileCache::Size() const
{
    EnterCriticalSection(const_cast<CRITICAL_SECTION*>(&m_cs));
    int n = (int)m_slots.size();
    LeaveCriticalSection(const_cast<CRITICAL_SECTION*>(&m_cs));
    return n;
}

int TileCache::ReadyCount() const
{
    EnterCriticalSection(const_cast<CRITICAL_SECTION*>(&m_cs));
    int n = m_readyCount;
    LeaveCriticalSection(const_cast<CRITICAL_SECTION*>(&m_cs));
    return n;
}

void TileCache::Clear()
{
    CsLock lk(m_cs);
    for (auto& s : m_slots) delete s.bmp;
    m_slots.clear();
    m_index.clear();
    m_reverseIndex.clear();
    m_onDemandQueue.clear();
    m_readyCount  = 0;
    m_totalQueued = 0;
}

// ---------------------------------------------------------------------------
// WaitForDrain -- blocks the calling thread until all drain threads finish.
// Call after all Preload() calls, before showing the window.
// ---------------------------------------------------------------------------
void TileCache::WaitForDrain()
{
    for (;;)
    {
        EnterCriticalSection(&m_cs);
        int active = m_activeDl;
        LeaveCriticalSection(&m_cs);
        if (active == 0) break;
        Sleep(50);
    }
}

// ---------------------------------------------------------------------------
TileCache::TileResult TileCache::Request(MapLayer layer, int z, int x, int y)
{
    TileKey key{ layer, z, x, y };
    CsLock lk(m_cs);

    auto it = m_index.find(key);
    if (it != m_index.end())
        return { m_slots[it->second].state, m_slots[it->second].bmp };

    if ((int)m_slots.size() >= MAX_CACHE)
        return { TileState::Missing, nullptr };

    int idx = (int)m_slots.size();
    m_slots.push_back(TileSlot{});
    m_index[key] = idx;
    m_reverseIndex[idx] = key;

    if (m_onDemandDl < MAX_ONDEMAND_DL)
    {
        m_onDemandDl++;
        int i = idx;
        TileKey k = key;
        LeaveCriticalSection(&m_cs);
        std::thread([this, i, k]() { LoadOnDemand(i, k); }).detach();
        EnterCriticalSection(&m_cs);
    }
    else
    {
        m_onDemandQueue.push_back(idx);
    }

    return { TileState::Pending, nullptr };
}

// ---------------------------------------------------------------------------
void TileCache::Preload(MapLayer layer, int zMin, int zMax,
                        double latMin, double latMax, double lonMin, double lonMax)
{
    std::vector<TileKey> keys;
    for (int z = zMin; z <= zMax; z++)
    {
        double txMin, tyMin, txMax, tyMax;
        MapMath::LatLonToTileF(latMax, lonMin, z, txMin, tyMin);
        MapMath::LatLonToTileF(latMin, lonMax, z, txMax, tyMax);
        int x0 = (int)floor(txMin), x1 = (int)floor(txMax);
        int y0 = (int)floor(tyMin), y1 = (int)floor(tyMax);
        int maxT = MapMath::MaxTile(z);
        if (x0 < 0) x0 = 0; if (x1 > maxT) x1 = maxT;
        if (y0 < 0) y0 = 0; if (y1 > maxT) y1 = maxT;
        for (int x = x0; x <= x1; x++)
            for (int y = y0; y <= y1; y++)
                keys.push_back(TileKey{ layer, z, x, y });
    }

    std::vector<int>     newIndices;
    std::vector<TileKey> newKeys;
    {
        CsLock lk(m_cs);
        m_slots.reserve(m_slots.size() + keys.size());
        m_index.reserve(m_index.size() + keys.size());
        m_reverseIndex.reserve(m_reverseIndex.size() + keys.size());
        for (auto& k : keys)
        {
            if (m_index.find(k) != m_index.end()) continue;
            int idx = (int)m_slots.size();
            m_slots.push_back(TileSlot{});
            m_index[k] = idx;
            m_reverseIndex[idx] = k;
            newIndices.push_back(idx);
            newKeys.push_back(k);
        }
        m_totalQueued += (int)newIndices.size();
    }

    {
        CsLock lk(m_cs);
        for (int ki = 0; ki < (int)newIndices.size(); ki++)
        {
            if (m_activeDl >= MAX_ACTIVE_DL) break;
            int idx = newIndices[ki];
            if (m_slots[idx].state == TileState::Pending)
            {
                m_activeDl++;
                TileKey k = newKeys[ki];
                LeaveCriticalSection(&m_cs);
                std::thread([this, idx, k]() { Load(idx, k); }).detach();
                EnterCriticalSection(&m_cs);
            }
        }
    }
}

// ---------------------------------------------------------------------------
void TileCache::LoadOnDemand(int slotIndex, TileKey key)
{
    {
        CsLock lk(m_cs);
        if (m_shutdown) { m_onDemandDl--; return; }
    }

    std::wstring path = TilePath(key.layer, key.z, key.x, key.y);
    bool exists = (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES);

    Gdiplus::Bitmap* bmp = nullptr;
    bool success = false;
    if (exists)
    {
        bmp = Gdiplus::Bitmap::FromFile(path.c_str());
        if (bmp && bmp->GetLastStatus() == Gdiplus::Ok && bmp->GetWidth() > 0)
            success = true;
        else { delete bmp; bmp = nullptr; }
    }

    HWND notifyWnd = nullptr;
    {
        CsLock lk(m_cs);
        m_onDemandDl--;

        if (slotIndex < (int)m_slots.size())
        {
            if (success) { m_slots[slotIndex].bmp = bmp; m_slots[slotIndex].state = TileState::Ready; }
            else         { m_slots[slotIndex].state = exists ? TileState::Error : TileState::Missing; }
            m_readyCount++;
        }
        else delete bmp;

        // Pick next from dedicated on-demand queue
        while (!m_onDemandQueue.empty() && !m_shutdown)
        {
            int i = m_onDemandQueue.back();
            m_onDemandQueue.pop_back();
            if (i >= (int)m_slots.size() || m_slots[i].state != TileState::Pending)
                continue;
            auto rit = m_reverseIndex.find(i);
            if (rit == m_reverseIndex.end()) continue;
            TileKey next = rit->second;
            m_onDemandDl++;
            LeaveCriticalSection(&m_cs);
            std::thread([this, i, next]() { LoadOnDemand(i, next); }).detach();
            EnterCriticalSection(&m_cs);
            break;
        }

        notifyWnd = m_notifyWnd;
    }

    if (notifyWnd) ::PostMessage(notifyWnd, WM_USER + 1, 0, 0);
}

// ---------------------------------------------------------------------------
void TileCache::Load(int slotIndex, TileKey key)
{
    {
        CsLock lk(m_cs);
        if (m_shutdown) { m_activeDl--; return; }
    }

    std::wstring path = TilePath(key.layer, key.z, key.x, key.y);
    bool exists = (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES);

    Gdiplus::Bitmap* bmp = nullptr;
    bool success = false;
    if (exists)
    {
        bmp = Gdiplus::Bitmap::FromFile(path.c_str());
        if (bmp && bmp->GetLastStatus() == Gdiplus::Ok && bmp->GetWidth() > 0)
            success = true;
        else { delete bmp; bmp = nullptr; }
    }

    HWND notifyWnd = nullptr;
    {
        CsLock lk(m_cs);
        m_activeDl--;

        if (slotIndex < (int)m_slots.size())
        {
            if (m_slots[slotIndex].state == TileState::Pending)
            {
                if (success) { m_slots[slotIndex].bmp = bmp; m_slots[slotIndex].state = TileState::Ready; }
                else         { m_slots[slotIndex].state = exists ? TileState::Error : TileState::Missing; }
                m_readyCount++;
            }
            else delete bmp;
        }
        else delete bmp;

        notifyWnd = m_notifyWnd;

        // Drain next pending slot
        if (!m_shutdown)
        {
            int n = (int)m_slots.size();
            for (int attempt = 0; attempt < n && m_activeDl < MAX_ACTIVE_DL; attempt++)
            {
                m_drainCursor = (m_drainCursor + 1) % n;
                int i = m_drainCursor;
                if (m_slots[i].state != TileState::Pending) continue;
                auto rit = m_reverseIndex.find(i);
                if (rit == m_reverseIndex.end()) continue;
                TileKey next = rit->second;
                m_activeDl++;
                LeaveCriticalSection(&m_cs);
                std::thread([this, i, next]() { Load(i, next); }).detach();
                EnterCriticalSection(&m_cs);
                break;
            }
        }
    }

    if (notifyWnd) ::PostMessage(notifyWnd, WM_USER + 1, 0, 0);
}
