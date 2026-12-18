#include "pch.h"
#include "framework.h"
#include "MapView.h"
#include "Airways.h"
#include "TerrainSampler.h"
#include "FlightPlan.h"
#include <cmath>
#include <sstream>
#include <iomanip>
#include "TerrainToolbar.h"
#include "FlightPlanToolbar.h"

// ---------------------------------------------------------------------------
IMPLEMENT_DYNAMIC(MapView, CWnd)

BEGIN_MESSAGE_MAP(MapView, CWnd)
    ON_WM_PAINT()
    ON_WM_SIZE()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSEWHEEL()
    ON_MESSAGE(WM_USER + 1, &MapView::OnTileReady)
END_MESSAGE_MAP()

// ---------------------------------------------------------------------------
// Project a lat/lon point by bearing (degrees true) and distance (nautical miles)
// ---------------------------------------------------------------------------
static void ProjectPoint(double lat, double lon, double bearingDeg, double distNm,
    double& outLat, double& outLon)
{
    const double DEG2RAD = 3.14159265358979323846 / 180.0;
    const double RAD2DEG = 180.0 / 3.14159265358979323846;
    double bearRad = bearingDeg * DEG2RAD;
    double distRad = distNm / (180.0 * 60.0 / 3.14159265358979323846);
    double lat1    = lat * DEG2RAD;
    double lon1    = lon * DEG2RAD;
    double lat2    = asin(sin(lat1) * cos(distRad) +
                          cos(lat1) * sin(distRad) * cos(bearRad));
    double lon2    = lon1 + atan2(sin(bearRad) * sin(distRad) * cos(lat1),
                                  cos(distRad) - sin(lat1) * sin(lat2));
    outLat = lat2 * RAD2DEG;
    outLon = lon2 * RAD2DEG;
}

// ---------------------------------------------------------------------------
MapView::MapView()
    : m_cache(L"C:\\$imProjects\\MovingMapMFC2\\x64\\Debug\\tiles")
{
}

MapView::~MapView()
{
    m_cache.Clear();
}

BOOL MapView::Create(CWnd* pParent, const CRect& rect)
{
    LPCTSTR cls = AfxRegisterWndClass(
        CS_HREDRAW | CS_VREDRAW,
        LoadCursor(nullptr, IDC_ARROW),
        (HBRUSH)GetStockObject(BLACK_BRUSH),
        nullptr);

    BOOL ok = CWnd::Create(cls, nullptr,
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        rect, pParent, 1);

    if (ok)
    {
        m_cache.SetNotifyWnd(m_hWnd);
        m_winW = rect.Width();
        m_winH = rect.Height();
        wchar_t dbg[128];
        swprintf_s(dbg, L"MapView::Create w=%d h=%d\n", m_winW, m_winH);
        OutputDebugStringW(dbg);
    }
    return ok;
}

// ---------------------------------------------------------------------------
void MapView::SetCentre(double lat, double lon)
{
    m_lat = lat; m_lon = lon;
    MapMath::Clamp(m_lat, m_lon);
    Invalidate(FALSE);
}

void MapView::GetCentre(double& lat, double& lon) const
{
    lat = m_lat; lon = m_lon;
}

void MapView::SetZoom(int z)
{
    int zMin, zMax;
    GetLayerZoomLimits(m_layer, zMin, zMax);
    m_zoom = z < zMin ? zMin : z > zMax ? zMax : z;
    Invalidate(FALSE);
}

void MapView::SetLayer(MapLayer layer)
{
    m_layer = layer;
    int zMin, zMax;
    GetLayerZoomLimits(layer, zMin, zMax);
    m_zoom = m_zoom < zMin ? zMin : m_zoom > zMax ? zMax : m_zoom;
    Invalidate(FALSE);
}

// ---------------------------------------------------------------------------
void MapView::PixelToTileF(int px, int py, double& tx, double& ty) const
{
    double cx, cy;
    MapMath::LatLonToTileF(m_lat, m_lon, m_zoom, cx, cy);
    tx = cx + (px - m_winW * 0.5) / MapMath::TILE_PX;
    ty = cy + (py - m_winH * 0.5) / MapMath::TILE_PX;
}

void MapView::TileFToPixel(double tx, double ty, int& px, int& py) const
{
    double cx, cy;
    MapMath::LatLonToTileF(m_lat, m_lon, m_zoom, cx, cy);
    px = (int)std::round((tx - cx) * MapMath::TILE_PX + m_winW * 0.5);
    py = (int)std::round((ty - cy) * MapMath::TILE_PX + m_winH * 0.5);
}

void MapView::LatLonToPixel(double lat, double lon, int& px, int& py) const
{
    double tx, ty;
    MapMath::LatLonToTileF(lat, lon, m_zoom, tx, ty);
    TileFToPixel(tx, ty, px, py);
}

void MapView::PixelToLatLon(int px, int py, double& lat, double& lon) const
{
    double tx, ty;
    PixelToTileF(px, py, tx, ty);
    MapMath::TileFToLatLon(tx, ty, m_zoom, lat, lon);
}

// ---------------------------------------------------------------------------
void MapView::Zoom(int delta, int mx, int my)
{
    int zMin, zMax;
    GetLayerZoomLimits(m_layer, zMin, zMax);
    int nz = m_zoom + delta;
    if (nz < zMin) nz = zMin;
    if (nz > zMax) nz = zMax;
    if (nz == m_zoom) return;

    double ptx, pty;
    PixelToTileF(mx, my, ptx, pty);
    double scale = std::pow(2.0, nz - m_zoom);
    ptx *= scale; pty *= scale;
    m_zoom = nz;
    MapMath::TileFToLatLon(
        ptx - (mx - m_winW * 0.5) / MapMath::TILE_PX,
        pty - (my - m_winH * 0.5) / MapMath::TILE_PX,
        m_zoom, m_lat, m_lon);
    MapMath::Clamp(m_lat, m_lon);
    Invalidate(FALSE);
}

// ---------------------------------------------------------------------------
void MapView::EnsureOffscreen(CDC& dc, int w, int h)
{
    if (w == m_offW && h == m_offH && m_offDC.GetSafeHdc()) return;
    if (m_offDC.GetSafeHdc())     m_offDC.DeleteDC();
    if (m_offBmp.GetSafeHandle()) m_offBmp.DeleteObject();
    m_offDC.CreateCompatibleDC(&dc);
    m_offBmp.CreateCompatibleBitmap(&dc, w, h);
    m_offDC.SelectObject(&m_offBmp);
    m_offW = w; m_offH = h;
}

