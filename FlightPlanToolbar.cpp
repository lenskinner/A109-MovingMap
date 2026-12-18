#include "pch.h"
#include "framework.h"
#include "FlightPlanToolbar.h"
#include <set>

IMPLEMENT_DYNAMIC(FlightPlanToolbar, DynamicDlg)

BEGIN_MESSAGE_MAP(FlightPlanToolbar, DynamicDlg)
    ON_BN_CLICKED(IDC_FP_SET_DEP, &FlightPlanToolbar::OnBnClickedSetDep)
    ON_BN_CLICKED(IDC_FP_SET_ARR, &FlightPlanToolbar::OnBnClickedSetArr)
    ON_BN_CLICKED(IDC_FP_CLEAR, &FlightPlanToolbar::OnBnClickedClear)
    ON_CBN_SELCHANGE(IDC_FP_SID, &FlightPlanToolbar::OnSidSelChange)
    ON_CBN_SELCHANGE(IDC_FP_STAR, &FlightPlanToolbar::OnStarSelChange)
    ON_CBN_SELCHANGE(IDC_FP_APPR, &FlightPlanToolbar::OnApprSelChange)
    ON_CBN_SELCHANGE(IDC_FP_DEP_RWY, &FlightPlanToolbar::OnRwySelChange)
    ON_CBN_SELCHANGE(IDC_FP_ARR_RWY, &FlightPlanToolbar::OnRwySelChange)
END_MESSAGE_MAP()

FlightPlanToolbar::FlightPlanToolbar(CWnd* pParent)
    : DynamicDlg(pParent)
{
}

BOOL FlightPlanToolbar::CreateToolbar()
{
    return CreateDynamic(420, 380, L"Flight Plan");
}

// ---------------------------------------------------------------------------
// Helper -- get selected text from a CBS_DROPDOWNLIST combo
// ---------------------------------------------------------------------------
static std::wstring ComboText(CComboBox& combo)
{
    int sel = combo.GetCurSel();
    if (sel < 0) return {};
    CString s;
    combo.GetLBText(sel, s);
    return std::wstring((LPCWSTR)s);
}

void FlightPlanToolbar::InitControls()
{
    CFont* fnt = GetFont();
    const int pad = 8, W = 404;
    int y = pad;

    // --- Departure row ---
    CStatic* lbl = new CStatic();
    lbl->Create(L"DEPARTURE", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad, y, 120, y + 14), this, 0);
    lbl->SetFont(fnt); y += 16;

    m_depIcaoEdit.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | ES_UPPERCASE,
        CRect(pad, y, pad + 60, y + 20), this, IDC_FP_DEP_ICAO);
    m_depIcaoEdit.SetFont(fnt);
    m_depIcaoEdit.SetLimitText(4);

    m_setDepBtn.Create(L"Set", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        CRect(pad + 64, y, pad + 104, y + 20), this, IDC_FP_SET_DEP);
    m_setDepBtn.SetFont(fnt);

    CStatic* rl1 = new CStatic();
    rl1->Create(L"Rwy:", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad + 108, y + 3, pad + 136, y + 16), this, 0);
    rl1->SetFont(fnt);

    m_depRwyCombo.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
        CRect(pad + 138, y, pad + 210, y + 120), this, IDC_FP_DEP_RWY);
    m_depRwyCombo.SetFont(fnt);

    CStatic* sl = new CStatic();
    sl->Create(L"SID:", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad + 214, y + 3, pad + 238, y + 16), this, 0);
    sl->SetFont(fnt);

    m_sidCombo.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
        CRect(pad + 240, y, W, y + 200), this, IDC_FP_SID);
    m_sidCombo.SetFont(fnt);
    y += 28;

    // --- Arrival row ---
    CStatic* lbl2 = new CStatic();
    lbl2->Create(L"ARRIVAL", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad, y, 120, y + 14), this, 0);
    lbl2->SetFont(fnt); y += 16;

    m_arrIcaoEdit.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | ES_UPPERCASE,
        CRect(pad, y, pad + 60, y + 20), this, IDC_FP_ARR_ICAO);
    m_arrIcaoEdit.SetFont(fnt);
    m_arrIcaoEdit.SetLimitText(4);

    m_setArrBtn.Create(L"Set", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        CRect(pad + 64, y, pad + 104, y + 20), this, IDC_FP_SET_ARR);
    m_setArrBtn.SetFont(fnt);

    CStatic* rl2 = new CStatic();
    rl2->Create(L"Rwy:", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad + 108, y + 3, pad + 136, y + 16), this, 0);
    rl2->SetFont(fnt);

    m_arrRwyCombo.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
        CRect(pad + 138, y, pad + 210, y + 120), this, IDC_FP_ARR_RWY);
    m_arrRwyCombo.SetFont(fnt);

    CStatic* stl = new CStatic();
    stl->Create(L"STAR:", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad + 214, y + 3, pad + 240, y + 16), this, 0);
    stl->SetFont(fnt);

    m_starCombo.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
        CRect(pad + 242, y, W, y + 200), this, IDC_FP_STAR);
    m_starCombo.SetFont(fnt);
    y += 28;

    // --- Approach row ---
    CStatic* al = new CStatic();
    al->Create(L"Approach:", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad, y + 3, pad + 70, y + 16), this, 0);
    al->SetFont(fnt);

    m_apprCombo.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | CBS_DROPDOWNLIST | WS_VSCROLL,
        CRect(pad + 72, y, W, y + 200), this, IDC_FP_APPR);
    m_apprCombo.SetFont(fnt);
    y += 28;

    // --- Waypoint list ---
    CStatic* wl = new CStatic();
    wl->Create(L"Route:", WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad, y, 80, y + 14), this, 0);
    wl->SetFont(fnt); y += 16;

    m_wptList.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOSEL,
        CRect(pad, y, W, y + 120), this, IDC_FP_WPTLIST);
    m_wptList.SetFont(fnt);
    y += 126;

    // --- Clear button ---
    m_clearBtn.Create(L"Clear Plan", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        CRect(pad, y, pad + 90, y + 22), this, IDC_FP_CLEAR);
    m_clearBtn.SetFont(fnt);
}

