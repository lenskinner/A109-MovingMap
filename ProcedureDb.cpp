#include "pch.h"
#include "framework.h"
#include "ProcedureDb.h"
#include <fstream>
#include <sstream>

// ---------------------------------------------------------------------------
// JSON is nested but has a regular structure we can parse with simple helpers.
// Format (abbreviated):
// {
//   "airports": {
//     "EGLL": {
//       "SID": {
//         "BPK5K": {
//           "RW09L": [[lat,lon,"ident"], ...]
//         }
//       },
//       "STAR": { ... },
//       "APPCH": { ... }
//     }
//   }
// }
// ---------------------------------------------------------------------------

std::wstring ProcedureDb::ToWide(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    if (!w.empty() && w.back() == 0) w.pop_back();
    return w;
}

// Extract a quoted string value for a key
std::string ProcedureDb::GetStr(const std::string& json, const std::string& key)
{
    std::string search = "\"" + key + "\"";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return {};
    pos = json.find('"', pos + search.size());
    if (pos == std::string::npos) return {};
    size_t start = pos + 1;
    size_t end = json.find('"', start);
    if (end == std::string::npos) return {};
    return json.substr(start, end - start);
}

// Find matching closing brace/bracket
static size_t FindClose(const std::string& json, size_t open, char openCh, char closeCh)
{
    int depth = 0;
    for (size_t i = open; i < json.size(); i++) {
        if (json[i] == openCh)  depth++;
        if (json[i] == closeCh) { depth--; if (depth == 0) return i; }
    }
    return std::string::npos;
}

// Extract all key:value pairs at the top level of a JSON object
// Returns list of {key, value_string} where value_string is the raw JSON value
static std::vector<std::pair<std::string, std::string>>
GetObjectMembers(const std::string& json)
{
    std::vector<std::pair<std::string, std::string>> members;
    size_t pos = 0;
    // Skip opening brace
    while (pos < json.size() && json[pos] != '{') pos++;
    if (pos >= json.size()) return members;
    pos++; // skip {

    while (pos < json.size())
    {
        // Skip whitespace/commas
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\n' ||
            json[pos] == '\r' || json[pos] == '\t' || json[pos] == ',')) pos++;
        if (pos >= json.size() || json[pos] == '}') break;

        // Read key
        if (json[pos] != '"') { pos++; continue; }
        size_t ks = pos + 1;
        size_t ke = json.find('"', ks);
        if (ke == std::string::npos) break;
        std::string key = json.substr(ks, ke - ks);
        pos = ke + 1;

        // Skip colon
        while (pos < json.size() && json[pos] != ':') pos++;
        pos++;
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\n' ||
            json[pos] == '\r' || json[pos] == '\t')) pos++;

        // Read value
        std::string value;
        if (pos >= json.size()) break;

        if (json[pos] == '{') {
            size_t end = FindClose(json, pos, '{', '}');
            if (end == std::string::npos) break;
            value = json.substr(pos, end - pos + 1);
            pos = end + 1;
        }
        else if (json[pos] == '[') {
            size_t end = FindClose(json, pos, '[', ']');
            if (end == std::string::npos) break;
            value = json.substr(pos, end - pos + 1);
            pos = end + 1;
        }
        else if (json[pos] == '"') {
            size_t vs = pos + 1;
            size_t ve = json.find('"', vs);
            if (ve == std::string::npos) break;
            value = "\"" + json.substr(vs, ve - vs) + "\"";
            pos = ve + 1;
        }
        else {
            size_t vs = pos;
            while (pos < json.size() && json[pos] != ',' && json[pos] != '}') pos++;
            value = json.substr(vs, pos - vs);
        }

        members.push_back({ key, value });
    }
    return members;
}

// Parse a waypoint array: [[lat, lon, "ident"], ...]
static std::vector<ProcWaypoint> ParseWaypoints(const std::string& json)
{
    std::vector<ProcWaypoint> wpts;
    size_t pos = 0;
    while (pos < json.size() && json[pos] != '[') pos++;
    if (pos >= json.size()) return wpts;
    pos++; // skip outer [

    while (pos < json.size())
    {
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\n' ||
            json[pos] == '\r' || json[pos] == ',')) pos++;
        if (pos >= json.size() || json[pos] == ']') break;

        if (json[pos] == '[') {
            size_t end = FindClose(json, pos, '[', ']');
            if (end == std::string::npos) break;
            std::string elem = json.substr(pos + 1, end - pos - 1);
            pos = end + 1;

            // Parse: lat, lon, "ident"
            std::vector<std::string> parts;
            size_t ep = 0;
            while (ep < elem.size()) {
                while (ep < elem.size() && (elem[ep] == ' ' || elem[ep] == ',')) ep++;
                if (ep >= elem.size()) break;
                if (elem[ep] == '"') {
                    size_t s = ep + 1, e = elem.find('"', s);
                    if (e == std::string::npos) break;
                    parts.push_back(elem.substr(s, e - s));
                    ep = e + 1;
                }
                else {
                    size_t s = ep;
                    while (ep < elem.size() && elem[ep] != ',' && elem[ep] != ']') ep++;
                    parts.push_back(elem.substr(s, ep - s));
                }
            }

            if (parts.size() >= 3) {
                ProcWaypoint w;
                try {
                    w.lat = std::stod(parts[0]);
                    w.lon = std::stod(parts[1]);
                    w.ident = std::wstring(parts[2].begin(), parts[2].end());
                    wpts.push_back(w);
                }
                catch (...) {}
            }
        }
        else {
            pos++;
        }
    }
    return wpts;
}