// ---------------------------------------------------------------------------
void MapView::DrawTiles(Gdiplus::Graphics& g)
{
    double cx, cy;
    MapMath::LatLonToTileF(m_lat, m_lon, m_zoom, cx, cy);
    int maxT = MapMath::MaxTile(m_zoom);
    int tcx = (int)std::ceil((double)m_winW / MapMath::TILE_PX) + 2;
    int tcy = (int)std::ceil((double)m_winH / MapMath::TILE_PX) + 2;
    int tx0 = (int)std::floor(cx - (m_winW * 0.5) / MapMath::TILE_PX);
    int ty0 = (int)std::floor(cy - (m_winH * 0.5) / MapMath::TILE_PX);

    Gdiplus::SolidBrush phBr(Gdiplus::Color(255, 42, 50, 64));
    Gdiplus::SolidBrush dotBr(Gdiplus::Color(160, 160, 180, 200));
    Gdiplus::Font       dotFont(L"Segoe UI", 8.0f);
    Gdiplus::Pen        gridPen(Gdiplus::Color(20, 90, 110, 150), 0.5f);

    MapLayer baseLayer =
        (m_layer == MapLayer::Satellite) ? MapLayer::Satellite :
        (m_layer == MapLayer::Topo)      ? MapLayer::Topo :
        MapLayer::Street;

    for (int dy = 0; dy < tcy; dy++)
    {
        for (int dx = 0; dx < tcx; dx++)
        {
            int ttx = tx0 + dx, tty = ty0 + dy;
            int px, py;
            TileFToPixel((double)ttx, (double)tty, px, py);
            Gdiplus::Rect rect(px, py, MapMath::TILE_PX, MapMath::TILE_PX);

            if (ttx < 0 || tty < 0 || ttx > maxT || tty > maxT)
            {
                g.FillRectangle(&phBr, rect); continue;
            }

            auto e = m_cache.Request(baseLayer, m_zoom, ttx, tty);
            if (e.state == TileState::Ready && e.bmp)
                g.DrawImage(e.bmp, rect);
            else
            {
                g.FillRectangle(&phBr, rect);
                if (e.state == TileState::Pending)
                    g.DrawString(L"\u2022\u2022\u2022", -1, &dotFont,
                        Gdiplus::PointF((float)(px + 4), (float)(py + 4)), &dotBr);
            }
            g.DrawRectangle(&gridPen, rect);
        }
    }

    // Pass 2: Aero or Aviation overlay
    if (m_layer == MapLayer::Aero || m_layer == MapLayer::Aviation)
    {
        MapLayer overlayLayer = (m_layer == MapLayer::Aero) ? MapLayer::Aero : MapLayer::Aviation;
        for (int dy = 0; dy < tcy; dy++)
        {
            for (int dx = 0; dx < tcx; dx++)
            {
                int ttx = tx0 + dx, tty = ty0 + dy;
                if (ttx < 0 || tty < 0 || ttx > maxT || tty > maxT) continue;
                int px, py;
                TileFToPixel((double)ttx, (double)tty, px, py);
                Gdiplus::Rect rect(px, py, MapMath::TILE_PX, MapMath::TILE_PX);
                auto e = m_cache.Request(overlayLayer, m_zoom, ttx, tty);
                if (e.state == TileState::Ready && e.bmp)
                    g.DrawImage(e.bmp, rect);
            }
        }
    }
}

// ---------------------------------------------------------------------------
static Gdiplus::RectF DrawToggleBtn(Gdiplus::Graphics& g, float x, float y,
    const wchar_t* lbl, bool active, CRect& out)
{
    Gdiplus::Font f(L"Segoe UI", 8.5f, Gdiplus::FontStyleBold);
    Gdiplus::RectF bb; g.MeasureString(lbl, -1, &f, Gdiplus::PointF(0, 0), &bb);
    float bw = bb.Width + 14, bh = bb.Height + 6;
    Gdiplus::RectF r(x, y, bw, bh);
    Gdiplus::SolidBrush bg(active ? Gdiplus::Color(210, 40, 120, 50)   : Gdiplus::Color(160, 30, 35, 50));
    Gdiplus::Pen       bd(active  ? Gdiplus::Color(220, 100, 220, 110) : Gdiplus::Color(120, 80, 90, 110), 1.0f);
    Gdiplus::SolidBrush tx(active ? Gdiplus::Color(255, 180, 255, 185) : Gdiplus::Color(160, 140, 150, 170));
    g.FillRectangle(&bg, r); g.DrawRectangle(&bd, r);
    g.DrawString(lbl, -1, &f, Gdiplus::PointF(x + 7, y + 3), &tx);
    out.SetRect((int)x, (int)y, (int)(x + bw), (int)(y + bh));
    return r;
}

// ---------------------------------------------------------------------------
void MapView::DrawAirspaceSubPanel(Gdiplus::Graphics& g, float px, float py)
{
    const float pw = 94, ph = 182;
    Gdiplus::SolidBrush bg(Gdiplus::Color(170, 18, 22, 32));
    Gdiplus::Pen        bd(Gdiplus::Color(80, 80, 100, 130), 1.0f);
    g.FillRectangle(&bg, Gdiplus::RectF(px, py, pw, ph));
    g.DrawRectangle(&bd, Gdiplus::RectF(px, py, pw, ph));

    Gdiplus::Font tf(L"Segoe UI", 7.5f);
    Gdiplus::SolidBrush tb(Gdiplus::Color(130, 140, 160, 190));
    g.DrawString(L"AIRSPACE", -1, &tf, Gdiplus::PointF(px + 5, py + 3), &tb);

    float bx = px + 5, by = py + 17, gap = 20.0f;
    DrawToggleBtn(g, bx, by,           L"CTR",     (m_airspaceFilter & AS_CTR)    != 0, m_asCtrRect);
    DrawToggleBtn(g, bx, by + gap,     L"ATZ",     (m_airspaceFilter & AS_ATZ)    != 0, m_asAtzRect);
    DrawToggleBtn(g, bx, by + gap * 2, L"MATZ",    (m_airspaceFilter & AS_MATZ)   != 0, m_asMatzRect);
    DrawToggleBtn(g, bx, by + gap * 3, L"TMA",     (m_airspaceFilter & AS_TMA)    != 0, m_asTmaRect);
    DrawToggleBtn(g, bx, by + gap * 4, L"CTA",     (m_airspaceFilter & AS_CTA)    != 0, m_asCtaRect);
    DrawToggleBtn(g, bx, by + gap * 5, L"R/P/D",   (m_airspaceFilter & AS_RPD)    != 0, m_asRpdRect);
    DrawToggleBtn(g, bx, by + gap * 6, L"TMZ/RMZ", (m_airspaceFilter & AS_TMZRMZ) != 0, m_asTmzRect);
    DrawToggleBtn(g, bx, by + gap * 7, L"Other",   (m_airspaceFilter & AS_OTHER)  != 0, m_asOtherRect);
}

