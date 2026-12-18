#pragma once
#include <string>
#include <vector>
// ---------------------------------------------------------------------------
// AviationData.h
//
// Loads CSV files placed alongside the exe:
//
//   navaids.csv   -- VOR, VORDME, NDB records
//     columns: type,ident,name,lat,lon,freq
//     freq: MHz for VOR/VORDME,  kHz for NDB
//
//   airports.csv  -- Airport records
//     columns: icao,name,lat,lon,elev_ft
//
//   runways.csv   -- Runway records
//     columns: icao,ident,hdg1,hdg2,lat1,lon1,lat2,lon2,len_ft,width_ft
//     hdg1/hdg2: true headings in degrees
//     lat1/lon1: threshold of runway end 1 (hdg1 direction)
//     lat2/lon2: threshold of runway end 2 (hdg2 direction)
//     len_ft: runway length in feet
//     width_ft: runway width in feet
// ---------------------------------------------------------------------------

enum class NavaidType { VOR, VORDME, NDB };

struct Navaid
{
    NavaidType   type  = NavaidType::VOR;
    std::wstring ident;
    std::wstring name;
    double       lat   = 0;
    double       lon   = 0;
    double       freq  = 0;   // MHz (VOR/DME) or kHz (NDB)
};

struct Runway
{
    std::wstring ident;       // e.g. "09/27"
    double       hdg1  = 0;   // true heading of end 1 (degrees)
    double       hdg2  = 0;   // true heading of end 2 (reciprocal)
    double       lat1  = 0;   // threshold lat of end 1
    double       lon1  = 0;   // threshold lon of end 1
    double       lat2  = 0;   // threshold lat of end 2
    double       lon2  = 0;   // threshold lon of end 2
    int          lenFt = 0;   // runway length in feet
    int          widFt = 0;   // runway width in feet
};

struct Airport
{
    std::wstring         icao;
    std::wstring         name;
    double               lat    = 0;
    double               lon    = 0;
    int                  elevFt = 0;
    std::vector<Runway>  runways;
};

class AviationDb
{
public:
    std::vector<Navaid>  navaids;
    std::vector<Airport> airports;

    // Load from directory containing the CSV files.
    // Missing files are silently skipped.
    void LoadAll(const std::wstring& dir);

private:
    void LoadNavaids (const std::wstring& path);
    void LoadAirports(const std::wstring& path);
    void LoadRunways (const std::wstring& path);

    static std::vector<std::string> SplitCSV(const std::string& line);
    static std::string              Trim    (const std::string& s);
    static std::wstring             ToWide  (const std::string& s);
    static double                   ToDouble(const std::string& s);
    static int                      ToInt   (const std::string& s);
};
