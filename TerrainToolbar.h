#pragma once
#include <afxwin.h>
#include <afxcmn.h>
#include "DynamicDlg.h"

#define WM_ALTITUDE_CHANGED (WM_USER + 6)

class TerrainToolbar : public DynamicDlg
{
    DECLARE_DYNAMIC(TerrainToolbar)

public:
    explicit TerrainToolbar(CWnd* pParent = nullptr);
    virtual ~TerrainToolbar() {}

    int  GetAltitudeFt() const { return m_altFt; }
    bool IsEnabled()     const { return m_enabled; }

    BOOL CreateToolbar();   // replaces CreateDynamic for this class

protected:
    virtual void InitControls() override;

    afx_msg void OnHScroll(UINT code, UINT pos, CScrollBar* pBar);
    afx_msg void OnToggle();
    afx_msg void OnDestroy();

    DECLARE_MESSAGE_MAP()

private:
    void UpdateLabel();

    CSliderCtrl m_slider;
    CStatic     m_altLabel;
    CStatic     m_warnLabel;
    CButton     m_toggleBtn;

    int  m_altFt   = 2000;
    bool m_enabled = true;

    enum {
        IDC_TT_SLIDER   = 1200,
        IDC_TT_ALTLABEL = 1201,
        IDC_TT_WARN     = 1202,
        IDC_TT_TOGGLE   = 1203
    };
};