// ---------------------------------------------------------------------------
void MapView::DrawOverlayPanel(Gdiplus::Graphics& g)
{
    float pw = 94, ph = 188, px = 8, py = 8;
    Gdiplus::SolidBrush bg(Gdiplus::Color(170, 18, 22, 32));
    Gdiplus::Pen        bd(Gdiplus::Color(80, 80, 100, 130), 1.0f);
    g.FillRectangle(&bg, Gdiplus::RectF(px, py, pw, ph));
    g.DrawRectangle(&bd, Gdiplus::RectF(px, py, pw, ph));
    Gdiplus::Font tf(L"Segoe UI", 7.5f);
    Gdiplus::SolidBrush tb(Gdiplus::Color(130, 140, 160, 190));
    g.DrawString(L"OVERLAYS", -1, &tf, Gdiplus::PointF(px + 5, py + 3), &tb);

    float bx = px + 5, by = py + 17, gap = 20.0f;
    DrawToggleBtn(g, bx, by,           L"Airports", (m_overlayFlags & OVL_AIRPORTS)   != 0, m_aptBtnRect);
    DrawToggleBtn(g, bx, by + gap,     L"VOR/DME",  (m_overlayFlags & OVL_VORS)       != 0, m_vorBtnRect);
    DrawToggleBtn(g, bx, by + gap * 2, L"NDB",      (m_overlayFlags & OVL_NDBS)       != 0, m_ndbBtnRect);
    DrawToggleBtn(g, bx, by + gap * 3, L"Airspace", (m_overlayFlags & OVL_AIRSPACE)   != 0, m_airspaceBtnRect);
    DrawToggleBtn(g, bx, by + gap * 4, L"Airways",  (m_overlayFlags & OVL_AIRWAYS)    != 0, m_airwayBtnRect);
    DrawToggleBtn(g, bx, by + gap * 5, L"Terrain",  (m_overlayFlags & OVL_TERRAIN)    != 0, m_terrainBtnRect);
    DrawToggleBtn(g, bx, by + gap * 6, L"F-Plan",   (m_overlayFlags & OVL_FLIGHTPLAN) != 0, m_fpBtnRect);

    if (m_overlayFlags & OVL_AIRSPACE)
        DrawAirspaceSubPanel(g, px + pw + 4, py);

    // Layer button -- top right
    const wchar_t* lbl =
        (m_layer == MapLayer::Satellite) ? L"  Sat  " :
        (m_layer == MapLayer::Aero)      ? L"  Aero " :
        (m_layer == MapLayer::Topo)      ? L"  Topo " :
        (m_layer == MapLayer::Aviation)  ? L"  AIP  " : L"  Map  ";
    Gdiplus::Color btnCol =
        (m_layer == MapLayer::Satellite) ? Gdiplus::Color(220,  30,  80, 160) :
        (m_layer == MapLayer::Aero)      ? Gdiplus::Color(220, 120,  60,  20) :
        (m_layer == MapLayer::Topo)      ? Gdiplus::Color(220,  80,  60,  20) :
        (m_layer == MapLayer::Aviation)  ? Gdiplus::Color(220,  20, 100,  80) :
        Gdiplus::Color(220, 30, 110, 50);
    Gdiplus::Font bf(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold);
    Gdiplus::RectF bb; g.MeasureString(lbl, -1, &bf, Gdiplus::PointF(0, 0), &bb);
    float bw = bb.Width + 16, bh = bb.Height + 8;
    float bxr = (float)m_winW - bw - 8, byr = 8;
    m_layerBtnRect.SetRect((int)bxr, (int)byr, (int)(bxr + bw), (int)(byr + bh));
    Gdiplus::SolidBrush bbg(btnCol);
    Gdiplus::Pen        bbd(Gdiplus::Color(200, 180, 200, 255), 1.0f);
    Gdiplus::SolidBrush btx(Gdiplus::Color(255, 240, 245, 255));
    g.FillRectangle(&bbg, Gdiplus::RectF(bxr, byr, bw, bh));
    g.DrawRectangle(&bbd, Gdiplus::RectF(bxr, byr, bw, bh));
    g.DrawString(lbl, -1, &bf, Gdiplus::PointF(bxr + 8, byr + 4), &btx);
}

// ---------------------------------------------------------------------------
void MapView::DrawHUD(Gdiplus::Graphics& g)
{
    std::wostringstream o;
    o << L"Z:" << m_zoom << L"  "
      << std::fixed << std::setprecision(4)
      << m_lat << L"\u00b0N  " << m_lon << L"\u00b0E";

    Gdiplus::Font       hf(L"Consolas", 9.5f);
    Gdiplus::SolidBrush hbg(Gdiplus::Color(180, 20, 24, 32));
    Gdiplus::SolidBrush htx(Gdiplus::Color(255, 180, 210, 255));
    Gdiplus::RectF      bb;
    g.MeasureString(o.str().c_str(), -1, &hf, Gdiplus::PointF(0, 0), &bb);
    float bx = 8, by = (float)m_winH - bb.Height - 10;
    g.FillRectangle(&hbg, Gdiplus::RectF(bx, by, bb.Width + 16, bb.Height + 6));
    g.DrawString(o.str().c_str(), -1, &hf, Gdiplus::PointF(bx + 8, by + 3), &htx);
}

// ---------------------------------------------------------------------------
void MapView::DrawScaleBar(Gdiplus::Graphics& g)
{
    double mpp = MapMath::MetresPerPixel(m_lat, m_zoom);
    double tgt = 100;
    if (mpp * 120 > 50000) tgt = 50000;
    else if (mpp * 120 > 10000) tgt = 10000;
    else if (mpp * 120 > 1000)  tgt = 1000;
    else if (mpp * 120 > 500)   tgt = 500;

    int bp = (int)(tgt / mpp);
    int bx = m_winW - bp - 16, by = m_winH - 28;

    Gdiplus::SolidBrush sbg(Gdiplus::Color(180, 20, 24, 32));
    g.FillRectangle(&sbg, Gdiplus::Rect(bx - 4, by - 4, bp + 8, 24));
    Gdiplus::Pen barPen(Gdiplus::Color(255, 220, 230, 255), 2.0f);
    Gdiplus::Pen tickPen(Gdiplus::Color(255, 220, 230, 255), 1.5f);
    g.DrawLine(&barPen, bx, by + 10, bx + bp, by + 10);
    g.DrawLine(&tickPen, bx, by + 5, bx, by + 15);
    g.DrawLine(&tickPen, bx + bp, by + 5, bx + bp, by + 15);

    std::wostringstream o;
    if (tgt >= 1000) o << (int)(tgt / 1000) << L" km";
    else             o << (int)tgt << L" m";
    Gdiplus::Font       sf(L"Segoe UI", 8.5f);
    Gdiplus::SolidBrush stx(Gdiplus::Color(255, 220, 230, 255));
    Gdiplus::RectF      lb;
    g.MeasureString(o.str().c_str(), -1, &sf, Gdiplus::PointF(0, 0), &lb);
    g.DrawString(o.str().c_str(), -1, &sf,
        Gdiplus::PointF((float)(bx + bp / 2) - lb.Width / 2, (float)(by - 2)), &stx);
}

// ---------------------------------------------------------------------------
void MapView::DrawLoadProgress(Gdiplus::Graphics& g)
{
    if (m_preloadDone && m_loadReady >= m_loadTotal) return;
    if (m_loadTotal <= 0) return;

    float pct = (float)m_loadReady / (float)m_loadTotal;
    int barW = m_winW - 40, barH = 18;
    int bx = 20, by = m_winH - 50;

    Gdiplus::SolidBrush bg(Gdiplus::Color(200, 15, 20, 32));
    g.FillRectangle(&bg, Gdiplus::Rect(bx - 4, by - 4, barW + 8, barH + 26));
    Gdiplus::SolidBrush track(Gdiplus::Color(180, 40, 45, 60));
    g.FillRectangle(&track, Gdiplus::Rect(bx, by, barW, barH));
    int fillW = (int)(barW * pct);
    if (fillW > 0) {
        Gdiplus::SolidBrush fill(Gdiplus::Color(220, 40, 160, 80));
        g.FillRectangle(&fill, Gdiplus::Rect(bx, by, fillW, barH));
    }
    Gdiplus::Pen border(Gdiplus::Color(120, 80, 100, 130), 1.0f);
    g.DrawRectangle(&border, Gdiplus::Rect(bx, by, barW, barH));
    wchar_t lbl[64];
    swprintf_s(lbl, L"Loading tiles  %d / %d  (%.0f%%)", m_loadReady, m_loadTotal, pct * 100.0f);
    Gdiplus::Font       f(L"Segoe UI", 8.5f);
    Gdiplus::SolidBrush tx(Gdiplus::Color(220, 180, 210, 255));
    g.DrawString(lbl, -1, &f, Gdiplus::PointF((float)bx, (float)(by + barH + 4)), &tx);
}

