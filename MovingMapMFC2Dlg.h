#pragma once
#include "MapView.h"
#include "AviationData.h"
#include "Airspace.h"
#include "Airways.h"
#include "TerrainSampler.h"
#include "TerrainToolbar.h"
#include "ProcedureDb.h"
#include "FlightPlanToolbar.h"

class CMovingMapMFC2Dlg : public CDialogEx
{
public:
    CMovingMapMFC2Dlg(CWnd* pParent = nullptr);
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MOVINGMAPMFC2_DIALOG };
#endif
protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
    afx_msg void OnPaint();
    afx_msg HCURSOR OnQueryDragIcon();
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* pMMI);
    afx_msg void OnBnClickedBtnLayer();
    afx_msg void OnBnClickedBtnAirports();
    afx_msg void OnBnClickedBtnVordme();
    afx_msg void OnBnClickedBtnNdb();
    afx_msg void OnBnClickedBtnAirspace();
    afx_msg void OnBnClickedBtnFlightplan();
    afx_msg void OnBnClickedBtnTerrain();
    afx_msg LRESULT OnAltitudeChanged(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnFlightPlanChanged(WPARAM wParam, LPARAM lParam);
    DECLARE_MESSAGE_MAP()
private:
    void LayoutMapView();
    HICON             m_hIcon;
    MapView           m_mapView;
    AviationDb        m_avDb;
    AirspaceDb        m_airspaceDb;
    AirwayDb          m_airwayDb;
    TerrainSampler    m_terrain;
    TerrainToolbar    m_terrainToolbar;
    ProcedureDb       m_procDb;
    FlightPlanToolbar m_fpToolbar;
};
