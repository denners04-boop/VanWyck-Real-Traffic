"""Build docs/Route_Planner.html: an interactive, offline route planner.

Click a START and an END anywhere on the Van Wyck / Jamaica map. BFS, Dijkstra
and A* then run IN THE BROWSER on the same OSM-derived graph as the C++ code,
using historical DOT speeds on the matched Van Wyck edges.

Usage:  python scripts/make_route_planner.py [data_dir] [output_html]
Needs:  data/nodes.tsv, data/edges.tsv, data/VanWyck_Route_Weights.csv
        (run `make run` first). If data/VanWyck_Traffic_Data.csv exists, the two
        real-day snapshots are added as extra scenarios.
Needs:  pip install networkx  (only to keep the largest connected road network,
        so clicks never land on dead-end fragments with no route).
"""
import csv, json, sys
from pathlib import Path
import networkx as nx

d = Path(sys.argv[1] if len(sys.argv) > 1 else "data")
out = Path(sys.argv[2] if len(sys.argv) > 2 else "docs/Route_Planner.html")
LINKS = ("4616259", "4616272", "4616298")
SNAPSHOTS = ("2025-12-01T00:03:10.000", "2025-12-01T07:58:11.000")
# Friendly names shown to people (no dates or raw time stamps)
BAND_NAMES = {"00:00-05:59": "Overnight (12-6 AM), average traffic",
              "06:00-11:59": "Morning (6 AM-12 PM), average traffic",
              "12:00-17:59": "Afternoon (12-6 PM), average traffic",
              "18:00-23:59": "Evening (6 PM-12 AM), average traffic"}
SNAP_NAMES = {SNAPSHOTS[0]: "Light-traffic sample (late night)",
              SNAPSHOTS[1]: "Heavy-traffic sample (morning rush)"}

lat, lon = {}, {}
for r in csv.DictReader((d / "nodes.tsv").open(), delimiter="\t"):
    lon[int(r["id"])], lat[int(r["id"])] = float(r["longitude"]), float(r["latitude"])

# Same direction + latitude-interval rule as link() in src/route_demo.cpp
def link(a, b):
    m = (lat[a] + lat[b]) / 2
    if 40.7024204 <= m <= 40.7279205: return 3 if lat[b] > lat[a] else 1   # 4616298 N / 4616259 S
    if 40.67445 <= m < 40.7024204 and lat[b] < lat[a]: return 2           # 4616272 S
    return 0
CODE = {1: LINKS[0], 2: LINKS[1], 3: LINKS[2]}

def norm(n):  # OSM splits one expressway into "...", "... East", "... West"
    n = n.strip()
    return "Van Wyck Expressway" if n.startswith("Van Wyck Expressway") else n
edges = []
for r in csv.DictReader((d / "edges.tsv").open(), delimiter="\t"):
    u, v = int(r["from"]), int(r["to"])
    edges.append((u, v, float(r["meters"]), float(r["mph"]),
                  link(u, v) if int(r["vanwyck_motorway"]) else 0, norm(r["road_name"])))

G = nx.DiGraph(); G.add_edges_from((e[0], e[1]) for e in edges)
keep = max(nx.strongly_connected_components(G), key=len)
idx = {n: i for i, n in enumerate(sorted(keep))}
nodes = [[round(lon[n], 6), round(lat[n], 6)] for n in sorted(keep)]
# Street names (OSM has no house numbers, so "address" = nearest cross streets)
street = sorted({e[5] for e in edges if e[5] and e[0] in keep and e[1] in keep})
sid = {n: i for i, n in enumerate(street)}
E = [[idx[u], idx[v], round(m, 2), mph, c, sid.get(nm, -1)]
     for u, v, m, mph, c, nm in edges if u in keep and v in keep]
inc = [set() for _ in nodes]
for u, v, _, _, _, k in E:
    if k >= 0: inc[u].add(k); inc[v].add(k)
def rank(k): return (0 if "Van Wyck" in street[k] else 1, street[k])
def label(i):
    ks = sorted(inc[i], key=rank)[:2]
    return " & ".join(street[k] for k in ks) if len(ks) == 2 else ("On " + street[ks[0]] if ks else "")
labels = [label(i) for i in range(len(nodes))]
named = [i for i, l in enumerate(labels) if l]
for i, l in enumerate(labels):            # ramps etc. with no name: borrow the closest named node
    if not l:
        j = min(named, key=lambda k: (nodes[k][0]-nodes[i][0])**2 + (nodes[k][1]-nodes[i][1])**2)
        labels[i] = "Near " + labels[j].removeprefix("On ")
places, seen = [], set()                   # searchable intersections (two or more streets meet)
for i in range(len(nodes)):
    if len(inc[i]) >= 2 and labels[i] not in seen:
        seen.add(labels[i]); places.append([labels[i], i])
places.sort()

scen = {}  # name -> {code: mph}
for r in csv.DictReader((d / "VanWyck_Route_Weights.csv").open()):
    scen.setdefault(BAND_NAMES[r["time_band"]], {})[r["link_id"]] = float(r["mean_speed_mph"])
tf = d / "VanWyck_Traffic_Data.csv"
if tf.exists():
    snap = {}
    with tf.open(encoding="utf-8") as f:
        for line in f:
            p = line.split(",")
            if len(p) > 4 and p[2] in SNAPSHOTS and p[0] in LINKS:
                try:
                    if float(p[3]) > 0 and float(p[4]) > 0: snap.setdefault(p[2], {})[p[0]] = float(p[3])
                except ValueError: pass
    for t in SNAPSHOTS:
        if len(snap.get(t, {})) == 3: scen[SNAP_NAMES[t]] = snap[t]
scenarios = [{"name": "Speed limits only (no traffic data)", "speeds": {}}] + \
            [{"name": k, "speeds": v} for k, v in scen.items()]
# convert link ids to codes 1..3
for s in scenarios:
    s["speeds"] = {str(c): s["speeds"][CODE[c]] for c in (1, 2, 3) if CODE[c] in s["speeds"]}

defaults = [int(x) for x in (d / "endpoints.txt").read_text().split()]
data = {"nodes": nodes, "edges": E, "streets": street, "labels": labels, "places": places, "scenarios": scenarios,
        "start": idx.get(defaults[0]), "goal": idx.get(defaults[1])}

TEMPLATE = (Path(__file__).parent / "route_planner_template.html").read_text(encoding="utf-8")
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(TEMPLATE.replace("/*DATA*/null", json.dumps(data, separators=(",", ":"))), encoding="utf-8")
print(f"{len(nodes)} nodes, {len(E)} edges, {len(scenarios)} scenarios -> {out}")