// ---------------------------------------------------------------------------
void MapView::Render(CDC& dc)
{
    Gdiplus::Graphics g(dc.GetSafeHdc());
    g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    Gdiplus::SolidBrush bg(Gdiplus::Color(255, 28, 34, 46));
    g.FillRectangle(&bg, 0, 0, m_winW, m_winH);

    DrawTiles(g);
    if (m_overlayFlags & OVL_TERRAIN)    DrawTerrain(g);
    if (m_overlayFlags & OVL_FLIGHTPLAN) DrawFlightPlan(g);
    if (m_overlayFlags & OVL_AIRSPACE)   DrawAirspace(g);
    if (m_overlayFlags & OVL_AIRWAYS)    DrawAirways(g);
    if (m_overlayFlags & OVL_VORS)       DrawNavaids(g);
    if (m_overlayFlags & OVL_AIRPORTS)   DrawAirports(g);
    if (m_overlayFlags & OVL_AIRPORTS)   DrawRunwayCones(g);
    DrawScaleBar(g);
    DrawLoadProgress(g);
    DrawHUD(g);
    DrawOverlayPanel(g);

    int hx = m_winW / 2, hy = m_winH / 2;
    Gdiplus::Pen c1(Gdiplus::Color(220, 255, 80, 80), 1.5f);
    Gdiplus::Pen c2(Gdiplus::Color(100, 255, 80, 80), 1.0f);
    g.DrawLine(&c1, hx - 12, hy, hx + 12, hy);
    g.DrawLine(&c1, hx, hy - 12, hx, hy + 12);
    g.DrawEllipse(&c2, hx - 5, hy - 5, 10, 10);
}

// ---------------------------------------------------------------------------
void MapView::OnPaint()
{
    CPaintDC dc(this);
    CRect cr; GetClientRect(&cr);
    int w = cr.Width(), h = cr.Height();
    if (w < 1 || h < 1 || !m_sizeReady) return;
    m_winW = w; m_winH = h;
    EnsureOffscreen(dc, w, h);
    Render(m_offDC);
    dc.BitBlt(0, 0, w, h, &m_offDC, 0, 0, SRCCOPY);
}

void MapView::OnSize(UINT type, int cx, int cy)
{
    CWnd::OnSize(type, cx, cy);
    if (cx > 10 && cy > 10)
    {
        m_winW = cx; m_winH = cy;
        if (!m_sizeReady) { m_sizeReady = true; OutputDebugStringW(L"MapView: sizeReady\n"); }
        if (m_offDC.GetSafeHdc())     m_offDC.DeleteDC();
        if (m_offBmp.GetSafeHandle()) m_offBmp.DeleteObject();
        m_offW = m_offH = 0;
    }
    Invalidate(FALSE);
}

// ---------------------------------------------------------------------------
void MapView::OnLButtonDown(UINT flags, CPoint pt)
{
    if (m_aptBtnRect.PtInRect(pt))      { ToggleOverlay(OVL_AIRPORTS);   return; }
    if (m_vorBtnRect.PtInRect(pt))      { ToggleOverlay(OVL_VORS);       return; }
    if (m_ndbBtnRect.PtInRect(pt))      { ToggleOverlay(OVL_NDBS);       return; }
    if (m_airspaceBtnRect.PtInRect(pt)) { ToggleOverlay(OVL_AIRSPACE);   return; }
    if (m_airwayBtnRect.PtInRect(pt))   { ToggleOverlay(OVL_AIRWAYS);    return; }
    if (m_terrainBtnRect.PtInRect(pt))
    {
        ToggleOverlay(OVL_TERRAIN);
        if (GetParent()) GetParent()->PostMessage(WM_ALTITUDE_CHANGED, (WPARAM)-1, 0);
        return;
    }
    if (m_fpBtnRect.PtInRect(pt))
    {
        ToggleOverlay(OVL_FLIGHTPLAN);
        if (GetParent()) GetParent()->PostMessage(WM_FLIGHTPLAN_CHANGED, (WPARAM)-1, 0);
        return;
    }

    if (m_overlayFlags & OVL_AIRSPACE)
    {
        if (m_asCtrRect.PtInRect(pt))   { ToggleAirspaceFilter(AS_CTR);    return; }
        if (m_asAtzRect.PtInRect(pt))   { ToggleAirspaceFilter(AS_ATZ);    return; }
        if (m_asMatzRect.PtInRect(pt))  { ToggleAirspaceFilter(AS_MATZ);   return; }
        if (m_asTmaRect.PtInRect(pt))   { ToggleAirspaceFilter(AS_TMA);    return; }
        if (m_asCtaRect.PtInRect(pt))   { ToggleAirspaceFilter(AS_CTA);    return; }
        if (m_asRpdRect.PtInRect(pt))   { ToggleAirspaceFilter(AS_RPD);    return; }
        if (m_asTmzRect.PtInRect(pt))   { ToggleAirspaceFilter(AS_TMZRMZ); return; }
        if (m_asOtherRect.PtInRect(pt)) { ToggleAirspaceFilter(AS_OTHER);  return; }
    }

    if (m_layerBtnRect.PtInRect(pt))
    {
        MapLayer next =
            (m_layer == MapLayer::Street)    ? MapLayer::Satellite :
            (m_layer == MapLayer::Satellite) ? MapLayer::Aero :
            (m_layer == MapLayer::Aero)      ? MapLayer::Topo :
            (m_layer == MapLayer::Topo)      ? MapLayer::Aviation :
            MapLayer::Street;
        SetLayer(next);
        return;
    }

    m_dragging = true;
    m_dragStart = pt;
    m_dragStartLat = m_lat;
    m_dragStartLon = m_lon;
    SetCapture();
    CWnd::OnLButtonDown(flags, pt);
}

void MapView::OnLButtonUp(UINT flags, CPoint pt)
{
    m_dragging = false;
    ReleaseCapture();
    CWnd::OnLButtonUp(flags, pt);
}

void MapView::OnMouseMove(UINT flags, CPoint pt)
{
    if (m_dragging)
    {
        int dx = pt.x - m_dragStart.x;
        int dy = pt.y - m_dragStart.y;
        double cx, cy;
        MapMath::LatLonToTileF(m_dragStartLat, m_dragStartLon, m_zoom, cx, cy);
        MapMath::TileFToLatLon(
            cx - (double)dx / MapMath::TILE_PX,
            cy - (double)dy / MapMath::TILE_PX,
            m_zoom, m_lat, m_lon);
        MapMath::Clamp(m_lat, m_lon);
        Invalidate(FALSE);
    }
    CWnd::OnMouseMove(flags, pt);
}

BOOL MapView::OnMouseWheel(UINT flags, short delta, CPoint pt)
{
    ScreenToClient(&pt);
    Zoom(delta > 0 ? 1 : -1, pt.x, pt.y);
    return TRUE;
}

LRESULT MapView::OnTileReady(WPARAM, LPARAM)
{
    Invalidate(FALSE);
    return 0;
}

bool MapView::IsOnScreen(int px, int py, int margin) const
{
    return px >= -margin && py >= -margin
        && px <= m_winW + margin && py <= m_winH + margin;
}

