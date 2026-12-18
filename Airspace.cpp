#include "pch.h"
#include "framework.h"
#include "Airspace.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

// ---------------------------------------------------------------------------
// Minimal JSON parser -- only what we need for the GeoJSON structure.
// Avoids pulling in a third-party library.
// ---------------------------------------------------------------------------

// Extract value of "key": value from a JSON string (string or number)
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
        size_t start = pos+1;
        size_t end = json.find('"', start);
        if (end == std::string::npos) return {};
        return json.substr(start, end-start);
    }
    // number or bool
    size_t start = pos;
    while (pos < json.size() && json[pos]!=','&&json[pos]!='}'&&json[pos]!=']') pos++;
    std::string v = json.substr(start, pos-start);
    // trim
    while (!v.empty() && std::isspace((unsigned char)v.back())) v.pop_back();
    return v;
}

static int GetJsonInt(const std::string& json, const std::string& key, int def=0)
{
    std::string v = GetJsonString(json, key);
    if (v.empty()) return def;
    try { return std::stoi(v); } catch (...) { return def; }
}

// Extract a sub-object { ... } for a given key
static std::string GetJsonObject(const std::string& json, const std::string& key)
{
    std::string search = "\"" + key + "\"";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return {};
    pos = json.find('{', pos);
    if (pos == std::string::npos) return {};
    int depth = 0; size_t start = pos;
    for (; pos < json.size(); pos++) {
        if (json[pos]=='{') depth++;
        else if (json[pos]=='}') { depth--; if(depth==0){return json.substr(start,pos-start+1);} }
    }
    return {};
}

// Parse limit object {"value":X,"unit":Y,"referenceDatum":Z}
static AirspaceLimit ParseLimit(const std::string& obj)
{
    AirspaceLimit l;
    l.value = GetJsonInt(obj, "value");
    l.unit  = GetJsonInt(obj, "unit");
    l.datum = GetJsonInt(obj, "referenceDatum");
    return l;
}

static std::wstring ToWide(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    if (!w.empty() && w.back()==0) w.pop_back();
    return w;
}

static AirspaceClass DecodeClass(int c)
{
    switch(c) {
        case 1: return AirspaceClass::A;
        case 2: return AirspaceClass::B;
        case 3: return AirspaceClass::C;
        case 4: return AirspaceClass::D;
        case 5: return AirspaceClass::E;
        case 6: return AirspaceClass::F;
        case 7: return AirspaceClass::G;
        default:return AirspaceClass::Special;
    }
}

static AirspaceType DecodeType(int t)
{
    switch(t) {
        case 1:  return AirspaceType::Restricted;
        case 2:  return AirspaceType::Danger;
        case 3:  return AirspaceType::Prohibited;
        case 4:  return AirspaceType::CTR;
        case 5:  return AirspaceType::TMZ;
        case 6:  return AirspaceType::RMZ;
        case 7:  return AirspaceType::TMA;
        case 13: return AirspaceType::ATZ;
        case 14: return AirspaceType::MATZ;
        case 18: return AirspaceType::CTA;
        case 21: return AirspaceType::Glider;
        case 25: return AirspaceType::Wave;
        case 26: return AirspaceType::CTA;      // CTA sector -- same colour as CTA
        case 28: return AirspaceType::Danger;   // AIAA -- treat as danger area
        default: return AirspaceType::Other;
    }
}

