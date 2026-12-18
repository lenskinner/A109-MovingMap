#include "pch.h"
#include "framework.h"
#include "Airways.h"
#include <fstream>

// ---------------------------------------------------------------------------
// Minimal JSON helpers -- same pattern as Airspace.cpp
// ---------------------------------------------------------------------------

static std::string GetJsonString(const std::string& json, const std::string& key)
{
    std::string search = "\"" + key + "\"";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return {};
    pos = json.find(':', pos);
    if (pos == std::string::npos) return {};
    pos++;
    while (pos < json.size() && (json[pos]==' '||json[pos]=='\t'||json[pos]=='\n')) pos++;
    if (pos >= json.size()) return {};
    if (json[pos] == '"') {
        size_t start = pos + 1;
        size_t end = json.find('"', start);
        if (end == std::string::npos) return {};
        return json.substr(start, end - start);
    }
    // number
    size_t start = pos;
    while (pos < json.size() && json[pos]!=',' && json[pos]!='}' && json[pos]!=']') pos++;
    std::string v = json.substr(start, pos - start);
    while (!v.empty() && std::isspace((unsigned char)v.back())) v.pop_back();
    return v;
}

static int GetJsonInt(const std::string& json, const std::string& key, int def = 0)
{
    std::string v = GetJsonString(json, key);
    if (v.empty()) return def;
    try { return std::stoi(v); } catch (...) { return def; }
}

static std::wstring ToWide(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    if (!w.empty() && w.back() == 0) w.pop_back();
    return w;
}

// Parse [[lon,lat],[lon,lat],...] coordinate array
static std::vector<std::pair<double,double>> ParseLineString(const std::string& json, size_t& pos)
{
    std::vector<std::pair<double,double>> pts;
    // find opening [
    while (pos < json.size() && json[pos] != '[') pos++;
    if (pos >= json.size()) return pts;
    pos++; // skip outer [

    while (pos < json.size())
    {
        while (pos < json.size() && (json[pos]==' '||json[pos]=='\n'||json[pos]=='\r'||json[pos]==',')) pos++;
        if (pos >= json.size() || json[pos] == ']') { pos++; break; }
        if (json[pos] == '[') {
            pos++; // skip [
            // lon
            while (pos < json.size() && json[pos] == ' ') pos++;
            size_t ns = pos;
            while (pos < json.size() && json[pos] != ',') pos++;
            double lon = 0;
            try { lon = std::stod(json.substr(ns, pos - ns)); } catch (...) {}
            pos++; // skip comma
            // lat
            while (pos < json.size() && json[pos] == ' ') pos++;
            size_t ns2 = pos;
            while (pos < json.size() && json[pos] != ']' && json[pos] != ',') pos++;
            double lat = 0;
            try { lat = std::stod(json.substr(ns2, pos - ns2)); } catch (...) {}
            // skip to ]
            while (pos < json.size() && json[pos] != ']') pos++;
            if (pos < json.size()) pos++;
            pts.push_back({lon, lat});
        } else {
            pos++;
        }
    }
    return pts;
}

// ---------------------------------------------------------------------------
bool AirwayDb::LoadGeoJSON(const std::wstring& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return false;

    std::string json((std::istreambuf_iterator<char>(f)),
                      std::istreambuf_iterator<char>());

    // Find "features": [
    size_t pos = json.find("\"features\"");
    if (pos == std::string::npos) return false;
    pos = json.find('[', pos);
    if (pos == std::string::npos) return false;
    pos++;

    int    depth        = 0;
    size_t featStart    = std::string::npos;

    while (pos < json.size())
    {
        char c = json[pos];
        if (c == '{') {
            if (depth == 0) featStart = pos;
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth == 0 && featStart != std::string::npos)
            {
                std::string feat = json.substr(featStart, pos - featStart + 1);

                // Properties
                Airway aw;
                size_t pp = feat.find("\"properties\"");
                if (pp != std::string::npos) {
                    size_t pb = feat.find('{', pp);
                    size_t pe = feat.find('}', pb);
                    if (pb != std::string::npos && pe != std::string::npos) {
                        std::string props = feat.substr(pb, pe - pb + 1);
                        aw.name    = ToWide(GetJsonString(props, "name"));
                        aw.lowerFL = GetJsonInt(props, "lowerFL");
                        aw.upperFL = GetJsonInt(props, "upperFL");
                    }
                }

                // Geometry -- LineString coordinates
                size_t gp = feat.find("\"coordinates\"");
                if (gp != std::string::npos) {
                    gp = feat.find('[', gp);
                    if (gp != std::string::npos)
                        aw.points = ParseLineString(feat, gp);
                }

                if (!aw.name.empty() && aw.points.size() >= 2)
                {
                    aw.latMin = aw.latMax = aw.points[0].second;
                    aw.lonMin = aw.lonMax = aw.points[0].first;
                    for (auto& p : aw.points) {
                        if (p.second < aw.latMin) aw.latMin = p.second;
                        if (p.second > aw.latMax) aw.latMax = p.second;
                        if (p.first < aw.lonMin) aw.lonMin = p.first;
                        if (p.first > aw.lonMax) aw.lonMax = p.first;
                    }
                    airways.push_back(std::move(aw));
                }


                featStart = std::string::npos;
            }
        } else if (c == ']' && depth == 0) {
            break;
        }
        pos++;
    }

    return !airways.empty();
}