// ---------------------------------------------------------------------------
void MapView::DrawSymVOR(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi)
{
    Gdiplus::Color col(hi ? 255 : 220, 80, 180, 255);
    Gdiplus::Pen pen(col, hi ? 2.0f : 1.5f);
    Gdiplus::SolidBrush fill(Gdiplus::Color(hi ? 60 : 30, 80, 180, 255));
    Gdiplus::PointF pts[6];
    for (int i = 0; i < 6; i++) {
        double a = i * MapMath::PI / 3.0 - MapMath::PI / 6.0;
        pts[i].X = (float)(cx + r * cos(a)); pts[i].Y = (float)(cy + r * sin(a));
    }
    g.FillPolygon(&fill, pts, 6); g.DrawPolygon(&pen, pts, 6);
    Gdiplus::SolidBrush dot(col); g.FillEllipse(&dot, cx - 2, cy - 2, 4, 4);
}

void MapView::DrawSymVORDME(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi)
{
    Gdiplus::Color col(hi ? 255 : 220, 80, 200, 255);
    Gdiplus::Pen pen(col, hi ? 2.0f : 1.5f);
    Gdiplus::SolidBrush fill(Gdiplus::Color(hi ? 60 : 30, 80, 200, 255));
    int s = r + 4;
    Gdiplus::PointF sq[4];
    sq[0].X = (float)cx;       sq[0].Y = (float)(cy - s);
    sq[1].X = (float)(cx + s); sq[1].Y = (float)cy;
    sq[2].X = (float)cx;       sq[2].Y = (float)(cy + s);
    sq[3].X = (float)(cx - s); sq[3].Y = (float)cy;
    g.DrawPolygon(&pen, sq, 4);
    Gdiplus::PointF pts[6];
    for (int i = 0; i < 6; i++) {
        double a = i * MapMath::PI / 3.0 - MapMath::PI / 6.0;
        pts[i].X = (float)(cx + r * cos(a)); pts[i].Y = (float)(cy + r * sin(a));
    }
    g.FillPolygon(&fill, pts, 6); g.DrawPolygon(&pen, pts, 6);
    Gdiplus::SolidBrush dot(col); g.FillEllipse(&dot, cx - 2, cy - 2, 4, 4);
}

void MapView::DrawSymNDB(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi)
{
    Gdiplus::Color col(hi ? 255 : 210, 255, 160, 60);
    Gdiplus::Pen pen(col, hi ? 2.0f : 1.5f);
    Gdiplus::REAL dash[2] = { 4.0f, 3.0f };
    pen.SetDashPattern(dash, 2);
    g.DrawEllipse(&pen, cx - r, cy - r, r * 2, r * 2);
    pen.SetDashStyle(Gdiplus::DashStyleSolid);
    int r2 = r > 4 ? r - 4 : 1;
    g.DrawEllipse(&pen, cx - r2, cy - r2, r2 * 2, r2 * 2);
    Gdiplus::SolidBrush dot(col); g.FillEllipse(&dot, cx - 2, cy - 2, 5, 5);
}

void MapView::DrawSymAirport(Gdiplus::Graphics& g, int cx, int cy, int r, bool hi)
{
    Gdiplus::Color col(hi ? 255 : 210, 255, 230, 80);
    Gdiplus::Pen pen(col, hi ? 2.0f : 1.5f);
    Gdiplus::SolidBrush fill(Gdiplus::Color(hi ? 50 : 25, 255, 230, 80));
    g.FillEllipse(&fill, cx - r, cy - r, r * 2, r * 2);
    g.DrawEllipse(&pen, cx - r, cy - r, r * 2, r * 2);
    if (r >= 5) {
        g.DrawLine(&pen, cx - r + 2, cy, cx + r - 2, cy);
        g.DrawLine(&pen, cx, cy - r + 2, cx, cy + r - 2);
    }
    // Outer blue circle (ATZ style)
    if (r >= 5)
    {
        int outerR = r * 3;
        Gdiplus::Pen outerPen(Gdiplus::Color(180, 60, 120, 220), 1.5f);
        g.DrawEllipse(&outerPen, cx - outerR, cy - outerR, outerR * 2, outerR * 2);
    }
}

// ---------------------------------------------------------------------------
void MapView::DrawNavaids(Gdiplus::Graphics& g)
{
    if (!m_avDb || m_zoom < 7) return;
    bool sv = (m_overlayFlags & OVL_VORS) != 0;
    bool sn = (m_overlayFlags & OVL_NDBS) != 0;
    Gdiplus::Font idf(L"Segoe UI", 7.5f, Gdiplus::FontStyleBold);
    Gdiplus::SolidBrush bg(Gdiplus::Color(150, 15, 20, 32));

    for (auto& n : m_avDb->navaids)
    {
        bool isN = (n.type == NavaidType::NDB);
        if (isN && !sn) continue;
        if (!isN && !sv) continue;
        int px, py; LatLonToPixel(n.lat, n.lon, px, py);
        if (!IsOnScreen(px, py, 100)) continue;
        int r = m_zoom >= 10 ? 8 : m_zoom >= 8 ? 6 : 5;

        // VOR compass rose at zoom >= 10
        if (!isN && m_zoom >= 10)
        {
            const double ROSE_NM = 10.0;
            Gdiplus::Pen rosePen(Gdiplus::Color(180, 80, 180, 255), 1.5f);   // was 100 alpha, 1.0f
            Gdiplus::Pen tickPen(Gdiplus::Color(230, 80, 180, 255), 2.0f);   // was 160 alpha, 1.5f
            Gdiplus::SolidBrush roseTx(Gdiplus::Color(255, 160, 200, 255));  // was 200 alpha
            Gdiplus::Font roseFont(L"Segoe UI", 6.5f);
            Gdiplus::SolidBrush roseBg(Gdiplus::Color(120, 15, 18, 28));

            // Compute pixel radius
            double edgeLat, edgeLon;
            ProjectPoint(n.lat, n.lon, 0.0, ROSE_NM, edgeLat, edgeLon);
            int ex, ey;
            LatLonToPixel(edgeLat, edgeLon, ex, ey);
            int rPx = abs(py - ey);
            if (rPx >= 20 && rPx <= 600)
            {
                // Outer circle
                g.DrawEllipse(&rosePen, px - rPx, py - rPx, rPx * 2, rPx * 2);

                // Tick marks every 10 degrees, labels every 30
                for (int deg = 0; deg < 360; deg += 10)
                {
                    bool major = (deg % 30 == 0);
                    double outerNm = ROSE_NM;
                    double innerNm = major ? ROSE_NM * 0.85 : ROSE_NM * 0.92;

                    double oLat, oLon, iLat, iLon;
                    ProjectPoint(n.lat, n.lon, (double)deg, outerNm, oLat, oLon);
                    ProjectPoint(n.lat, n.lon, (double)deg, innerNm, iLat, iLon);
                    int ox, oy, ix, iy;
                    LatLonToPixel(oLat, oLon, ox, oy);
                    LatLonToPixel(iLat, iLon, ix, iy);
                    g.DrawLine(major ? &tickPen : &rosePen, ox, oy, ix, iy);

                    if (major)
                    {
                        double lLat, lLon;
                        ProjectPoint(n.lat, n.lon, (double)deg, ROSE_NM * 0.75, lLat, lLon);
                        int lx, ly;
                        LatLonToPixel(lLat, lLon, lx, ly);
                        wchar_t txt[8];
                        swprintf_s(txt, L"%d", deg);
                        Gdiplus::RectF bb;
                        g.MeasureString(txt, -1, &roseFont, Gdiplus::PointF(0, 0), &bb);
                        float fx = (float)lx - bb.Width / 2, fy = (float)ly - bb.Height / 2;
                        g.FillRectangle(&roseBg, Gdiplus::RectF(fx - 1, fy - 1, bb.Width + 2, bb.Height + 2));
                        g.DrawString(txt, -1, &roseFont, Gdiplus::PointF(fx, fy), &roseTx);
                    }
                }

                // Radial lines every 30 degrees
                for (int deg = 0; deg < 360; deg += 30)
                {
                    double rLat, rLon;
                    ProjectPoint(n.lat, n.lon, (double)deg, ROSE_NM * 0.85, rLat, rLon);
                    int rx, ry;
                    LatLonToPixel(rLat, rLon, rx, ry);
                    g.DrawLine(&rosePen, px, py, rx, ry);
                }
            }
        }

        switch (n.type) {
        case NavaidType::VOR:    DrawSymVOR(g, px, py, r, false);    break;
        case NavaidType::VORDME: DrawSymVORDME(g, px, py, r, false); break;
        case NavaidType::NDB:    DrawSymNDB(g, px, py, r, false);    break;
        }

        if (m_zoom >= 8 && !n.ident.empty()) {
            Gdiplus::Color lc = isN ? Gdiplus::Color(210, 255, 175, 80)
                                    : Gdiplus::Color(210, 120, 210, 255);
            Gdiplus::SolidBrush lb(lc);
            Gdiplus::RectF bb;
            g.MeasureString(n.ident.c_str(), -1, &idf, Gdiplus::PointF(0, 0), &bb);
            float lx = (float)px + r + 4, ly = (float)py - bb.Height / 2;
            g.FillRectangle(&bg, Gdiplus::RectF(lx - 1, ly - 1, bb.Width + 2, bb.Height + 2));
            g.DrawString(n.ident.c_str(), -1, &idf, Gdiplus::PointF(lx, ly), &lb);
        }
    }
}

