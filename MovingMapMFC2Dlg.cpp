#include "pch.h"
#include "framework.h"
#include "MovingMapMFC2.h"
#include "MovingMapMFC2Dlg.h"
#include "afxdialogex.h"
#include <thread>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// ---------------------------------------------------------------------------
static constexpr double LAT_MIN = 48.5;
static constexpr double LAT_MAX = 62.0;
static constexpr double LON_MIN = -11.0;
static constexpr double LON_MAX =   3.0;

// ---------------------------------------------------------------------------
class CAboutDlg : public CDialogEx
{
public:
    CAboutDlg() : CDialogEx(IDD_ABOUTBOX) {}
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_ABOUTBOX };
#endif
protected:
    DECLARE_MESSAGE_MAP()
};
BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()

// ---------------------------------------------------------------------------
CMovingMapMFC2Dlg::CMovingMapMFC2Dlg(CWnd* pParent)
    : CDialogEx(IDD_MOVINGMAPMFC2_DIALOG, pParent)
    , m_terrainToolbar(this)
    , m_fpToolbar(this)
{
    m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

void CMovingMapMFC2Dlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CMovingMapMFC2Dlg, CDialogEx)
    ON_WM_SYSCOMMAND()
    ON_WM_PAINT()
    ON_WM_QUERYDRAGICON()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_BN_CLICKED(IDC_BTN_LAYER,      &CMovingMapMFC2Dlg::OnBnClickedBtnLayer)
    ON_BN_CLICKED(IDC_BTN_AIRPORTS,   &CMovingMapMFC2Dlg::OnBnClickedBtnAirports)
    ON_BN_CLICKED(IDC_BTN_VORDME,     &CMovingMapMFC2Dlg::OnBnClickedBtnVordme)
    ON_BN_CLICKED(IDC_BTN_NDB,        &CMovingMapMFC2Dlg::OnBnClickedBtnNdb)
    ON_BN_CLICKED(IDC_BTN_AIRSPACE,   &CMovingMapMFC2Dlg::OnBnClickedBtnAirspace)
    ON_BN_CLICKED(IDC_BTN_FLIGHTPLAN, &CMovingMapMFC2Dlg::OnBnClickedBtnFlightplan)
    ON_BN_CLICKED(IDC_BTN_TERRAIN,    &CMovingMapMFC2Dlg::OnBnClickedBtnTerrain)
    ON_MESSAGE(WM_ALTITUDE_CHANGED,   &CMovingMapMFC2Dlg::OnAltitudeChanged)
    ON_MESSAGE(WM_FLIGHTPLAN_CHANGED, &CMovingMapMFC2Dlg::OnFlightPlanChanged)
END_MESSAGE_MAP()

// ---------------------------------------------------------------------------
BOOL CMovingMapMFC2Dlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
    ASSERT(IDM_ABOUTBOX < 0xF000);
    CMenu* pSysMenu = GetSystemMenu(FALSE);
    if (pSysMenu)
    {
        CString strAbout; strAbout.LoadString(IDS_ABOUTBOX);
        if (!strAbout.IsEmpty())
        {
            pSysMenu->AppendMenu(MF_SEPARATOR);
            pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAbout);
        }
    }
    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);
    SetWindowTextW(L"UK Moving Map");

    // Hide MFC buttons
    if (CWnd* p = GetDlgItem(IDOK))              p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDCANCEL))           p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDC_BTN_LAYER))      p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDC_BTN_AIRPORTS))   p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDC_BTN_VORDME))     p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDC_BTN_NDB))        p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDC_BTN_AIRSPACE))   p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDC_BTN_FLIGHTPLAN)) p->ShowWindow(SW_HIDE);
    if (CWnd* p = GetDlgItem(IDC_BTN_TERRAIN))    p->ShowWindow(SW_HIDE);

    // Create MapView
    CRect r; GetClientRect(&r);
    m_mapView.Create(this, r);

    // Load aviation data
    static const std::wstring dataDir =
        L"C:\\$imProjects\\MovingMapMFC2\\x64\\Debug";
    m_avDb.LoadAll(dataDir);
    m_airspaceDb.LoadAllGeoJSON(dataDir + L"\\airspace");
    m_airwayDb.LoadGeoJSON(dataDir + L"\\airways.geojson");
    int terrainPts = m_terrain.LoadCache(dataDir + L"\\WalesOxford_Terrain.bin");
    m_mapView.SetAviationDb(&m_avDb);
    m_mapView.SetAirspaceDb(&m_airspaceDb);
    m_mapView.SetAirwayDb(&m_airwayDb);
    m_mapView.SetTerrainSampler(&m_terrain);

    wchar_t dbg[200];
    swprintf_s(dbg,
        L"Aviation: %d navaids, %d airports, %d airspaces, %d airways, %d terrain pts\n",
        (int)m_avDb.navaids.size(), (int)m_avDb.airports.size(),
        (int)m_airspaceDb.airspaces.size(),
        (int)m_airwayDb.airways.size(),
        terrainPts);
    OutputDebugStringW(dbg);

    int procAirports = m_procDb.Load(dataDir + L"\\procedures.json");
    m_fpToolbar.SetProcedureDb(&m_procDb);
    wchar_t dbgFp[64];
    swprintf_s(dbgFp, L"Procedures: %d airports\n", procAirports);
    OutputDebugStringW(dbgFp);

    // Preload all tile layers then wait for drain to complete before
    // the window becomes visible -- app starts fully loaded
    TileCache& cache = m_mapView.GetCache();
    cache.Preload(MapLayer::Street,    7, 11, LAT_MIN, LAT_MAX, LON_MIN, LON_MAX);
    cache.Preload(MapLayer::Street,   12, 15, 51.0, 53.5, -5.5, -1.0);
    cache.Preload(MapLayer::Satellite, 7, 11, LAT_MIN, LAT_MAX, LON_MIN, LON_MAX);
    cache.Preload(MapLayer::Aero,      7, 10, LAT_MIN, LAT_MAX, LON_MIN, LON_MAX);

    wchar_t dbg2[64];
    swprintf_s(dbg2, L"Preload queued %d tiles -- waiting for drain...\n", cache.Size());
    OutputDebugStringW(dbg2);

    cache.WaitForDrain();

    swprintf_s(dbg2, L"Drain complete -- %d tiles ready\n", cache.ReadyCount());
    OutputDebugStringW(dbg2);

    return FALSE;
}

