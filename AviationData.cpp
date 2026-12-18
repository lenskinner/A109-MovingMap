#include "pch.h"
#include "framework.h"
#include "AviationData.h"
#include <fstream>
#include <sstream>
#include <algorithm>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
std::string AviationDb::Trim(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::vector<std::string> AviationDb::SplitCSV(const std::string& line)
{
    std::vector<std::string> fields;
    std::string cur;
    bool inQuote = false;
    for (char c : line)
    {
        if (c == '"')              { inQuote = !inQuote; }
        else if (c == ',' && !inQuote) { fields.push_back(Trim(cur)); cur.clear(); }
        else                           cur += c;
    }
    fields.push_back(Trim(cur));
    return fields;
}

std::wstring AviationDb::ToWide(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    if (!w.empty() && w.back() == 0) w.pop_back();
    return w;
}

double AviationDb::ToDouble(const std::string& s)
{ try { return std::stod(s); } catch (...) { return 0.0; } }

int AviationDb::ToInt(const std::string& s)
{ try { return std::stoi(s); } catch (...) { return 0; } }

// ---------------------------------------------------------------------------
void AviationDb::LoadAll(const std::wstring& dir)
{
    std::wstring sep = (!dir.empty() && dir.back() == L'\\') ? L"" : L"\\";
    LoadNavaids (dir + sep + L"navaids.csv");
    LoadAirports(dir + sep + L"airports.csv");
    LoadRunways (dir + sep + L"runways.csv");
}

// ---------------------------------------------------------------------------
// navaids.csv: type,ident,name,lat,lon,freq
// ---------------------------------------------------------------------------
void AviationDb::LoadNavaids(const std::wstring& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line;
    std::getline(f, line);  // skip header
    while (std::getline(f, line))
    {
        if (line.empty() || line[0] == '#') continue;
        auto c = SplitCSV(line);
        if (c.size() < 6) continue;
        Navaid n;
        const std::string& t = c[0];
        if      (t == "VORDME") n.type = NavaidType::VORDME;
        else if (t == "NDB")    n.type = NavaidType::NDB;
        else                    n.type = NavaidType::VOR;
        n.ident = ToWide(c[1]);
        n.name  = ToWide(c[2]);
        n.lat   = ToDouble(c[3]);
        n.lon   = ToDouble(c[4]);
        n.freq  = ToDouble(c[5]);
        if (n.lat != 0 || n.lon != 0)
            navaids.push_back(std::move(n));
    }
}

// ---------------------------------------------------------------------------
// airports.csv: icao,name,lat,lon,elev_ft
// ---------------------------------------------------------------------------
void AviationDb::LoadAirports(const std::wstring& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line;
    std::getline(f, line);  // skip header
    while (std::getline(f, line))
    {
        if (line.empty() || line[0] == '#') continue;
        auto c = SplitCSV(line);
        if (c.size() < 4) continue;
        Airport a;
        a.icao   = ToWide(c[0]);
        a.name   = ToWide(c[1]);
        a.lat    = ToDouble(c[2]);
        a.lon    = ToDouble(c[3]);
        a.elevFt = (c.size() >= 5) ? ToInt(c[4]) : 0;
        if (a.lat != 0 || a.lon != 0)
            airports.push_back(std::move(a));
    }
}

// ---------------------------------------------------------------------------
// runways.csv: icao,ident,hdg1,hdg2,lat1,lon1,lat2,lon2,len_ft,width_ft
// Runways are matched to airports by ICAO and appended to airport.runways.
// Airports not found in the airports list are silently skipped.
// ---------------------------------------------------------------------------
void AviationDb::LoadRunways(const std::wstring& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return;

    // Build ICAO -> airport index for fast lookup
    std::unordered_map<std::wstring, int> idx;
    idx.reserve(airports.size());
    for (int i = 0; i < (int)airports.size(); i++)
        idx[airports[i].icao] = i;

    std::string line;
    std::getline(f, line);  // skip header
    while (std::getline(f, line))
    {
        if (line.empty() || line[0] == '#') continue;
        auto c = SplitCSV(line);
        if (c.size() < 8) continue;

        std::wstring icao = ToWide(c[0]);
        auto it = idx.find(icao);
        if (it == idx.end()) continue;  // airport not in our list

        Runway r;
        r.ident = ToWide(c[1]);
        r.hdg1  = ToDouble(c[2]);
        r.hdg2  = ToDouble(c[3]);
        r.lat1  = ToDouble(c[4]);
        r.lon1  = ToDouble(c[5]);
        r.lat2  = ToDouble(c[6]);
        r.lon2  = ToDouble(c[7]);
        r.lenFt = (c.size() >= 9)  ? ToInt(c[8]) : 0;
        r.widFt = (c.size() >= 10) ? ToInt(c[9]) : 0;

        airports[it->second].runways.push_back(std::move(r));
    }
}