// ---------------------------------------------------------------------------
void MapView::DrawAirports(Gdiplus::Graphics& g)
{
    if (!m_avDb || m_zoom < 7) return;
    Gdiplus::Font lf(L"Segoe UI", 7.5f, Gdiplus::FontStyleBold);
    Gdiplus::SolidBrush lb(Gdiplus::Color(210, 255, 235, 100));
    Gdiplus::SolidBrush bg(Gdiplus::Color(150, 15, 20, 32));
    for (auto& a : m_avDb->airports)
    {
        int px, py; LatLonToPixel(a.lat, a.lon, px, py);
        if (!IsOnScreen(px, py)) continue;
        int r = m_zoom >= 10 ? 7 : m_zoom >= 8 ? 5 : 4;
        DrawSymAirport(g, px, py, r, false);
        if (m_zoom >= 8) {
            Gdiplus::RectF bb; g.MeasureString(a.icao.c_str(), -1, &lf, Gdiplus::PointF(0, 0), &bb);
            float lx = (float)px + r + 3, ly = (float)py - bb.Height / 2;
            g.FillRectangle(&bg, Gdiplus::RectF(lx - 1, ly - 1, bb.Width + 2, bb.Height + 2));
            g.DrawString(a.icao.c_str(), -1, &lf, Gdiplus::PointF(lx, ly), &lb);
        }
    }
}

// ---------------------------------------------------------------------------
void MapView::DrawRunwayCones(Gdiplus::Graphics& g)
{
    if (!m_avDb || m_zoom < 9) return;

    const double CONE_NM   = 10.0;
    const double FAN_DEG   = 10.0;
    const int    CONE_STEPS = 12;

    Gdiplus::SolidBrush coneFill(Gdiplus::Color(30, 100, 180, 255));
    Gdiplus::Pen        coneEdge(Gdiplus::Color(120, 100, 180, 255), 1.0f);
    Gdiplus::Pen        clPen(Gdiplus::Color(160, 100, 180, 255), 1.0f);
    Gdiplus::REAL dash[2] = { 8.0f, 4.0f };
    clPen.SetDashPattern(dash, 2);

    // Viewport lat/lon bounds for culling
    double vLatMin, vLatMax, vLonMin, vLonMax;
    {
        double lat1, lon1, lat2, lon2;
        PixelToLatLon(0, 0, lat1, lon1);
        PixelToLatLon(m_winW, m_winH, lat2, lon2);
        vLatMin = lat2 - 0.2; vLatMax = lat1 + 0.2;
        vLonMin = lon1 - 0.2; vLonMax = lon2 + 0.2;
    }

    for (auto& ap : m_avDb->airports)
    {
        // Viewport cull on airport position
        if (ap.lat < vLatMin || ap.lat > vLatMax ||
            ap.lon < vLonMin || ap.lon > vLonMax) continue;

        for (auto& rwy : ap.runways)
        {
            for (int end = 0; end < 2; end++)
            {
                double thLat = (end == 0) ? rwy.lat1 : rwy.lat2;
                double thLon = (end == 0) ? rwy.lon1 : rwy.lon2;
                double hdg   = (end == 0) ? rwy.hdg1 : rwy.hdg2;

                int tx, ty;
                LatLonToPixel(thLat, thLon, tx, ty);
                if (!IsOnScreen(tx, ty, 300)) continue;

                // Build fan polygon
                std::vector<Gdiplus::PointF> pts;
                pts.push_back(Gdiplus::PointF((float)tx, (float)ty));
                for (int i = 0; i <= CONE_STEPS; i++)
                {
                    double angle = (hdg - FAN_DEG) + (2.0 * FAN_DEG * i / CONE_STEPS);
                    double pLat, pLon;
                    ProjectPoint(thLat, thLon, angle, CONE_NM, pLat, pLon);
                    int px, py;
                    LatLonToPixel(pLat, pLon, px, py);
                    pts.push_back(Gdiplus::PointF((float)px, (float)py));
                }
                pts.push_back(Gdiplus::PointF((float)tx, (float)ty));

                g.FillPolygon(&coneFill, pts.data(), (INT)pts.size());
                g.DrawPolygon(&coneEdge, pts.data(), (INT)pts.size() - 1);

                // Centreline dashes
                double clLat, clLon;
                ProjectPoint(thLat, thLon, hdg, CONE_NM, clLat, clLon);
                int clx, cly;
                LatLonToPixel(clLat, clLon, clx, cly);
                g.DrawLine(&clPen, tx, ty, clx, cly);
            }
        }
    }
}

