// Van Wyck route finder: pick ANY start and end, run BFS, Dijkstra and A* in C++.
// AI-assisted educational prototype. Historical speeds only; not for navigation.
//
// Build: g++ -std=c++17 -O2 src/route_cli.cpp -o route_cli
// Usage (run `make run` first so data/ has nodes.tsv, edges.tsv, weights):
//   route_cli --list
//   route_cli --from 40.7024679,-73.8159391 --to 40.7279178,-73.8326211 --scenario 7
//   route_cli --from-node 4867 --to-node 10339 --scenario "morning rush"
// Options: --data DIR (default data, then .)   --out PREFIX (default cli_route)
//          --reps N timing repeats (default 20)
//          --open  open docs/Route_Planner.html in your browser with this start/end preloaded
//          --planner FILE  path to Route_Planner.html if it is not at ../docs next to data/
// Writes PREFIX.csv (coordinates) and PREFIX.geojson (open at geojson.io).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
namespace fs = std::filesystem;

struct Node { double lon, lat; };
struct Edge { int to; double meters, mph; int link; int name; };   // link: 0 none, 1/2/3 matched Van Wyck link; name: index into street names or -1
using Graph = vector<vector<Edge>>;
struct Result { vector<int> path; double seconds = 0; int explored = 0; };
struct Scenario { string name; map<int,double> mph; };   // matched-link speeds (empty = speed limits)

const double INF = numeric_limits<double>::infinity();
const double PI = 3.14159265358979323846;
const double MPS = 0.44704;                               // mph -> m/s
const char* LINK_ID[] = {"", "4616259", "4616272", "4616298"};

double distanceMeters(const Node& a, const Node& b) {
    double p = a.lat * PI / 180, q = b.lat * PI / 180, d = (b.lon - a.lon) * PI / 180;
    double x = pow(sin((q - p) / 2), 2) + cos(p) * cos(q) * pow(sin(d / 2), 2);
    return 6371000 * 2 * asin(sqrt(min(1.0, x)));
}

// Same direction + latitude-interval rule as route_demo.cpp (approximate, not full map matching).
int matchLink(const vector<Node>& n, int from, int to) {
    double a = n[from].lat, b = n[to].lat, m = (a + b) / 2;
    if (m >= 40.7024204 && m <= 40.7279205) return b > a ? 3 : 1;
    if (m >= 40.67445 && m < 40.7024204 && b < a) return 2;
    return 0;
}

Result route(const Graph& g, const vector<Node>& nodes, int start, int goal, int mode, double maxMph) {
    int n = g.size(), count = 0;
    vector<double> dist(n, INF); vector<int> prev(n, -1); dist[start] = 0;
    queue<int> fifo; using P = pair<double,int>;
    priority_queue<P, vector<P>, greater<P>> pq;
    auto h = [&](int u) { return mode == 2 ? distanceMeters(nodes[u], nodes[goal]) / (maxMph * MPS) : 0.0; };
    if (mode == 0) fifo.push(start); else pq.push({h(start), start});
    while (mode == 0 ? !fifo.empty() : !pq.empty()) {
        int u;
        if (mode == 0) { u = fifo.front(); fifo.pop(); }
        else { auto p = pq.top(); pq.pop(); u = p.second; if (p.first > dist[u] + h(u) + 1e-8) continue; }
        ++count;
        if (u == goal) break;
        for (const Edge& e : g[u]) {
            double c = dist[u] + e.meters / (e.mph * MPS);
            // BFS visits each node once (fewest edges); Dijkstra/A* relax better costs.
            if (mode == 0 ? isinf(dist[e.to]) : c < dist[e.to]) {
                dist[e.to] = c; prev[e.to] = u;
                if (mode == 0) fifo.push(e.to); else pq.push({c + h(e.to), e.to});
            }
        }
    }
    Result r; r.seconds = dist[goal]; r.explored = count;
    if (isfinite(dist[goal])) { for (int u = goal; u != -1; u = prev[u]) r.path.push_back(u); reverse(r.path.begin(), r.path.end()); }
    return r;
}

