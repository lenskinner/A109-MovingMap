#pragma once
#include "DynamicDlg.h"
#include "ProcedureDb.h"
#include "FlightPlan.h"
#include <afxcmn.h>

#define WM_FLIGHTPLAN_CHANGED (WM_USER + 7)

class FlightPlanToolbar : public DynamicDlg
{
    DECLARE_DYNAMIC(FlightPlanToolbar)

public:
    explicit FlightPlanToolbar(CWnd* pParent = nullptr);
    virtual ~FlightPlanToolbar() {}

    BOOL CreateToolbar();
    void SetProcedureDb(const ProcedureDb* db) { m_procDb = db; }
    const FlightPlan& GetPlan() const { return m_plan; }
    void ClearPlan();

protected:
    virtual void InitControls() override;
    afx_msg void OnBnClickedSetDep();
    afx_msg void OnBnClickedSetArr();
    afx_msg void OnBnClickedClear();
    afx_msg void OnDepIcaoChange();
    afx_msg void OnArrIcaoChange();
    afx_msg void OnSidSelChange();
    afx_msg void OnStarSelChange();
    afx_msg void OnApprSelChange();
    afx_msg void OnRwySelChange();
    DECLARE_MESSAGE_MAP()

private:
    void PopulateSids();
    void PopulateStars();
    void PopulateApproaches();
    void PopulateRunways(CComboBox& combo, bool departure);
    void UpdateWptList();
    void NotifyParent();

    const ProcedureDb* m_procDb = nullptr;
    FlightPlan         m_plan;

    CEdit     m_depIcaoEdit;
    CEdit     m_arrIcaoEdit;
    CComboBox m_depRwyCombo;
    CComboBox m_sidCombo;
    CComboBox m_arrRwyCombo;
    CComboBox m_starCombo;
    CComboBox m_apprCombo;
    CButton   m_setDepBtn;
    CButton   m_setArrBtn;
    CButton   m_clearBtn;
    CListBox  m_wptList;

    enum {
        IDC_FP_DEP_ICAO  = 1300,
        IDC_FP_ARR_ICAO  = 1301,
        IDC_FP_DEP_RWY   = 1302,
        IDC_FP_SID       = 1303,
        IDC_FP_ARR_RWY   = 1304,
        IDC_FP_STAR      = 1305,
        IDC_FP_APPR      = 1306,
        IDC_FP_SET_DEP   = 1307,
        IDC_FP_SET_ARR   = 1308,
        IDC_FP_CLEAR     = 1309,
        IDC_FP_WPTLIST   = 1310,
    };
};
