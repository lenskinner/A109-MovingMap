#pragma once
#include <afxwin.h>
#include <afxcmn.h>

class DynamicDlg : public CWnd
{
    DECLARE_DYNAMIC(DynamicDlg)
public:
    DynamicDlg(CWnd* pParent = nullptr) : m_pParent(pParent) {}
    virtual ~DynamicDlg() {}

    BOOL CreateDynamic(int w = 500, int h = 660, const wchar_t* title = L"")
    {
        LPCTSTR cls = AfxRegisterWndClass(
            CS_HREDRAW | CS_VREDRAW,
            LoadCursor(nullptr, IDC_ARROW),
            (HBRUSH)(COLOR_3DFACE + 1),
            nullptr);

        BOOL ok = CreateEx(
            WS_EX_TOOLWINDOW, cls, title,
            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
            100, 100, w, h,
            m_pParent ? m_pParent->GetSafeHwnd() : nullptr,
            nullptr);

        if (ok) InitControls();
        return ok;
    }

    virtual void InitControls() {}

protected:
    afx_msg void OnDestroy() { CWnd::OnDestroy(); }

    // Route WM_COMMAND from child controls to message map
    virtual BOOL OnCommand(WPARAM wParam, LPARAM lParam) override
    {
        if (CWnd::OnCommand(wParam, lParam))
            return TRUE;
        return FALSE;
    }

    CWnd* m_pParent;
    DECLARE_MESSAGE_MAP()
};