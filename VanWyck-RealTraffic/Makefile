CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
PY       ?= python3
DATA     := data
BIN      := build

.PHONY: all run clean check planner route open
all: $(BIN)/data_analysis $(BIN)/route_demo $(BIN)/route_cli

$(BIN)/%: src/%.cpp
	@mkdir -p $(BIN)
	$(CXX) $(CXXFLAGS) $< -o $@

# Full pipeline. Needs data/VanWyck_Traffic_Data.csv (see: python scripts/download_data.py)
run: all
	$(PY) scripts/convert_map.py $(DATA)
	cd $(DATA) && ../$(BIN)/data_analysis VanWyck_Traffic_Data.csv
	cd $(DATA) && ../$(BIN)/route_demo
	$(PY) scripts/make_preview.py $(DATA)
	$(PY) scripts/make_route_planner.py $(DATA) docs/Route_Planner.html

check:
	$(PY) scripts/independent_check.py $(DATA)

clean:
	rm -rf $(BIN)

# Rebuild only the interactive planner (needs `pip install networkx` and a prior `make run`)
planner:
	$(PY) scripts/make_route_planner.py $(DATA) docs/Route_Planner.html

# Route between any two points, e.g.:
#   make route ARGS='--from 40.7024679,-73.8159391 --to 40.7279178,-73.8326211 --scenario 7'
route: $(BIN)/route_cli
	$(BIN)/route_cli $(ARGS)

# Build/run everything and open the map in your browser
open:
	$(PY) run.py