// ---------------------------------------------------------------------------
void MapView::DrawAirspace(Gdiplus::Graphics& g)
{
    if (!m_airspaceDb || m_zoom < 7) return;
    bool detailOnly = (m_zoom < 9);

    auto GetColour = [](const Airspace& as, bool fill) -> Gdiplus::Color {
        BYTE a = fill ? 0 : 200;   // fill alpha=0 -- outlines only
        switch (as.type) {
        case AirspaceType::Restricted:
        case AirspaceType::Prohibited: return Gdiplus::Color(a, 220,  50,  50);
        case AirspaceType::Danger:     return Gdiplus::Color(a, 255, 140,   0);
        case AirspaceType::CTR:        return Gdiplus::Color(a,  50,  50, 220);
        case AirspaceType::TMA:        return Gdiplus::Color(a,  50, 100, 220);
        case AirspaceType::CTA:        return Gdiplus::Color(a,  80, 130, 220);
        case AirspaceType::ATZ:        return Gdiplus::Color(a,  50, 180, 220);
        case AirspaceType::MATZ:       return Gdiplus::Color(a,  50, 180, 180);
        case AirspaceType::TMZ:
        case AirspaceType::RMZ:        return Gdiplus::Color(a, 180,   0, 180);
        case AirspaceType::Glider:     return Gdiplus::Color(a,  50, 180,  50);
        case AirspaceType::Wave:       return Gdiplus::Color(a,  50, 180, 180);
        default:
            switch (as.cls) {
            case AirspaceClass::C: return Gdiplus::Color(a,  50,  50, 220);
            case AirspaceClass::D: return Gdiplus::Color(a,  50, 150, 220);
            default:               return Gdiplus::Color(a, 150, 150, 150);
            }
        }
    };

    auto TypeToFilter = [](const Airspace& as) -> UINT {
        switch (as.type) {
        case AirspaceType::CTR:                                  return MapView::AS_CTR;
        case AirspaceType::ATZ:                                  return MapView::AS_ATZ;
        case AirspaceType::MATZ:                                 return MapView::AS_MATZ;
        case AirspaceType::TMA:                                  return MapView::AS_TMA;
        case AirspaceType::CTA:                                  return MapView::AS_CTA;
        case AirspaceType::Restricted:
        case AirspaceType::Prohibited:
        case AirspaceType::Danger:                               return MapView::AS_RPD;
        case AirspaceType::TMZ:
        case AirspaceType::RMZ:                                  return MapView::AS_TMZRMZ;
        default:                                                 return MapView::AS_OTHER;
        }
    };

    Gdiplus::Font labelFont(L"Segoe UI", 7.0f);
    for (auto& as : m_airspaceDb->airspaces)
    {
        if (as.points.size() < 3) continue;
        if (!(m_airspaceFilter & TypeToFilter(as))) continue;

        if (detailOnly) {
            switch (as.type) {
            case AirspaceType::CTR: case AirspaceType::TMA: case AirspaceType::CTA:
            case AirspaceType::Restricted: case AirspaceType::Prohibited: case AirspaceType::Danger:
                break;
            default: continue;
            }
        }

        std::vector<Gdiplus::PointF> pts;
        pts.reserve(as.points.size());
        bool anyOn = false;
        for (auto& p : as.points) {
            int px, py; LatLonToPixel(p.second, p.first, px, py);
            pts.push_back(Gdiplus::PointF((float)px, (float)py));
            if (IsOnScreen(px, py, 200)) anyOn = true;
        }
        if (!anyOn) continue;

        Gdiplus::SolidBrush fillBr(GetColour(as, true));
        Gdiplus::Pen linePen(GetColour(as, false), 3.0f);  // 1.5
        if (as.type == AirspaceType::Glider || as.type == AirspaceType::Wave || as.type == AirspaceType::MATZ) {
            Gdiplus::REAL dash[2] = { 6.0f, 3.0f }; linePen.SetDashPattern(dash, 2);
        }
        g.FillPolygon(&fillBr, pts.data(), (INT)pts.size());
        g.DrawPolygon(&linePen, pts.data(), (INT)pts.size());

        if (m_zoom >= 9) {
            float cx = 0, cy = 0;
            for (auto& p : pts) { cx += p.X; cy += p.Y; }
            cx /= (float)pts.size(); cy /= (float)pts.size();
            if (IsOnScreen((int)cx, (int)cy)) {
                Gdiplus::SolidBrush lb(Gdiplus::Color(220, 255, 255, 255));
                Gdiplus::SolidBrush bgb(Gdiplus::Color(140, 15, 18, 28));
                Gdiplus::RectF bb; g.MeasureString(as.name.c_str(), -1, &labelFont, Gdiplus::PointF(0, 0), &bb);
                float lx = cx - bb.Width / 2, ly = cy - bb.Height / 2;
                g.FillRectangle(&bgb, Gdiplus::RectF(lx - 1, ly - 1, bb.Width + 2, bb.Height + 2));
                g.DrawString(as.name.c_str(), -1, &labelFont, Gdiplus::PointF(lx, ly), &lb);
            }
        }
    }
}

// ---------------------------------------------------------------------------
static std::vector<std::pair<float, float>>
PolylineNormals(const std::vector<Gdiplus::PointF>& pts)
{
    int n = (int)pts.size();
    std::vector<std::pair<float, float>> norms(n, { 0,0 });
    auto segNorm = [&](int i) -> std::pair<float, float> {
        float dx = pts[i+1].X - pts[i].X, dy = pts[i+1].Y - pts[i].Y;
        float len = std::sqrt(dx*dx + dy*dy);
        if (len < 0.001f) return {0,0};
        return {-dy/len, dx/len};
    };
    for (int i = 0; i < n; i++)
    {
        if (i == 0)        norms[i] = segNorm(0);
        else if (i == n-1) norms[i] = segNorm(n-2);
        else {
            auto a = segNorm(i-1), b = segNorm(i);
            float mx = (a.first+b.first)*0.5f, my = (a.second+b.second)*0.5f;
            float len = std::sqrt(mx*mx+my*my);
            if (len > 0.001f) { mx/=len; my/=len; }
            norms[i] = {mx,my};
        }
    }
    return norms;
}

// ---------------------------------------------------------------------------
void MapView::DrawAirways(Gdiplus::Graphics& g)
{
    if (!m_airwayDb || m_zoom < 7) return;

    const bool corridor = (m_zoom >= 9);
    const float NM_HALF = 5.0f * 1852.0f;
    float offPx = 0.0f;
    if (corridor) {
        float mpp = (float)MapMath::MetresPerPixel(m_lat, m_zoom);
        offPx = NM_HALF / mpp;
        if (offPx < 2.0f)  offPx = 2.0f;
        if (offPx > 30.0f) offPx = 30.0f;
    }

    Gdiplus::Pen edgePen(Gdiplus::Color(200, 0, 200, 180), 1.0f);
    Gdiplus::Pen clPen(Gdiplus::Color(140, 0, 180, 160), 1.0f);
    Gdiplus::REAL dash[2] = { 6.0f, 4.0f };
    clPen.SetDashPattern(dash, 2);
    Gdiplus::Pen        simplePen(Gdiplus::Color(180, 0, 210, 200), 1.5f);
    Gdiplus::Font       labelFont(L"Segoe UI", 7.0f, Gdiplus::FontStyleBold);
    Gdiplus::SolidBrush labelBr(Gdiplus::Color(220, 0, 230, 210));
    Gdiplus::SolidBrush bgBr(Gdiplus::Color(160, 15, 20, 32));

    double vLatMin, vLatMax, vLonMin, vLonMax;
    {
        double lat1, lon1, lat2, lon2;
        PixelToLatLon(0, 0, lat1, lon1);
        PixelToLatLon(m_winW, m_winH, lat2, lon2);
        vLatMin = lat2 - 0.5; vLatMax = lat1 + 0.5;
        vLonMin = lon1 - 0.5; vLonMax = lon2 + 0.5;
    }

    for (auto& aw : m_airwayDb->airways)
    {
        if (aw.points.size() < 2) continue;
        if (aw.latMax < vLatMin || aw.latMin > vLatMax ||
            aw.lonMax < vLonMin || aw.lonMin > vLonMax) continue;

        std::vector<Gdiplus::PointF> pts;
        pts.reserve(aw.points.size());
        for (auto& p : aw.points) {
            int px, py; LatLonToPixel(p.second, p.first, px, py);
            pts.push_back(Gdiplus::PointF((float)px, (float)py));
        }

        if (!corridor) {
            g.DrawLines(&simplePen, pts.data(), (INT)pts.size());
        } else {
            auto norms = PolylineNormals(pts);
            std::vector<Gdiplus::PointF> left(pts.size()), right(pts.size());
            for (int i = 0; i < (int)pts.size(); i++) {
                float nx = norms[i].first * offPx, ny = norms[i].second * offPx;
                left[i]  = { pts[i].X + nx, pts[i].Y + ny };
                right[i] = { pts[i].X - nx, pts[i].Y - ny };
            }
            g.DrawLines(&edgePen, left.data(),  (INT)left.size());
            g.DrawLines(&edgePen, right.data(), (INT)right.size());
            g.DrawLines(&clPen,   pts.data(),   (INT)pts.size());
        }

        if (m_zoom >= 8 && !aw.name.empty())
        {
            int mid = (int)pts.size() / 2;
            float lx = pts[mid].X, ly = pts[mid].Y;
            if (IsOnScreen((int)lx, (int)ly)) {
                wchar_t lbl[32];
                swprintf_s(lbl, L"%s  FL%03d-%d", aw.name.c_str(), aw.lowerFL, aw.upperFL);
                Gdiplus::RectF bb;
                g.MeasureString(lbl, -1, &labelFont, Gdiplus::PointF(0, 0), &bb);
                float fx = lx - bb.Width/2, fy = ly - bb.Height/2;
                g.FillRectangle(&bgBr, Gdiplus::RectF(fx-1, fy-1, bb.Width+2, bb.Height+2));
                g.DrawString(lbl, -1, &labelFont, Gdiplus::PointF(fx, fy), &labelBr);
            }
        }
    }
}

