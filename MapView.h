#pragma once
#include "pch.h"
#include "TileCache.h"
#include "MapMath.h"
#include "AviationData.h"
#include "Airspace.h"
#include "Airways.h"
#include "TerrainSampler.h"
#include "FlightPlan.h"
#include <gdiplus.h>

#define WM_MAPVIEW_READY (WM_USER+20)

class MapView : public CWnd
{
    DECLARE_DYNAMIC(MapView)
public:
    MapView();
    ~MapView();

    BOOL Create(CWnd* pParent, const CRect& rect);

    void SetCentre(double lat, double lon);
    void GetCentre(double& lat, double& lon) const;
    void SetZoom(int z);
    int  GetZoom() const { return m_zoom; }

    void     SetLayer(MapLayer layer);
    MapLayer GetLayer() const { return m_layer; }

    void SetAviationDb(AviationDb* db)        { m_avDb = db;            Invalidate(FALSE); }
    void SetAirspaceDb(AirspaceDb* db)        { m_airspaceDb = db;      Invalidate(FALSE); }
    void SetAirwayDb(AirwayDb* db)            { m_airwayDb = db;        Invalidate(FALSE); }
    void SetTerrainSampler(TerrainSampler* ts){ m_terrainSampler = ts;  Invalidate(FALSE); }
    void SetFlightPlan(const FlightPlan* fp)  { m_flightPlan = fp;      Invalidate(FALSE); }

    void SetAircraftAlt(int altFt) { m_aircraftAltFt = altFt; Invalidate(FALSE); }
    int  GetAircraftAlt() const    { return m_aircraftAltFt; }

    void SetLoadProgress(int ready, int total) { m_loadReady = ready; m_loadTotal = total; }
    void SetPreloadDone(bool done)             { m_preloadDone = done; }

    // Overlay flags
    static constexpr UINT OVL_AIRPORTS   = 1 << 0;
    static constexpr UINT OVL_VORS       = 1 << 1;
    static constexpr UINT OVL_NDBS       = 1 << 2;
    static constexpr UINT OVL_AIRSPACE   = 1 << 3;
    static constexpr UINT OVL_AIRWAYS    = 1 << 4;
    static constexpr UINT OVL_TERRAIN    = 1 << 5;
    static constexpr UINT OVL_FLIGHTPLAN = 1 << 6;

    void ToggleOverlay(UINT f) { m_overlayFlags ^= f; Invalidate(FALSE); }
    bool OverlayOn(UINT f)    const { return (m_overlayFlags & f) != 0; }

    // Airspace type filter flags -- all on by default
    static constexpr UINT AS_CTR    = 1 << 0;
    static constexpr UINT AS_ATZ    = 1 << 1;
    static constexpr UINT AS_MATZ   = 1 << 2;
    static constexpr UINT AS_TMA    = 1 << 3;
    static constexpr UINT AS_CTA    = 1 << 4;
    static constexpr UINT AS_RPD    = 1 << 5;   // Restricted/Prohibited/Danger
    static constexpr UINT AS_TMZRMZ = 1 << 6;   // TMZ/RMZ
    static constexpr UINT AS_OTHER  = 1 << 7;   // Glider/Wave/Other
    static constexpr UINT AS_ALL    = 0xFF;

    void ToggleAirspaceFilter(UINT f) { m_airspaceFilter ^= f; Invalidate(FALSE); }

    TileCache& GetCache() { return m_cache; }

    void LatLonToPixel(double lat, double lon, int& px, int& py) const;
    void PixelToLatLon(int px, int py, double& lat, double& lon) const;

protected:
    afx_msg void    OnPaint();
    afx_msg void    OnSize(UINT type, int cx, int cy);
    afx_msg void    OnLButtonDown(UINT flags, CPoint pt);
    afx_msg void    OnLButtonUp(UINT flags, CPoint pt);
    afx_msg void    OnMouseMove(UINT flags, CPoint pt);
    afx_msg BOOL    OnMouseWheel(UINT flags, short delta, CPoint pt);
    afx_msg LRESULT OnTileReady(WPARAM, LPARAM);
    DECLARE_MESSAGE_MAP()

private:
    void Render(CDC& dc);
    void DrawTiles(Gdiplus::Graphics& g);
    void DrawTerrain(Gdiplus::Graphics& g);
    void DrawFlightPlan(Gdiplus::Graphics& g);
    void DrawAirspace(Gdiplus::Graphics& g);
    void DrawAirways(Gdiplus::Graphics& g);
    void DrawNavaids(Gdiplus::Graphics& g);
    void DrawAirports(Gdiplus::Graphics& g);
    void DrawRunwayCones(Gdiplus::Graphics& g);
    void DrawSymVOR(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi);
    void DrawSymVORDME(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi);
    void DrawSymNDB(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi);
    void DrawSymAirport(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi);
    void DrawOverlayPanel(Gdiplus::Graphics& g);
    void DrawAirspaceSubPanel(Gdiplus::Graphics& g, float px, float py);
    void DrawHUD(Gdiplus::Graphics& g);
    void DrawScaleBar(Gdiplus::Graphics& g);
    void DrawLoadProgress(Gdiplus::Graphics& g);
    void EnsureOffscreen(CDC& dc, int w, int h);
    void Zoom(int delta, int mx, int my);
    void PixelToTileF(int px, int py, double& tx, double& ty) const;
    void TileFToPixel(double tx, double ty, int& px, int& py) const;
    bool IsOnScreen(int px, int py, int margin = 0) const;

    TileCache         m_cache;
    AviationDb*       m_avDb           = nullptr;
    AirspaceDb*       m_airspaceDb     = nullptr;
    AirwayDb*         m_airwayDb       = nullptr;
    TerrainSampler*   m_terrainSampler = nullptr;
    const FlightPlan* m_flightPlan     = nullptr;

    int      m_aircraftAltFt = 2000;

    MapLayer m_layer     = MapLayer::Street;
    double   m_lat       = 51.75;
    double   m_lon       = -2.5;
    int      m_zoom      = 9;
    int      m_winW      = 0, m_winH = 0;
    bool     m_sizeReady = false;
    UINT     m_overlayFlags   = OVL_AIRPORTS | OVL_VORS | OVL_NDBS | OVL_AIRSPACE | OVL_AIRWAYS;
    UINT     m_airspaceFilter = AS_ALL;

    bool   m_dragging     = false;
    CPoint m_dragStart    = { 0, 0 };
    double m_dragStartLat = 0, m_dragStartLon = 0;

    CDC     m_offDC;
    CBitmap m_offBmp;
    int     m_offW = 0, m_offH = 0;

    int  m_loadReady   = 0;
    int  m_loadTotal   = 0;
    bool m_preloadDone = false;

    // Main overlay panel button rects
    CRect  m_layerBtnRect;
    CRect  m_aptBtnRect, m_vorBtnRect, m_ndbBtnRect, m_airspaceBtnRect;
    CRect  m_airwayBtnRect, m_terrainBtnRect, m_fpBtnRect;

    // Airspace sub-panel button rects
    CRect  m_asCtrRect,  m_asAtzRect,  m_asMatzRect, m_asTmaRect;
    CRect  m_asCtaRect,  m_asRpdRect,  m_asTmzRect,  m_asOtherRect;
};