// ---------------------------------------------------------------------------
void ProcedureDb::ParseProcType(const std::string& json,
    const std::string& typeKey,
    std::map<std::wstring, ProcedureLegs>& out)
{
    // Find the type block e.g. "SID": { ... }
    std::string search = "\"" + typeKey + "\"";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return;
    pos = json.find('{', pos);
    if (pos == std::string::npos) return;
    size_t end = FindClose(json, pos, '{', '}');
    if (end == std::string::npos) return;
    std::string typeJson = json.substr(pos, end - pos + 1);

    // Each member is proc_name: { runway: [[...], ...] }
    auto procs = GetObjectMembers(typeJson);
    for (auto& [procName, procJson] : procs)
    {
        ProcedureLegs legs;
        auto runways = GetObjectMembers(procJson);
        for (auto& [rwy, wptJson] : runways)
        {
            auto wpts = ParseWaypoints(wptJson);
            if (!wpts.empty())
                legs.runways[std::wstring(rwy.begin(), rwy.end())] = std::move(wpts);
        }
        if (!legs.runways.empty())
            out[std::wstring(procName.begin(), procName.end())] = std::move(legs);
    }
}

// ---------------------------------------------------------------------------
void ProcedureDb::ParseAirport(const std::string& icao,
    const std::string& json,
    AirportProcs& out)
{
    out.icao = ToWide(icao);
    ParseProcType(json, "SID", out.sids);
    ParseProcType(json, "STAR", out.stars);
    ParseProcType(json, "APPCH", out.appch);

    // Parse runway thresholds
    size_t rp = json.find("\"RUNWAYS\"");
    if (rp != std::string::npos) {
        rp = json.find('{', rp);
        if (rp != std::string::npos) {
            size_t re = FindClose(json, rp, '{', '}');
            if (re != std::string::npos) {
                std::string rwJson = json.substr(rp, re - rp + 1);
                auto members = GetObjectMembers(rwJson);
                for (auto& [rwy, val] : members) {
                    size_t lb = val.find('[');
                    size_t cb = val.find(',', lb);
                    size_t rb = val.find(']', cb);
                    if (lb == std::string::npos || cb == std::string::npos || rb == std::string::npos) continue;
                    try {
                        double lat = std::stod(val.substr(lb + 1, cb - lb - 1));
                        double lon = std::stod(val.substr(cb + 1, rb - cb - 1));
                        out.runways[std::wstring(rwy.begin(), rwy.end())] = { lat, lon };
                    }
                    catch (...) {}
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
int ProcedureDb::Load(const std::wstring& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return 0;

    std::string json((std::istreambuf_iterator<char>(f)),
        std::istreambuf_iterator<char>());

    // Find "airports": { ... }
    size_t pos = json.find("\"airports\"");
    if (pos == std::string::npos) return 0;
    pos = json.find('{', pos);
    if (pos == std::string::npos) return 0;
    size_t end = FindClose(json, pos, '{', '}');
    if (end == std::string::npos) return 0;
    std::string airportsJson = json.substr(pos, end - pos + 1);

    // Each member is "ICAO": { "SID": {...}, "STAR": {...}, "APPCH": {...} }
    auto airports = GetObjectMembers(airportsJson);
    for (auto& [icao, apJson] : airports)
    {
        AirportProcs ap;
        ParseAirport(icao, apJson, ap);
        if (!ap.sids.empty() || !ap.stars.empty() || !ap.appch.empty() || !ap.runways.empty())
        {
            std::wstring wIcao(icao.begin(), icao.end());
            m_airports[wIcao] = std::move(ap);
        }
    }

    return (int)m_airports.size();
}

// ---------------------------------------------------------------------------
const AirportProcs* ProcedureDb::GetAirport(const std::wstring& icao) const
{
    auto it = m_airports.find(icao);
    return (it != m_airports.end()) ? &it->second : nullptr;
}

std::vector<std::wstring> ProcedureDb::GetAirports() const
{
    std::vector<std::wstring> v;
    v.reserve(m_airports.size());
    for (auto& kv : m_airports) v.push_back(kv.first);
    return v;
}