// Largest strongly connected component (iterative Kosaraju) so snapped points always have a route.
vector<char> largestScc(const Graph& g) {
    int n = g.size(); vector<vector<int>> rev(n);
    for (int u = 0; u < n; ++u) for (auto& e : g[u]) rev[e.to].push_back(u);
    vector<int> order; vector<char> seen(n, 0);
    for (int s = 0; s < n; ++s) {
        if (seen[s]) continue;
        vector<pair<int,size_t>> st{{s, 0}}; seen[s] = 1;
        while (!st.empty()) {
            auto& [u, i] = st.back();
            if (i < g[u].size()) { int v = g[u][i++].to; if (!seen[v]) { seen[v] = 1; st.push_back({v, 0}); } }
            else { order.push_back(u); st.pop_back(); }
        }
    }
    vector<int> comp(n, -1); vector<int> sizes;
    for (int k = n - 1; k >= 0; --k) {
        int s = order[k]; if (comp[s] != -1) continue;
        int id = sizes.size(); sizes.push_back(0); vector<int> st{s}; comp[s] = id;
        while (!st.empty()) { int u = st.back(); st.pop_back(); ++sizes[id];
            for (int v : rev[u]) if (comp[v] == -1) { comp[v] = id; st.push_back(v); } }
    }
    int best = max_element(sizes.begin(), sizes.end()) - sizes.begin();
    vector<char> keep(n, 0); for (int u = 0; u < n; ++u) keep[u] = comp[u] == best;
    return keep;
}

int nearest(const vector<Node>& nodes, const vector<char>& ok, double lat, double lon) {
    int best = -1; double bd = INF; Node q{lon, lat};
    for (int i = 0; i < (int)nodes.size(); ++i) if (ok[i]) { double d = distanceMeters(nodes[i], q); if (d < bd) { bd = d; best = i; } }
    return best;
}

string arg(int argc, char** argv, const string& key, const string& def = "") {
    for (int i = 1; i + 1 < argc; ++i) if (key == argv[i]) return argv[i + 1];
    return def;
}
bool flag(int argc, char** argv, const string& key) { for (int i = 1; i < argc; ++i) if (key == argv[i]) return true; return false; }
bool parseLatLon(const string& s, double& lat, double& lon) {
    char c; istringstream ss(s); return (ss >> lat >> c >> lon) && c == ',' && fabs(lat) <= 90 && fabs(lon) <= 180;
}
// Street names: OSM has no house numbers here, so a point is described by its nearest cross streets.
vector<string> streets; map<string,int> streetId; vector<vector<int>> incident;
string normStreet(string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s.rfind("Van Wyck Expressway", 0) == 0 ? "Van Wyck Expressway" : s;   // OSM splits it into East/West
}
int streetIndex(const string& s) { if (s.empty()) return -1; auto it = streetId.find(s); if (it != streetId.end()) return it->second;
    streetId[s] = streets.size(); streets.push_back(s); return streets.size() - 1; }
string labelOf(int i) {
    vector<int> k = incident[i];
    sort(k.begin(), k.end(), [](int a, int b) { bool va = streets[a].find("Van Wyck") != string::npos, vb = streets[b].find("Van Wyck") != string::npos;
        return va != vb ? va : streets[a] < streets[b]; });
    if (k.size() >= 2) return streets[k[0]] + " & " + streets[k[1]];
    if (k.size() == 1) return "On " + streets[k[0]];
    return "";
}
int linkCode(const string& id) { for (int i = 1; i <= 3; ++i) if (id == LINK_ID[i]) return i; return 0; }