// ---------------------------------------------------------------------------
void CMovingMapMFC2Dlg::LayoutMapView()
{
    if (!m_mapView.GetSafeHwnd()) return;
    CRect r; GetClientRect(&r);
    m_mapView.MoveWindow(&r);
}

void CMovingMapMFC2Dlg::OnSize(UINT type, int cx, int cy)
{
    CDialogEx::OnSize(type, cx, cy);
    LayoutMapView();
}

void CMovingMapMFC2Dlg::OnGetMinMaxInfo(MINMAXINFO* pMMI)
{
    pMMI->ptMinTrackSize = { 600, 400 };
    CDialogEx::OnGetMinMaxInfo(pMMI);
}

// ---------------------------------------------------------------------------
void CMovingMapMFC2Dlg::OnSysCommand(UINT nID, LPARAM lParam)
{
    if ((nID & 0xFFF0) == IDM_ABOUTBOX)
        CAboutDlg().DoModal();
    else
        CDialogEx::OnSysCommand(nID, lParam);
}

void CMovingMapMFC2Dlg::OnPaint()
{
    if (IsIconic())
    {
        CPaintDC dc(this);
        SendMessage(WM_ICONERASEBKGND,
            reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);
        int x = (GetSystemMetrics(SM_CXICON) + 1) / 2;
        int y = (GetSystemMetrics(SM_CYICON) + 1) / 2;
        dc.DrawIcon(x, y, m_hIcon);
    }
    else
        CDialogEx::OnPaint();
}

HCURSOR CMovingMapMFC2Dlg::OnQueryDragIcon()
{
    return static_cast<HCURSOR>(m_hIcon);
}

// ---------------------------------------------------------------------------
void CMovingMapMFC2Dlg::OnBnClickedBtnLayer()
{
    MapLayer next =
        (m_mapView.GetLayer() == MapLayer::Street)    ? MapLayer::Satellite :
        (m_mapView.GetLayer() == MapLayer::Satellite) ? MapLayer::Aero :
        MapLayer::Street;
    m_mapView.SetLayer(next);
    const wchar_t* lbl =
        (next == MapLayer::Satellite) ? L"Sat" :
        (next == MapLayer::Aero)      ? L"Aero" : L"Map";
    SetDlgItemTextW(IDC_BTN_LAYER, lbl);
}

void CMovingMapMFC2Dlg::OnBnClickedBtnAirports()   { m_mapView.ToggleOverlay(MapView::OVL_AIRPORTS); }
void CMovingMapMFC2Dlg::OnBnClickedBtnVordme()     { m_mapView.ToggleOverlay(MapView::OVL_VORS);     }
void CMovingMapMFC2Dlg::OnBnClickedBtnNdb()        { m_mapView.ToggleOverlay(MapView::OVL_NDBS);     }
void CMovingMapMFC2Dlg::OnBnClickedBtnAirspace()   { m_mapView.ToggleOverlay(MapView::OVL_AIRSPACE); }
void CMovingMapMFC2Dlg::OnBnClickedBtnFlightplan() { /* handled via GDI+ overlay */ }
void CMovingMapMFC2Dlg::OnBnClickedBtnTerrain()    { /* handled via GDI+ overlay */ }

// ---------------------------------------------------------------------------
LRESULT CMovingMapMFC2Dlg::OnAltitudeChanged(WPARAM wParam, LPARAM)
{
    if ((int)wParam == -1)
    {
        bool terrainOn = m_mapView.OverlayOn(MapView::OVL_TERRAIN);
        if (terrainOn)
        {
            if (!m_terrainToolbar.GetSafeHwnd())
            {
                m_terrainToolbar.CreateToolbar();
                m_mapView.SetAircraftAlt(m_terrainToolbar.GetAltitudeFt());
            }
            else
                m_terrainToolbar.ShowWindow(SW_SHOW);
        }
        else
        {
            if (m_terrainToolbar.GetSafeHwnd())
                m_terrainToolbar.ShowWindow(SW_HIDE);
        }
        return 0;
    }
    m_mapView.SetAircraftAlt((int)wParam);
    return 0;
}

LRESULT CMovingMapMFC2Dlg::OnFlightPlanChanged(WPARAM wParam, LPARAM)
{
    if ((int)wParam == -1)
    {
        bool fpOn = m_mapView.OverlayOn(MapView::OVL_FLIGHTPLAN);
        if (fpOn)
        {
            if (!m_fpToolbar.GetSafeHwnd())
                m_fpToolbar.CreateToolbar();
            else
                m_fpToolbar.ShowWindow(SW_SHOW);
        }
        else
        {
            if (m_fpToolbar.GetSafeHwnd())
                m_fpToolbar.ShowWindow(SW_HIDE);
        }
        return 0;
    }
    m_mapView.SetFlightPlan(&m_fpToolbar.GetPlan());
    m_mapView.Invalidate(FALSE);
    return 0;
}