// ---------------------------------------------------------------------------
void MapView::DrawTerrain(Gdiplus::Graphics& g)
{
    if (!m_terrainSampler || m_zoom < 7) return;

    std::vector<ElevSample> samples;
    m_terrainSampler->GetSamples(samples);
    if (samples.empty()) return;

    double tilesAcross = (double)(1 << m_zoom);
    float cellW = (float)(GRID_DEG / 360.0 * tilesAcross * MapMath::TILE_PX) * 2.0f;
    float cellH = (float)(GRID_DEG / 360.0 * tilesAcross * MapMath::TILE_PX / cos(m_lat * MapMath::PI / 180.0)) * 2.0f;
    if (cellW < 1.0f) cellW = 1.0f;
    if (cellH < 1.0f) cellH = 1.0f;

    float acAltM = (float)m_aircraftAltFt * 0.3048f;

    for (auto& s : samples)
    {
        if (!s.ready) continue;
        int px, py; LatLonToPixel(s.lat, s.lon, px, py);
        if (!IsOnScreen(px, py, (int)cellW + 4)) continue;

        float clearanceM = acAltM - s.elevM;
        Gdiplus::Color col;
        if      (clearanceM <   0.0f) col = Gdiplus::Color(220, 255,   0,   0);
        else if (clearanceM <  30.0f) col = Gdiplus::Color(200, 255,  60,   0);
        else if (clearanceM <  61.0f) col = Gdiplus::Color(190, 255, 120,   0);
        else if (clearanceM < 107.0f) col = Gdiplus::Color(170, 255, 200,   0);
        else if (clearanceM < 152.0f) col = Gdiplus::Color(150, 220, 220,   0);
        else if (clearanceM < 213.0f) col = Gdiplus::Color(120, 160, 220,  20);
        else if (clearanceM < 305.0f) col = Gdiplus::Color( 90,  80, 200,  40);
        else continue;

        Gdiplus::SolidBrush br(col);
        int hw = (int)(cellW * 0.5f), hh = (int)(cellH * 0.5f);
        g.FillRectangle(&br, px - hw, py - hh, (int)cellW + 1, (int)cellH + 1);
    }
}

// ---------------------------------------------------------------------------
void MapView::DrawFlightPlan(Gdiplus::Graphics& g)
{
    if (!m_flightPlan || m_flightPlan->IsEmpty()) return;
    const auto& route = m_flightPlan->GetRoute();
    if (route.empty()) return;

    Gdiplus::Pen        routePen(Gdiplus::Color(220, 255, 0, 255), 2.0f);
    Gdiplus::SolidBrush wptBrush(Gdiplus::Color(255, 255, 0, 255));
    Gdiplus::SolidBrush bgBrush(Gdiplus::Color(180, 15, 20, 32));
    Gdiplus::Font       lblFont(L"Segoe UI", 7.5f, Gdiplus::FontStyleBold);
    Gdiplus::SolidBrush lblBrush(Gdiplus::Color(255, 255, 180, 255));

    std::vector<Gdiplus::PointF> pts;
    pts.reserve(route.size());
    for (auto& w : route) {
        int px, py; LatLonToPixel(w.lat, w.lon, px, py);
        pts.push_back(Gdiplus::PointF((float)px, (float)py));
    }

    if (pts.size() >= 2)
    {
        float mpp = (float)MapMath::MetresPerPixel(m_lat, m_zoom);
        float turnR = (m_zoom >= 10) ? (1852.0f / mpp) : 0.0f;
        if (turnR > 40.0f) turnR = 40.0f;
        Gdiplus::GraphicsPath path;
        path.StartFigure();
        for (int i = 0; i < (int)pts.size() - 1; i++)
        {
            float x0=pts[i].X, y0=pts[i].Y, x1=pts[i+1].X, y1=pts[i+1].Y;
            float dx=x1-x0, dy=y1-y0, len=std::sqrt(dx*dx+dy*dy);
            if (len < 0.001f) continue;
            float nx=dx/len, ny=dy/len;
            float sx=x0, sy=y0, ex=x1, ey=y1;
            if (i > 0 && turnR > 0 && len > turnR*2)            { sx=x0+nx*turnR; sy=y0+ny*turnR; }
            if (i < (int)pts.size()-2 && turnR > 0 && len > turnR*2) { ex=x1-nx*turnR; ey=y1-ny*turnR; }
            path.AddLine(sx, sy, ex, ey);
            if (i < (int)pts.size()-2 && turnR > 0) {
                float x2=pts[i+2].X, y2=pts[i+2].Y;
                float dx2=x2-x1, dy2=y2-y1, len2=std::sqrt(dx2*dx2+dy2*dy2);
                if (len2 > 0.001f) {
                    float nx2=dx2/len2, ny2=dy2/len2, r=turnR;
                    if (r > len*0.4f) r=len*0.4f;
                    if (r > len2*0.4f) r=len2*0.4f;
                    path.AddBezier(ex,ey,x1,y1,x1,y1,x1+nx2*r,y1+ny2*r);
                }
            }
        }
        g.DrawPath(&routePen, &path);
    }

    for (int i = 0; i < (int)pts.size(); i++)
    {
        int px=(int)pts[i].X, py=(int)pts[i].Y;
        if (!IsOnScreen(px, py, 20)) continue;
        g.FillEllipse(&wptBrush, px-4, py-4, 8, 8);
        if (!route[i].ident.empty()) {
            Gdiplus::RectF bb;
            g.MeasureString(route[i].ident.c_str(), -1, &lblFont, Gdiplus::PointF(0,0), &bb);
            float lx=(float)px+6, ly=(float)py-bb.Height/2;
            g.FillRectangle(&bgBrush, Gdiplus::RectF(lx-1,ly-1,bb.Width+2,bb.Height+2));
            g.DrawString(route[i].ident.c_str(), -1, &lblFont, Gdiplus::PointF(lx,ly), &lblBrush);
        }
    }
}
