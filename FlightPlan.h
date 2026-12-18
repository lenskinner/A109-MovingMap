#pragma once
#include "ProcedureDb.h"
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// FlightPlan.h  --  Active flight plan
//
// A flight plan consists of:
//   Departure airport + runway + SID
//   Enroute waypoints (direct or airway)
//   Arrival airport + runway + STAR + Approach
//
// The resolved waypoint list (m_route) is rebuilt whenever any field changes.
// ---------------------------------------------------------------------------

struct FlightPlanWpt
{
    double       lat   = 0;
    double       lon   = 0;
    std::wstring ident;
    bool         isProcedure = false;   // true = part of SID/STAR/APPCH
};

class FlightPlan
{
public:
    // Set departure -- clears existing plan
    void SetDeparture(const std::wstring& icao,
                      const std::wstring& runway,
                      const std::wstring& sid,
                      const AirportProcs* ap);

    // Set arrival
    void SetArrival(const std::wstring& icao,
                    const std::wstring& runway,
                    const std::wstring& star,
                    const std::wstring& approach,
                    const AirportProcs* ap);

    // Add enroute waypoint (appended before arrival)
    void AddEnrouteWpt(double lat, double lon, const std::wstring& ident);

    // Clear everything
    void Clear();

    // Resolved route for drawing
    const std::vector<FlightPlanWpt>& GetRoute() const { return m_route; }

    bool IsEmpty() const { return m_route.empty(); }

    // Field accessors for toolbar display
    const std::wstring& DepIcao()   const { return m_depIcao; }
    const std::wstring& DepRwy()    const { return m_depRwy; }
    const std::wstring& DepSid()    const { return m_depSid; }
    const std::wstring& ArrIcao()   const { return m_arrIcao; }
    const std::wstring& ArrRwy()    const { return m_arrRwy; }
    const std::wstring& ArrStar()   const { return m_arrStar; }
    const std::wstring& ArrAppr()   const { return m_arrAppr; }

private:
    void Rebuild();

    std::wstring m_depIcao, m_depRwy, m_depSid;
    std::wstring m_arrIcao, m_arrRwy, m_arrStar, m_arrAppr;

    std::vector<FlightPlanWpt> m_sidWpts;
    std::vector<FlightPlanWpt> m_enroute;
    std::vector<FlightPlanWpt> m_starWpts;
    std::vector<FlightPlanWpt> m_appchWpts;
    std::vector<FlightPlanWpt> m_route;   // combined
};
