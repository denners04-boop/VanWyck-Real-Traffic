# Jamaica–Van Wyck Historical Traffic Routing

CSCI 377 prototype comparing **BFS**, **Dijkstra** and **A\*** on a road graph of the Van Wyck Expressway corridor near Jamaica Avenue (Exit 6), Queens, NY, using historical NYC DOT speed data.

> **Disclosure:** AI-assisted reference implementation for team review and adaptation, not a claim of independently authored code. Distinguish it from each team member's own work when submitting.
>
> **Not for navigation.** Historical averages only, not live traffic. Local-road times are estimates, and the DOT-link-to-OSM-edge matching is approximate.

Team: MD (MJ) Mujakkir, Denise Feliz

## Results

**Interactive route planner:** open [`docs/Route_Planner.html`](docs/Route_Planner.html) in a browser (works offline). Click the map to set a **start**, then an **end** anywhere in the Jamaica / Van Wyck area. BFS, Dijkstra and A* run in the browser on the same graph as the C++ code, and the page shows each route plus modeled minutes, miles, edges, nodes visited and run time. Pick a traffic scenario by plain-English name (speed limits only, four time-of-day averages, or two real sample moments: a light late-night one and a heavy morning-rush one), swap start/end, and pan/zoom. It reproduces the C++ results for the default endpoints. To host it, enable GitHub Pages on the `docs/` folder.

[`docs/Map_Preview.html`](docs/Map_Preview.html) is the fixed comparison view for the C++ default start/end.

| Scenario | BFS | Dijkstra | A\* |
|---|---|---|---|
| Overnight (12–6 AM), average | 4.32 min | 4.23 min | 4.23 min |
| Morning (6 AM–12 PM), average | 5.28 min | 4.89 min | 4.89 min |
| Afternoon (12–6 PM), average | 5.81 min | 5.11 min | 5.11 min |
| Evening (6 PM–12 AM), average | 5.01 min | 4.77 min | 4.77 min |
| Heavy-traffic sample (morning rush) | 13.88 min | 5.94 min | 5.94 min |

BFS minimizes edge count and ignores weights, so it gets slower under congestion. Dijkstra and A\* agree on travel time, and A\* processes fewer nodes (e.g. 7,884 vs 14,262 in the morning snapshot). Full outputs are in [`results/`](results/); timings are machine-specific (20 repeated runs each).

## Route between any two points in C++

`src/route_cli.cpp` is the command-line version of the planner. Give it a start and end (latitude,longitude, like Google Maps) and a traffic scenario. It snaps each point to the nearest road, runs BFS, Dijkstra and A\*, and prints minutes, miles, edges, nodes processed and run time.

```bash
make run                                   # once, to build the graph and weights
build/route_cli --list                     # show scenarios
build/route_cli --from 40.7024679,-73.8159391 --to 40.7279178,-73.8326211 --scenario 7
build/route_cli --from-node 4867 --to-node 10339 --scenario "morning rush"   # or use node IDs
```

It also prints the start and end as nearest cross streets plus street-by-street directions, and writes `cli_route.csv` and `cli_route.geojson` (drag the `.geojson` onto [geojson.io](https://geojson.io) to see the routes). Options: `--data DIR`, `--out PREFIX`, `--reps N`. For the default endpoints it reproduces `route_demo` exactly (e.g. 13.88 min BFS, 5.94 min Dijkstra/A\* in the morning-rush sample).

## How it works

1. `scripts/convert_map.py` turns the OpenStreetMap export (`data/export.geojson`) into a directed graph: **18,566 nodes, 29,158 edges** (`nodes.tsv`, `edges.tsv`).
2. `src/data_analysis.cpp` loads **295,139** DOT rows, keeps **263,476** unique positive readings, and writes mean speed per link and 6-hour band (`VanWyck_Route_Weights.csv`).
3. `src/route_demo.cpp` applies those speeds to the matched Van Wyck edges (279 directed edges), keeps speed-limit or assumed speeds elsewhere, and runs the three algorithms (edge time = length / speed). It uses `vector<vector<Edge>>`, a FIFO queue for BFS, and priority queues for Dijkstra/A\*. The A\* heuristic is straight-line distance / maximum model speed.
4. `scripts/make_preview.py` builds the fixed HTML map, and `scripts/make_route_planner.py` (template: `scripts/route_planner_template.html`) builds the clickable planner. Only the largest connected road network is kept (16,973 of 18,566 nodes), so clicks can't land on dead-end fragments.

Complexity: BFS O(V+E); heap-based Dijkstra O((V+E) log V); A\* depends on the heuristic.

## Run it and pop the map open

```bash
python run.py                  # builds, runs the C++, rebuilds the map, opens it in your browser
python run.py --open-only      # just open the map (no compiler or data needed)
build/route_cli --from 40.7024679,-73.8159391 --to 40.7279178,-73.8326211 --scenario 7 --open
```

The last command runs the C++ router, then opens the map in your browser with that start, end and scenario already loaded. (`make open` does the same as `python run.py`.)

## Quick start

Requires `g++` (C++17) and Python 3.

```bash
git clone <your-repo-url> && cd VanWyck-RealTraffic
python scripts/download_data.py   # fetches ~34 MB CSV into data/ (see note below)
make run                          # build, convert map, analyze, route, regenerate preview
pip install networkx              # needed for the planner build and the check
make check                        # optional cross-check against NetworkX
```

Windows: use WSL, or MinGW `make`, or compile the two files in `src/` separately (they each have their own `main`) and run them from inside `data/`.

## Layout

```
src/        data_analysis.cpp, route_demo.cpp, route_cli.cpp
scripts/    convert_map.py, make_preview.py, make_route_planner.py (+ template), download_data.py, independent_check.py
data/       export.geojson (tracked); generated and downloaded files are git-ignored
results/    outputs from the original run
docs/       Route_Planner.html, Map_Preview.html, project description
```

## Data and limitations

- Traffic: [NYC DOT Traffic Speeds](https://data.cityofnewyork.us/d/i4gi-tjb9), three links (4616259, 4616272, 4616298). `status` is kept but not used to discard records, and a positive speed is not guaranteed reliable. 31,663 rows are invalid for this simple screen.
- `download_data.py` was written against the Socrata API but **not run** in the build environment. A fresh download will contain different rows than the original, so numbers may differ slightly. The two snapshot timestamps (2025-12-01) are hardcoded in `route_demo.cpp`. The original CSV is too large to commit comfortably (use Git LFS if you want it in the repo).
- Map: © OpenStreetMap contributors, [ODbL](https://www.openstreetmap.org/copyright). Node identity, turn restrictions and grade separation are not fully verified.
- The planner snaps your click to the nearest road node. The map data (OpenStreetMap) has street names but **no house numbers**, so each point is shown by its nearest cross streets (e.g. “Van Wyck Expressway & Jamaica Avenue”), not a postal address. You can type an intersection into the Start/End boxes, and the page and `route_cli` both list street-by-street directions. Routes ignore turn restrictions and signals. There are no street-name labels or base-map tiles, to keep it offline.
- Link matching uses direction and approximate midpoint-latitude intervals, not full map matching.
- The 295K observations are a load/filter/aggregate test, not 295K graph vertices. Rubric items such as million-record and insert/delete/sort/search tests still need professor clarification.
- Snapshots are illustrative, not representative of the year. No causal claim about construction is made.
- Tested with g++ on Linux; Windows not verified.

## License

Code: MIT (see `LICENSE`; change if your course requires otherwise). Map data: ODbL. Traffic data: NYC Open Data terms.