int main(int argc, char** argv) try {
    fs::path dir = arg(argc, argv, "--data", "data");
    if (!fs::exists(dir / "nodes.tsv")) dir = ".";
    ifstream nf(dir / "nodes.tsv"), ef(dir / "edges.tsv");
    if (!nf || !ef) throw runtime_error("Cannot find nodes.tsv / edges.tsv. Run `make run` first or pass --data DIR.");
    vector<Node> nodes; string line; getline(nf, line); int id; double lon, lat;
    while (getline(nf, line)) { istringstream ss(line); if (!(ss >> id >> lon >> lat) || id != (int)nodes.size()) throw runtime_error("Bad node row"); nodes.push_back({lon, lat}); }
    Graph g(nodes.size()); incident.assign(nodes.size(), {}); getline(ef, line); int u, v, vw; double meters, mph;
    while (getline(ef, line)) {
        istringstream ss(line);
        if (!(ss >> u >> v >> meters >> mph >> vw) || u < 0 || v < 0 || u >= (int)nodes.size() || v >= (int)nodes.size() || meters <= 0 || mph <= 0) throw runtime_error("Bad edge row");
        string nm; { size_t p = 0; for (int f = 0; f < 6; ++f) { p = line.find('\t', p); if (p == string::npos) break; ++p; }   // 7th tab-separated field = road_name
            if (p != string::npos) { size_t q = line.find('\t', p); nm = normStreet(line.substr(p, q == string::npos ? string::npos : q - p)); } }
        int si2 = streetIndex(nm);
        g[u].push_back({v, meters, mph, vw ? matchLink(nodes, u, v) : 0, si2});
        if (si2 >= 0) { incident.resize(nodes.size()); for (int w : {u, v}) if (find(incident[w].begin(), incident[w].end(), si2) == incident[w].end()) incident[w].push_back(si2); }
    }

    // Scenarios: speed limits, four historical bands, and (if the big CSV is present) two real snapshots.
    vector<Scenario> sc{{"Speed limits only (no traffic data)", {}}};
    ifstream wf(dir / "VanWyck_Route_Weights.csv");
    if (!wf) throw runtime_error("Missing VanWyck_Route_Weights.csv. Run data_analysis first (`make run`).");
    map<string, map<int,double>> bands; getline(wf, line);
    while (getline(wf, line)) { istringstream ss(line); string l, b, c, s, t;
        if (getline(ss, l, ',') && getline(ss, b, ',') && getline(ss, c, ',') && getline(ss, s, ',') && getline(ss, t)) if (int k = linkCode(l)) bands[b][k] = stod(s); }
    const map<string,string> bandName = {{"00:00-05:59", "Overnight (12-6 AM), average traffic"}, {"06:00-11:59", "Morning (6 AM-12 PM), average traffic"},
        {"12:00-17:59", "Afternoon (12-6 PM), average traffic"}, {"18:00-23:59", "Evening (6 PM-12 AM), average traffic"}};
    for (auto& [b, m] : bands) sc.push_back({bandName.count(b) ? bandName.at(b) : b, m});
    ifstream tf(dir / "VanWyck_Traffic_Data.csv");
    if (tf) {
        const string t1 = "2025-12-01T00:03:10.000", t2 = "2025-12-01T07:58:11.000"; map<string, map<int,double>> snap; getline(tf, line);
        while (getline(tf, line)) {
            if (line.find(t1) == string::npos && line.find(t2) == string::npos) continue;
            istringstream ss(line); string i, nm, t, s, tt;
            if (getline(ss, i, ',') && getline(ss, nm, ',') && getline(ss, t, ',') && getline(ss, s, ',') && getline(ss, tt, ',')) {
                double sp = stod(s), sec = stod(tt); if (sp > 0 && sec > 0 && (t == t1 || t == t2)) if (int k = linkCode(i)) snap[t][k] = sp; }
        }
        for (auto& [t, m] : snap) if (m.size() == 3) sc.push_back({t == t1 ? "Light-traffic sample (late night)" : "Heavy-traffic sample (morning rush)", m});
    }
    if (flag(argc, argv, "--list") || argc == 1) {
        cout << "Scenarios (use --scenario N or part of the name):\n";
        for (size_t i = 0; i < sc.size(); ++i) cout << "  " << i + 1 << ". " << sc[i].name << "\n";
        cout << "\nExample:\n  route_cli --from 40.7024679,-73.8159391 --to 40.7279178,-73.8326211 --scenario " << sc.size() << "\n  (lat,lon order, like Google Maps; or use --from-node ID --to-node ID)\n";
        return 0;
    }
    string want = arg(argc, argv, "--scenario", "1"); int si = -1;
    if (!want.empty() && all_of(want.begin(), want.end(), ::isdigit)) si = stoi(want) - 1;
    else for (size_t i = 0; i < sc.size(); ++i) if (sc[i].name.find(want) != string::npos) { si = i; break; }
    if (si < 0 || si >= (int)sc.size()) throw runtime_error("Unknown scenario '" + want + "'. Use --list.");

    // Endpoints: lat,lon (snapped to nearest connected road node) or explicit node ids.
    vector<char> ok = largestScc(g); int start, goal; double a, b;
    auto endpoint = [&](const string& ll, const string& nid, const char* label) {
        if (!nid.empty()) { int k = stoi(nid); if (k < 0 || k >= (int)nodes.size() || !ok[k]) throw runtime_error(string(label) + " node is invalid or not in the connected network."); return k; }
        if (!parseLatLon(ll, a, b)) throw runtime_error(string("Give --") + label + " lat,lon (e.g. 40.7024,-73.8159) or --" + label + "-node ID.");
        int k = nearest(nodes, ok, a, b);
        cout << label << ": snapped to node " << k << " (" << fixed << setprecision(1) << distanceMeters(nodes[k], {b, a}) << " m from your point)\n";
        return k; };
    start = endpoint(arg(argc, argv, "--from"), arg(argc, argv, "--from-node"), "from");
    goal = endpoint(arg(argc, argv, "--to"), arg(argc, argv, "--to-node"), "to");
    auto where = [&](int k) { string l = labelOf(k); if (!l.empty()) return l; double bd = INF; int bj = -1;
        for (int j = 0; j < (int)nodes.size(); ++j) if (ok[j] && !incident[j].empty()) { double d = distanceMeters(nodes[j], nodes[k]); if (d < bd) { bd = d; bj = j; } }
        l = bj < 0 ? "unnamed road" : labelOf(bj); if (l.rfind("On ", 0) == 0) l = l.substr(3); return "Near " + l; };
    cout << "\nStart: " << where(start) << "\nEnd:   " << where(goal) << "\n";
    if (start == goal) throw runtime_error("Start and end snap to the same node; choose points farther apart.");

    // Apply the chosen scenario's measured speeds to matched edges; maxMph keeps the A* heuristic admissible.
    double maxMph = 8;
    for (auto& adj : g) for (auto& e : adj) { auto it = sc[si].mph.find(e.link); if (e.link && it != sc[si].mph.end()) e.mph = it->second; maxMph = max(maxMph, e.mph); }
    int reps = max(1, stoi(arg(argc, argv, "--reps", "20")));
    cout << "\nScenario: " << sc[si].name << "\nHistorical speeds / local roads estimated / not for navigation\n\n";
    const char* names[] = {"BFS", "Dijkstra", "A*"}; Result r[3];
    cout << left << setw(10) << "Algorithm" << right << setw(10) << "Minutes" << setw(9) << "Miles" << setw(8) << "Edges" << setw(12) << "Processed" << setw(12) << "Mean us" << "\n";
    for (int m = 0; m < 3; ++m) {
        r[m] = route(g, nodes, start, goal, m, maxMph);
        if (r[m].path.empty()) throw runtime_error("No route found.");
        auto t0 = chrono::steady_clock::now(); volatile double sink = 0;
        for (int i = 0; i < reps; ++i) sink = route(g, nodes, start, goal, m, maxMph).seconds;
        (void)sink;
        double us = chrono::duration<double, micro>(chrono::steady_clock::now() - t0).count() / reps;
        double len = 0; for (size_t j = 1; j < r[m].path.size(); ++j) len += distanceMeters(nodes[r[m].path[j-1]], nodes[r[m].path[j]]);
        cout << left << setw(10) << names[m] << right << fixed << setprecision(2) << setw(10) << r[m].seconds / 60 << setw(9) << len / 1609.344
             << setw(8) << r[m].path.size() - 1 << setw(12) << r[m].explored << setw(12) << setprecision(1) << us << "\n";
    }
    bool pass = fabs(r[1].seconds - r[2].seconds) < 1e-6 && r[1].seconds <= r[0].seconds + 1e-6;
    cout << "\nDijkstra/A* agreement check: " << (pass ? "PASS" : "FAIL") << "\n";

    // Turn-by-turn street list for the Dijkstra route (consecutive edges on the same street are merged).
    cout << "\nDirections (Dijkstra route):\n";
    { string cur; double m = 0, s = 0; int step = 0;
      auto flush = [&]() { if (cur.empty()) return; ostringstream d; if (m < 305) d << (int)round(m * 3.281 / 10) * 10 << " ft"; else d << fixed << setprecision(2) << m / 1609.344 << " mi";
          cout << "  " << ++step << ". " << cur << " - " << d.str() << ", " << fixed << setprecision(1) << s / 60 << " min\n"; };
      for (size_t j = 1; j < r[1].path.size(); ++j) {
          const Edge* best = nullptr; double bt = INF;
          for (const Edge& e : g[r[1].path[j-1]]) if (e.to == r[1].path[j]) { double tt = e.meters / (e.mph * MPS); if (tt < bt) { bt = tt; best = &e; } }
          string nm = best->name >= 0 ? streets[best->name] : "Ramp / unnamed road";
          if (nm != cur) { flush(); cur = nm; m = s = 0; }
          m += best->meters; s += bt; }
      flush(); }
    cout << fixed << setprecision(2);
    string out = arg(argc, argv, "--out", "cli_route");
    ofstream csv(out + ".csv"), gj(out + ".geojson");
    csv << "algorithm,step,node_id,longitude,latitude\n" << fixed << setprecision(7);
    gj << fixed << setprecision(7) << "{\"type\":\"FeatureCollection\",\"features\":[";
    for (int m = 0; m < 3; ++m) {
        gj << "{\"type\":\"Feature\",\"properties\":{\"algorithm\":\"" << names[m] << "\",\"minutes\":" << setprecision(3) << r[m].seconds / 60 << setprecision(7)
           << ",\"scenario\":\"" << sc[si].name << "\"},\"geometry\":{\"type\":\"LineString\",\"coordinates\":[";
        for (size_t j = 0; j < r[m].path.size(); ++j) { const Node& p = nodes[r[m].path[j]];
            csv << names[m] << ',' << j << ',' << r[m].path[j] << ',' << p.lon << ',' << p.lat << '\n';
            gj << (j ? "," : "") << '[' << p.lon << ',' << p.lat << ']'; }
        gj << "]}}" << (m < 2 ? "," : "");
    }
    for (auto [k, label] : {pair<int,const char*>{start, "start"}, {goal, "end"}})
        gj << ",{\"type\":\"Feature\",\"properties\":{\"name\":\"" << label << "\"},\"geometry\":{\"type\":\"Point\",\"coordinates\":[" << nodes[k].lon << ',' << nodes[k].lat << "]}}";
    gj << "]}\n";
    if (flag(argc, argv, "--open")) {
        fs::path page = arg(argc, argv, "--planner");
        if (page.empty()) for (fs::path c : {dir / ".." / "docs" / "Route_Planner.html", fs::path("docs") / "Route_Planner.html"}) if (fs::exists(c)) { page = c; break; }
        if (page.empty() || !fs::exists(page)) cerr << "Cannot find Route_Planner.html (run `make run` or pass --planner FILE); not opening a browser.\n";
        else {
            string path = fs::weakly_canonical(fs::absolute(page)).generic_string(), enc;
            for (char ch : path) enc += ch == ' ' ? string("%20") : string(1, ch);
            ostringstream url; url << "file://" << (enc[0] == '/' ? "" : "/") << enc << fixed << setprecision(7)
                << "#s=" << nodes[start].lat << ',' << nodes[start].lon << "&g=" << nodes[goal].lat << ',' << nodes[goal].lon << "&sc=" << si + 1;
#ifdef _WIN32
            string cmd = "start \"\" \"" + url.str() + "\"";
#elif defined(__APPLE__)
            string cmd = "open \"" + url.str() + "\"";
#else
            string cmd = "xdg-open \"" + url.str() + "\" >/dev/null 2>&1 &";
#endif
            cout << "Opening " << url.str() << "\n";
            if (system(cmd.c_str()) != 0) cerr << "Could not launch a browser; open the URL above by hand.\n";
        }
    }
    cout << "Wrote " << out << ".csv and " << out << ".geojson (drag the .geojson onto geojson.io to see it)\n";
    return pass ? 0 : 1;
} catch (const exception& e) { cerr << "Error: " << e.what() << "\n"; return 1; }
