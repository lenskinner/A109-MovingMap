// ---------------------------------------------------------------------------
// ADD TO BOTTOM OF MapView.cpp  (before the last closing brace if any)
// Also add  #include "Airways.h"  at the top of MapView.cpp
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
void MapView::DrawAirways(Gdiplus::Graphics& g)
{
    if (!m_airwayDb || m_zoom < 7) return;

    // Cyan-ish colour for lower airways -- distinct from airspace blue
    Gdiplus::Pen  linePen(Gdiplus::Color(180, 0, 210, 200), 1.5f);
    Gdiplus::Font labelFont(L"Segoe UI", 7.0f, Gdiplus::FontStyleBold);
    Gdiplus::SolidBrush labelBr(Gdiplus::Color(220, 0, 230, 210));
    Gdiplus::SolidBrush bgBr   (Gdiplus::Color(160, 15, 20, 32));

    for (auto& aw : m_airwayDb->airways)
    {
        if (aw.points.size() < 2) continue;

        // Build pixel points, check any on screen
        std::vector<Gdiplus::Point> pts;
        pts.reserve(aw.points.size());
        bool anyOn = false;
        for (auto& p : aw.points) {
            int px, py;
            LatLonToPixel(p.second, p.first, px, py);   // p = {lon, lat}
            pts.push_back(Gdiplus::Point(px, py));
            if (IsOnScreen(px, py, 60)) anyOn = true;
        }
        if (!anyOn) continue;

        // Draw line segments
        g.DrawLines(&linePen, pts.data(), (INT)pts.size());

        // Label at midpoint of the polyline -- only at zoom >= 8
        if (m_zoom >= 8 && !aw.name.empty())
        {
            int mid = (int)pts.size() / 2;
            int lx  = pts[mid].X;
            int ly  = pts[mid].Y;
            if (IsOnScreen(lx, ly))
            {
                Gdiplus::RectF bb;
                g.MeasureString(aw.name.c_str(), -1, &labelFont,
                                Gdiplus::PointF(0, 0), &bb);
                float fx = (float)lx - bb.Width  / 2;
                float fy = (float)ly - bb.Height / 2;
                g.FillRectangle(&bgBr, Gdiplus::RectF(fx-1, fy-1,
                                                       bb.Width+2, bb.Height+2));
                g.DrawString(aw.name.c_str(), -1, &labelFont,
                             Gdiplus::PointF(fx, fy), &labelBr);
            }
        }
    }
}