// ---------------------------------------------------------------------------
// Parse coordinate array [[lon,lat],[lon,lat],...]
// ---------------------------------------------------------------------------
static std::vector<std::pair<double,double>> ParseCoords(const std::string& json, size_t& pos)
{
    std::vector<std::pair<double,double>> pts;
    // find opening [
    while (pos < json.size() && json[pos]!='[') pos++;
    if (pos >= json.size()) return pts;
    pos++; // skip [

    while (pos < json.size())
    {
        // skip whitespace/commas
        while (pos < json.size() && (json[pos]==' '||json[pos]=='\n'||json[pos]=='\r'||json[pos]==',')) pos++;
        if (pos >= json.size() || json[pos]==']') { pos++; break; }
        if (json[pos]=='[') {
            pos++; // skip [
            // read lon
            while (pos<json.size()&&(json[pos]==' ')) pos++;
            size_t ns=pos;
            while (pos<json.size()&&json[pos]!=',') pos++;
            double lon=0; try{lon=std::stod(json.substr(ns,pos-ns));}catch(...){}
            pos++; // skip comma
            // read lat
            while (pos<json.size()&&(json[pos]==' ')) pos++;
            size_t ns2=pos;
            while (pos<json.size()&&json[pos]!=']'&&json[pos]!=',') pos++;
            double lat=0; try{lat=std::stod(json.substr(ns2,pos-ns2));}catch(...){}
            // skip to ]
            while (pos<json.size()&&json[pos]!=']') pos++;
            if (pos<json.size()) pos++;
            pts.push_back({lon,lat});
        } else {
            pos++;
        }
    }
    return pts;
}

// ---------------------------------------------------------------------------
bool AirspaceDb::LoadGeoJSON(const std::wstring& path)
{
    std::ifstream f(path);
    if (!f.is_open()) return false;

    // Read entire file
    std::string json((std::istreambuf_iterator<char>(f)),
                      std::istreambuf_iterator<char>());

    // Find "features": [
    size_t pos = json.find("\"features\"");
    if (pos == std::string::npos) return false;
    pos = json.find('[', pos);
    if (pos == std::string::npos) return false;
    pos++; // skip [

    int featureDepth = 0;
    size_t featureStart = std::string::npos;

    while (pos < json.size())
    {
        char c = json[pos];
        if (c == '{') {
            if (featureDepth == 0) featureStart = pos;
            featureDepth++;
        } else if (c == '}') {
            featureDepth--;
            if (featureDepth == 0 && featureStart != std::string::npos)
            {
                // Extract this feature object
                std::string feat = json.substr(featureStart, pos-featureStart+1);

                // Parse properties
                std::string props = GetJsonObject(feat, "properties");
                if (props.empty()) { featureStart=std::string::npos; pos++; continue; }

                Airspace as;
                as.name  = ToWide(GetJsonString(props, "name"));
                as.cls   = DecodeClass(GetJsonInt(props, "icaoClass", 8));
                as.type  = DecodeType (GetJsonInt(props, "type", 0));
                as.upper = ParseLimit(GetJsonObject(props, "upperLimit"));
                as.lower = ParseLimit(GetJsonObject(props, "lowerLimit"));

                // Parse geometry coordinates
                // Find "coordinates":[ inside "geometry":{...}
                std::string geom = GetJsonObject(feat, "geometry");
                if (!geom.empty()) {
                    size_t cp = geom.find("\"coordinates\"");
                    if (cp != std::string::npos) {
                        cp = geom.find('[', cp); // outer [
                        if (cp != std::string::npos) {
                            cp++; // skip outer [, now at inner [[lon,lat],...]
                            as.points = ParseCoords(geom, cp);
                        }
                    }
                }

                if (!as.points.empty())
                    airspaces.push_back(std::move(as));

                featureStart = std::string::npos;
            }
        } else if (c == ']' && featureDepth == 0) {
            break; // end of features array
        }
        pos++;
    }

    return !airspaces.empty();
}

// ---------------------------------------------------------------------------
void AirspaceDb::LoadAllGeoJSON(const std::wstring& dir)
{
    std::wstring sep = (!dir.empty() && dir.back()==L'\\') ? L"" : L"\\";
    std::wstring pattern = dir + sep + L"*.geojson";

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    do {
        std::wstring path = dir + sep + fd.cFileName;
        LoadGeoJSON(path);
    } while (FindNextFileW(h, &fd));

    FindClose(h);
}
