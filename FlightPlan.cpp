#include "pch.h"
#include "framework.h"
#include "FlightPlan.h"

// ---------------------------------------------------------------------------
static std::vector<FlightPlanWpt>
ExtractWpts(const AirportProcs* ap,
    const std::map<std::wstring, ProcedureLegs>& procs,
    const std::wstring& procName,
    const std::wstring& runway)
{
    std::vector<FlightPlanWpt> out;
    if (!ap || procName.empty()) return out;

    auto pit = procs.find(procName);
    if (pit == procs.end()) return out;

    const ProcedureLegs& legs = pit->second;

    // Try exact runway match, then ALL, then first available
    auto rit = legs.runways.find(runway);
    if (rit == legs.runways.end())
        rit = legs.runways.find(L"ALL");
    if (rit == legs.runways.end() && !legs.runways.empty())
        rit = legs.runways.begin();
    if (rit == legs.runways.end()) return out;

    for (auto& w : rit->second)
    {
        FlightPlanWpt fp;
        fp.lat = w.lat;
        fp.lon = w.lon;
        fp.ident = w.ident;
        fp.isProcedure = true;
        out.push_back(fp);
    }
    return out;
}

// ---------------------------------------------------------------------------
void FlightPlan::SetDeparture(const std::wstring& icao,
    const std::wstring& runway,
    const std::wstring& sid,
    const AirportProcs* ap)
{
    m_depIcao = icao;
    m_depRwy = runway;
    m_depSid = sid;

    m_sidWpts.clear();
    if (ap)
        m_sidWpts = ExtractWpts(ap, ap->sids, sid, runway);

    // If no SID, add runway threshold as departure point
    if (m_sidWpts.empty() && ap && !runway.empty())
    {
        auto it = ap->runways.find(runway);
        if (it != ap->runways.end())
        {
            FlightPlanWpt w;
            w.lat = it->second.first;
            w.lon = it->second.second;
            w.ident = runway;
            w.isProcedure = true;
            m_sidWpts.push_back(w);
        }
    }

    Rebuild();
}

// ---------------------------------------------------------------------------
void FlightPlan::SetArrival(const std::wstring& icao,
    const std::wstring& runway,
    const std::wstring& star,
    const std::wstring& approach,
    const AirportProcs* ap)
{
    m_arrIcao = icao;
    m_arrRwy = runway;
    m_arrStar = star;
    m_arrAppr = approach;

    m_starWpts.clear();
    m_appchWpts.clear();
    if (ap)
    {
        m_starWpts = ExtractWpts(ap, ap->stars, star, runway);
        m_appchWpts = ExtractWpts(ap, ap->appch, approach, runway);
    }

    Rebuild();
}

// ---------------------------------------------------------------------------
void FlightPlan::AddEnrouteWpt(double lat, double lon, const std::wstring& ident)
{
    FlightPlanWpt w;
    w.lat = lat;
    w.lon = lon;
    w.ident = ident;
    w.isProcedure = false;
    m_enroute.push_back(w);
    Rebuild();
}

// ---------------------------------------------------------------------------
void FlightPlan::Clear()
{
    m_depIcao.clear(); m_depRwy.clear(); m_depSid.clear();
    m_arrIcao.clear(); m_arrRwy.clear(); m_arrStar.clear(); m_arrAppr.clear();
    m_sidWpts.clear();
    m_enroute.clear();
    m_starWpts.clear();
    m_appchWpts.clear();
    m_route.clear();
}

void FlightPlan::Rebuild()
{
    m_route.clear();

    // SID
    for (auto& w : m_sidWpts)
        m_route.push_back(w);

    // Enroute
    for (auto& w : m_enroute)
        m_route.push_back(w);

    // STAR -- drop last fix when approach is active (overhead/holding fix)
    int starCount = (int)m_starWpts.size();
    if (!m_appchWpts.empty() && starCount > 0)
        starCount--;

    for (int i = 0; i < starCount; i++)
        m_route.push_back(m_starWpts[i]);

    // Approach
    for (auto& w : m_appchWpts)
        m_route.push_back(w);
}