// ---------------------------------------------------------------------------
void FlightPlanToolbar::PopulateRunways(CComboBox& combo, bool departure)
{
    combo.ResetContent();
    if (!m_procDb) return;

    CString icaoStr;
    if (departure) m_depIcaoEdit.GetWindowText(icaoStr);
    else           m_arrIcaoEdit.GetWindowText(icaoStr);

    std::wstring icao((LPCWSTR)icaoStr);
    const AirportProcs* ap = m_procDb->GetAirport(icao);
    if (!ap) return;

    std::set<std::wstring> rwys;
    auto& procs = departure ? ap->sids : ap->stars;
    for (auto& [name, legs] : procs)
        for (auto& [rwy, wpts] : legs.runways)
            if (!rwy.empty() && rwy != L"ALL")
                rwys.insert(rwy);

    if (rwys.empty() || !departure)
        for (auto& [name, legs] : ap->appch)
            for (auto& [rwy, wpts] : legs.runways)
                if (!rwy.empty() && rwy != L"ALL")
                    rwys.insert(rwy);

    for (auto& r : rwys)
        combo.AddString(r.c_str());

    if (combo.GetCount() > 0) combo.SetCurSel(0);
}

void FlightPlanToolbar::PopulateSids()
{
    m_sidCombo.ResetContent();
    if (!m_procDb) return;

    CString icaoStr; m_depIcaoEdit.GetWindowText(icaoStr);
    std::wstring icao((LPCWSTR)icaoStr);
    const AirportProcs* ap = m_procDb->GetAirport(icao);
    if (!ap) return;

    std::wstring rwy = ComboText(m_depRwyCombo);

    m_sidCombo.AddString(L"(none)");
    for (auto& [name, legs] : ap->sids)
        if (rwy.empty() || legs.runways.count(rwy) || legs.runways.count(L"ALL"))
            m_sidCombo.AddString(name.c_str());
    m_sidCombo.SetCurSel(0);
}

void FlightPlanToolbar::PopulateStars()
{
    m_starCombo.ResetContent();
    if (!m_procDb) return;

    CString icaoStr; m_arrIcaoEdit.GetWindowText(icaoStr);
    std::wstring icao((LPCWSTR)icaoStr);
    const AirportProcs* ap = m_procDb->GetAirport(icao);
    if (!ap) return;

    std::wstring rwy = ComboText(m_arrRwyCombo);

    m_starCombo.AddString(L"(none)");
    for (auto& [name, legs] : ap->stars)
        if (rwy.empty() || legs.runways.count(rwy) || legs.runways.count(L"ALL"))
            m_starCombo.AddString(name.c_str());
    m_starCombo.SetCurSel(0);
}

