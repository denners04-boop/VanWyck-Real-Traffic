"""Download NYC DOT Traffic Speeds records for the three Van Wyck links used here.

Source: https://data.cityofnewyork.us/d/i4gi-tjb9 (Socrata API, no key required
for light use). Writes data/VanWyck_Traffic_Data.csv with the columns the C++
code expects: link_id,link_name,data_as_of,speed,travel_time,status,borough

NOTE: not run in the original build environment (no internet there). If the
column names or API behaviour have changed, check the dataset page above.
"""
import csv, sys, time, urllib.parse, urllib.request
from pathlib import Path

LINKS = ("4616259", "4616272", "4616298")
URL = "https://data.cityofnewyork.us/resource/i4gi-tjb9.csv"
COLS = "link_id,link_name,data_as_of,speed,travel_time,status,borough"
PAGE = 50000
out = Path(sys.argv[1] if len(sys.argv) > 1 else "data") / "VanWyck_Traffic_Data.csv"
out.parent.mkdir(parents=True, exist_ok=True)

where = "link_id in (" + ",".join(f"'{l}'" for l in LINKS) + ")"
offset, total = 0, 0
with out.open("w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(COLS.split(","))
    while True:
        q = urllib.parse.urlencode({"$select": COLS, "$where": where,
                                    "$order": "data_as_of,link_id",
                                    "$limit": PAGE, "$offset": offset})
        with urllib.request.urlopen(f"{URL}?{q}", timeout=120) as r:
            rows = list(csv.reader(r.read().decode("utf-8").splitlines()))[1:]
        if not rows:
            break
        w.writerows(rows)
        total += len(rows); offset += PAGE
        print(f"{total} rows...", flush=True)
        time.sleep(0.5)
print(f"Saved {total} rows to {out}")
