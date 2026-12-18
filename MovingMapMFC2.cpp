// MovingMapMFC2.cpp : Defines the class behaviors for the application.

#include "pch.h"
#include "framework.h"
#include "MovingMapMFC2.h"
#include "MovingMapMFC2Dlg.h"
#include <gdiplus.h>

#pragma comment(lib, "gdiplus.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CMovingMapMFC2App, CWinApp)
    ON_COMMAND(ID_HELP, &CWinApp::OnHelp)
END_MESSAGE_MAP()

CMovingMapMFC2App::CMovingMapMFC2App()
{
    m_dwRestartManagerSupportFlags = AFX_RESTART_MANAGER_SUPPORT_RESTART;
}

CMovingMapMFC2App theApp;

BOOL CMovingMapMFC2App::InitInstance()
{
    // GDI+ must be started before ANY Bitmap/Graphics calls including background threads
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);

    INITCOMMONCONTROLSEX InitCtrls;
    InitCtrls.dwSize = sizeof(InitCtrls);
    InitCtrls.dwICC  = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&InitCtrls);

    CWinApp::InitInstance();
    AfxEnableControlContainer();

    CShellManager* pShellManager = new CShellManager;
    CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerWindows));
    SetRegistryKey(_T("MovingMapMFC2"));

    CMovingMapMFC2Dlg dlg;
    m_pMainWnd = &dlg;
    INT_PTR nResponse = dlg.DoModal();

    if (pShellManager) delete pShellManager;

    // GDI+ shutdown -- after all windows are destroyed
    Gdiplus::GdiplusShutdown(gdiplusToken);

#if !defined(_AFXDLL) && !defined(_AFX_NO_MFC_CONTROLS_IN_DIALOGS)
    ControlBarCleanUp();
#endif

    return FALSE;
}