void FlightPlanToolbar::PopulateApproaches()
{
    m_apprCombo.ResetContent();
    if (!m_procDb) return;

    CString icaoStr; m_arrIcaoEdit.GetWindowText(icaoStr);
    std::wstring icao((LPCWSTR)icaoStr);
    const AirportProcs* ap = m_procDb->GetAirport(icao);
    if (!ap) return;

    std::wstring rwy = ComboText(m_arrRwyCombo);

    m_apprCombo.AddString(L"(none)");
    for (auto& [name, legs] : ap->appch)
        if (rwy.empty() || legs.runways.count(rwy) || legs.runways.count(L"ALL"))
            m_apprCombo.AddString(name.c_str());
    m_apprCombo.SetCurSel(0);
}

// ---------------------------------------------------------------------------
void FlightPlanToolbar::OnBnClickedSetDep()
{
    CString icaoStr;
    m_depIcaoEdit.GetWindowText(icaoStr);
    std::wstring icao((LPCWSTR)icaoStr);
    const AirportProcs* ap = m_procDb ? m_procDb->GetAirport(icao) : nullptr;

    wchar_t dbg[128];
    swprintf_s(dbg, L"SetDep: icao='%s' ap=%s sids=%d appch=%d\n",
        icao.c_str(), ap ? L"found" : L"null",
        ap ? (int)ap->sids.size() : -1,
        ap ? (int)ap->appch.size() : -1);
    OutputDebugStringW(dbg);

    PopulateRunways(m_depRwyCombo, true);
    PopulateSids();

    std::wstring rwy = ComboText(m_depRwyCombo);
    swprintf_s(dbg, L"After populate: rwy='%s' sid count=%d\n",
        rwy.c_str(), m_sidCombo.GetCount());
    OutputDebugStringW(dbg);
}

void FlightPlanToolbar::OnBnClickedSetArr()
{
    PopulateRunways(m_arrRwyCombo, false);
    PopulateStars();
    PopulateApproaches();
}

void FlightPlanToolbar::OnRwySelChange()
{
    if (GetFocus() == (CWnd*)&m_depRwyCombo) PopulateSids();
    else { PopulateStars(); PopulateApproaches(); }
}

void FlightPlanToolbar::OnSidSelChange()
{
    CString icaoStr; m_depIcaoEdit.GetWindowText(icaoStr);
    std::wstring icao((LPCWSTR)icaoStr);
    std::wstring rwy = ComboText(m_depRwyCombo);
    std::wstring sid = ComboText(m_sidCombo);

    const AirportProcs* ap = m_procDb ? m_procDb->GetAirport(icao) : nullptr;
    if (sid == L"(none)") sid.clear();
    m_plan.SetDeparture(icao, rwy, sid, ap);
    UpdateWptList();
    NotifyParent();
}

void FlightPlanToolbar::OnStarSelChange()
{
    CString icaoStr; m_arrIcaoEdit.GetWindowText(icaoStr);
    std::wstring icao((LPCWSTR)icaoStr);
    std::wstring rwy = ComboText(m_arrRwyCombo);
    std::wstring star = ComboText(m_starCombo);
    std::wstring appr = ComboText(m_apprCombo);

    const AirportProcs* ap = m_procDb ? m_procDb->GetAirport(icao) : nullptr;
    if (star == L"(none)") star.clear();
    if (appr == L"(none)") appr.clear();
    m_plan.SetArrival(icao, rwy, star, appr, ap);
    UpdateWptList();
    NotifyParent();
}

void FlightPlanToolbar::OnApprSelChange()
{
    OnStarSelChange();
}

void FlightPlanToolbar::OnBnClickedClear()
{
    m_plan.Clear();
    m_depIcaoEdit.SetWindowText(L"");
    m_arrIcaoEdit.SetWindowText(L"");
    m_depRwyCombo.ResetContent();
    m_sidCombo.ResetContent();
    m_arrRwyCombo.ResetContent();
    m_starCombo.ResetContent();
    m_apprCombo.ResetContent();
    m_wptList.ResetContent();
    NotifyParent();
}

void FlightPlanToolbar::ClearPlan()
{
    OnBnClickedClear();
}

void FlightPlanToolbar::UpdateWptList()
{
    m_wptList.ResetContent();
    for (auto& w : m_plan.GetRoute())
        m_wptList.AddString(w.ident.c_str());
}

void FlightPlanToolbar::NotifyParent()
{
    if (m_pParent)
        m_pParent->PostMessage(WM_FLIGHTPLAN_CHANGED, 0, 0);
}