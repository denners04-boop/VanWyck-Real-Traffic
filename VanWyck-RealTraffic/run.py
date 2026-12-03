#!/usr/bin/env python3
"""One command to run the whole project and pop the map open in your browser.

    python run.py            # build, run C++, rebuild map, open Route_Planner.html
    python run.py --no-open  # same, but don't launch a browser
    python run.py --open-only  # just open the map (no compiler or data needed)

Needs: g++ and the traffic CSV at data/VanWyck_Traffic_Data.csv (see README).
Optional: pip install networkx (to rebuild the map page; otherwise the
already-built docs/Route_Planner.html is opened).
"""
import os, shutil, subprocess, sys, webbrowser
from pathlib import Path

ROOT = Path(__file__).resolve().parent
DATA, BUILD, PAGE = ROOT / "data", ROOT / "build", ROOT / "docs" / "Route_Planner.html"
EXE = ".exe" if os.name == "nt" else ""
args = set(sys.argv[1:])

def run(cmd, cwd=ROOT):
    print("\n$", " ".join(str(c) for c in cmd), flush=True)
    subprocess.run([str(c) for c in cmd], cwd=cwd, check=True)

def open_map():
    if not PAGE.exists(): sys.exit(f"{PAGE} not found.")
    print(f"\nOpening {PAGE}")
    webbrowser.open(PAGE.as_uri())

if "--open-only" in args:
    open_map(); sys.exit(0)

csv_path = DATA / "VanWyck_Traffic_Data.csv"
if not csv_path.exists():
    print(f"Missing {csv_path.name} (34 MB, not stored on GitHub).")
    print("Copy it into data/ or run: python scripts/download_data.py")
    if PAGE.exists() and "--no-open" not in args:
        print("Opening the already-built map instead.")
        open_map()
    sys.exit(1)

cxx = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
if not cxx: sys.exit("No C++ compiler found. Install g++ (see README), or use: python run.py --open-only")
BUILD.mkdir(exist_ok=True)
for name in ("data_analysis", "route_demo", "route_cli"):
    run([cxx, "-std=c++17", "-O2", ROOT / "src" / f"{name}.cpp", "-o", BUILD / (name + EXE)])

py = sys.executable
run([py, ROOT / "scripts" / "convert_map.py", DATA])
run([BUILD / ("data_analysis" + EXE), csv_path.name], cwd=DATA)   # programs read files from data/
run([BUILD / ("route_demo" + EXE)], cwd=DATA)
run([py, ROOT / "scripts" / "make_preview.py", DATA])
try:
    import networkx  # noqa: F401
    run([py, ROOT / "scripts" / "make_route_planner.py", DATA, PAGE])
except ImportError:
    print("\n(networkx not installed: keeping the existing docs/Route_Planner.html. pip install networkx to rebuild it.)")

print("\nDone. For a custom route, e.g.:")
print(f"  {BUILD / ('route_cli' + EXE)} --from 40.7024679,-73.8159391 --to 40.7279178,-73.8326211 --scenario 7 --open")
if "--no-open" not in args: open_map()
