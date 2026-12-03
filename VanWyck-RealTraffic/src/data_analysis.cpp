// CSCI 377 - Jamaica / Van Wyck: historical traffic-data module.
// Source: https://data.cityofnewyork.us/d/i4gi-tjb9
// AI-assisted reference implementation for team review and adaptation.
// This is NOT a map or a completed route planner. It produces measured
// historical average travel-time weights for Denise's graph integration.
// Build: g++ -std=c++17 -O2 VanWyck_Data_Analysis.cpp -o vanwyck_data
// Run: vanwyck_data VanWyck_Traffic_Data.csv
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>
using namespace std;

struct Stat {
    size_t count = 0;
    double speedSum = 0, timeSum = 0;
    void add(double mph, double sec) { ++count; speedSum += mph; timeSum += sec; }
};

// NYC DOT exports quote fields; this also handles escaped double quotes.
vector<string> csvFields(string line) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    vector<string> fields;
    string field;
    bool quoted = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            if (quoted && i + 1 < line.size() && line[i+1] == '"') { field += '"'; ++i; }
            else quoted = !quoted;
        } else if (c == ',' && !quoted) { fields.push_back(field); field.clear(); }
        else field += c;
    }
    if (quoted) return {};
    fields.push_back(field);
    return fields;
}

bool positiveNumber(const string& s, double& value) {
    try { size_t n; value = stod(s, &n); return n == s.size() && isfinite(value) && value > 0; }
    catch (...) { return false; }
}

// Local timestamp hour; the API's timestamp has no UTC offset.
int timeBand(const string& t) {
    if (t.size() < 19 || (t[10] != 'T' && t[10] != ' ') ||
        t[11] < '0' || t[11] > '9' || t[12] < '0' || t[12] > '9' || t[13] != ':') return -1;
    int h = 10 * (t[11] - '0') + t[12] - '0';
    if (h > 23) return -1;
    // Six-hour bands are simple time-of-day summaries, not live traffic.
    return h / 6;
}

int main(int argc, char** argv) {
    const string filename = argc > 1 ? argv[1] : "VanWyck_Traffic_Data.csv";
    ifstream in(filename);
    if (!in) { cerr << "Cannot open " << filename << ". Put the actual DOT CSV beside the program.\n"; return 1; }
    const map<string,string> names = {
        {"4616259", "Southbound: Jewel Ave to Jamaica Ave"},
        {"4616272", "Southbound: Jamaica Ave to Rockaway Blvd"},
        {"4616298", "Northbound: Jamaica Ave to Jewel Ave"}
    };
    const array<string,4> bands = {"00:00-05:59", "06:00-11:59", "12:00-17:59", "18:00-23:59"};
    auto begin = chrono::steady_clock::now();
    string line;
    if (!getline(in,line)) { cerr << "Empty file.\n"; return 1; }
    if (line.compare(0,3,"\xEF\xBB\xBF") == 0) line.erase(0,3);
    auto head = csvFields(line);
    map<string,size_t> col;
    for (size_t i=0;i<head.size();++i) col[head[i]]=i;
    for (const string key : {"link_id","data_as_of","speed","travel_time"}) {
        if (!col.count(key)) { cerr << "Missing required column: " << key << "\n"; return 1; }
    }
    size_t raw=0, accepted=0, invalid=0, duplicate=0;
    map<string,Stat> totals;
    map<string,array<Stat,4>> byBand;
    set<pair<string,string>> seen;
    string first, last;
    while (getline(in,line)) {
        if (line.empty() || line == "\r") continue;
        ++raw;
        auto row=csvFields(line);
        if (row.size()!=head.size()) { ++invalid; continue; }
        const string& id=row[col.at("link_id")];
        const string& t=row[col.at("data_as_of")];
        double mph,sec;
        int band=timeBand(t);
        // DOT's documentation calls STATUS an artifact, so don't screen on it.
        if (!names.count(id) || band<0 || !positiveNumber(row[col.at("speed")],mph) ||
            !positiveNumber(row[col.at("travel_time")],sec)) { ++invalid; continue; }
        // Keep the first valid reading for each link/timestamp; report duplicates.
        if (!seen.emplace(id,t).second) { ++duplicate; continue; }
        ++accepted;
        totals[id].add(mph,sec);
        byBand[id][band].add(mph,sec);
        if (first.empty() || t<first) first=t;
        if (last.empty() || t>last) last=t;
    }
    auto stop=chrono::steady_clock::now();
    cout << "NYC DOT VAN WYCK - HISTORICAL TRAFFIC DATA\n"
         << "Rows read: " << raw << "\nAccepted unique positive readings: " << accepted
         << "\nInvalid / unrelated rows: " << invalid << "\nRepeated link/timestamp: " << duplicate
         << "\nDate range of accepted records: " << first << " to " << last << "\n";
    cout << fixed << setprecision(3);
    cout << "Load, filter and aggregate elapsed seconds: " << chrono::duration<double>(stop-begin).count() << "\n";
    if (raw<200000) cout << "WARNING: Raw file has fewer than 200,000 observations.\n";
    if (accepted<200000) cout << "NOTE: Fewer than 200,000 observations remain after screening. Report both counts.\n";
    if (!accepted) { cerr << "No usable readings. No route weights written.\n"; return 2; }
    ofstream out("VanWyck_Route_Weights.csv");
    if (!out) { cerr << "Cannot write weights file.\n"; return 3; }
    out << "link_id,time_band,observation_count,mean_speed_mph,mean_travel_time_seconds\n" << fixed << setprecision(6);
    for (const auto& [id,s] : totals) {
        cout << names.at(id) << " (" << id << "): " << s.count << " readings, mean "
             << s.speedSum/s.count << " mph, " << s.timeSum/s.count << " seconds\n";
        for (int i=0;i<4;++i) {
            const auto& b=byBand[id][i];
            if (!b.count) continue; // no fabricated weights for missing periods
            out << id << ',' << bands[i] << ',' << b.count << ',' << b.speedSum/b.count << ',' << b.timeSum/b.count << '\n';
        }
    }
    cout << "Saved VanWyck_Route_Weights.csv (historical means, not live traffic).\n"
         << "Map each directed DOT link to the correct OSM path before using these weights.\n"
         << "This module does not implement or test BFS, Dijkstra or A*.\n";
}
