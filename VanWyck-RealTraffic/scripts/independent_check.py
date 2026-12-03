"""Cross-check C++ Dijkstra times against NetworkX on the same graph.

Usage: python scripts/independent_check.py [data_dir]
Needs: pip install networkx   (and a prior `make run`)
This checks the code against a library, NOT against real-world travel times.
"""
import csv, sys
from pathlib import Path
import networkx as nx

d = Path(sys.argv[1] if len(sys.argv) > 1 else "data")
MPH = 0.44704
# Must match the C++ link() rule in route_demo.cpp
def link(lat_a, lat_b):
    m = (lat_a + lat_b) / 2
    if 40.7024204 <= m <= 40.7279205: return "4616298" if lat_b > lat_a else "4616259"
    if 40.67445 <= m < 40.7024204 and lat_b < lat_a: return "4616272"
    return ""

lat = {}
with (d / "nodes.tsv").open() as f:
    for r in csv.DictReader(f, delimiter="\t"): lat[int(r["id"])] = float(r["latitude"])
edges = []
with (d / "edges.tsv").open() as f:
    for r in csv.DictReader(f, delimiter="\t"):
        u, v = int(r["from"]), int(r["to"])
        lk = link(lat[u], lat[v]) if int(r["vanwyck_motorway"]) else ""
        edges.append((u, v, float(r["meters"]), float(r["mph"]), lk))
start, goal = map(int, (d / "endpoints.txt").read_text().split())

speeds = {}  # scenario -> {link: mph}
with (d / "VanWyck_Route_Weights.csv").open() as f:
    for r in csv.DictReader(f): speeds.setdefault(r["time_band"], {})[r["link_id"]] = float(r["mean_speed_mph"])
cpp = {}
with (d / "route_results.csv").open() as f:
    for r in csv.DictReader(f):
        if r["algorithm"] == "Dijkstra": cpp[r["scenario"]] = float(r["estimated_minutes"])

ok = True
for sc, sp in speeds.items():
    G = nx.DiGraph()
    for u, v, m, mph, lk in edges:
        w = m / (sp.get(lk, mph) * MPH)
        if not G.has_edge(u, v) or w < G[u][v]["weight"]: G.add_edge(u, v, weight=w)
    t = nx.dijkstra_path_length(G, start, goal) / 60
    good = abs(t - cpp[sc]) < 1e-3
    ok &= good
    print(f"{sc}: NetworkX {t:.6f} min, C++ {cpp[sc]:.6f} min: {'PASS' if good else 'FAIL'}")
sys.exit(0 if ok else 1)
