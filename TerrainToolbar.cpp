#include "pch.h"
#include "framework.h"
#include "TerrainToolbar.h"
#include <sstream>

IMPLEMENT_DYNAMIC(TerrainToolbar, DynamicDlg)

BEGIN_MESSAGE_MAP(TerrainToolbar, DynamicDlg)
    ON_WM_HSCROLL()
    ON_BN_CLICKED(IDC_TT_TOGGLE, &TerrainToolbar::OnToggle)
    ON_WM_DESTROY()
END_MESSAGE_MAP()

TerrainToolbar::TerrainToolbar(CWnd* pParent)
    : DynamicDlg(pParent)
{}

BOOL TerrainToolbar::CreateToolbar()
{
    return CreateDynamic(320, 145, L"Terrain / TAWS");
}

void TerrainToolbar::InitControls()
{
    CFont* fnt = GetFont();
    const int pad = 8, W = 302;

    CStatic* lbl = new CStatic();
    lbl->Create(L"Aircraft Altitude (ft AMSL):",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad, pad, W, pad + 16), this, 0);
    lbl->SetFont(fnt);

    m_altLabel.Create(L"2000 ft",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        CRect(pad, pad + 18, W, pad + 38), this, IDC_TT_ALTLABEL);
    CFont* bigFont = new CFont();
    bigFont->CreateFont(18, 0, 0, 0, FW_BOLD, 0, 0, 0,
        DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI");
    m_altLabel.SetFont(bigFont);

    m_slider.Create(WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_AUTOTICKS,
        CRect(pad, pad + 44, W, pad + 68), this, IDC_TT_SLIDER);
    m_slider.SetRange(0, 500);
    m_slider.SetPos(m_altFt / 10);
    m_slider.SetTicFreq(50);
    m_slider.SetFont(fnt);

    m_warnLabel.Create(L"TAWS: ON",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        CRect(pad, pad + 74, 190, pad + 90), this, IDC_TT_WARN);
    m_warnLabel.SetFont(fnt);

    m_toggleBtn.Create(L"Disable",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        CRect(198, pad + 72, W, pad + 92), this, IDC_TT_TOGGLE);
    m_toggleBtn.SetFont(fnt);
}

void TerrainToolbar::UpdateLabel()
{
    std::wostringstream oss;
    oss << m_altFt << L" ft";
    if (m_altLabel.GetSafeHwnd()) m_altLabel.SetWindowText(oss.str().c_str());
    if (m_warnLabel.GetSafeHwnd())
        m_warnLabel.SetWindowText(m_enabled ? L"TAWS: ON" : L"TAWS: OFF");
    if (m_toggleBtn.GetSafeHwnd())
        m_toggleBtn.SetWindowText(m_enabled ? L"Disable" : L"Enable");
}

void TerrainToolbar::OnHScroll(UINT, UINT, CScrollBar* pBar)
{
    if (pBar && pBar->GetSafeHwnd() == m_slider.GetSafeHwnd())
    {
        m_altFt = m_slider.GetPos() * 10;
        wchar_t dbg[64];
        swprintf_s(dbg, L"OnHScroll altFt=%d\n", m_altFt);
        OutputDebugStringW(dbg);
        UpdateLabel();
        if (m_pParent)
            m_pParent->PostMessage(WM_ALTITUDE_CHANGED, (WPARAM)m_altFt, 0);
    }
}

void TerrainToolbar::OnToggle()
{
    m_enabled = !m_enabled;
    UpdateLabel();
    if (GetParent())
        GetParent()->PostMessage(WM_ALTITUDE_CHANGED, (WPARAM)m_altFt, 0);
}

void TerrainToolbar::OnDestroy()
{
    DynamicDlg::OnDestroy();
}
