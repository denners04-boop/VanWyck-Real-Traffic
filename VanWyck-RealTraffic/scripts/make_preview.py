import csv,json,html,sys
from pathlib import Path
from collections import defaultdict
root=Path(sys.argv[1] if len(sys.argv)>1 else 'data').resolve()
geo=json.loads((root/'export.geojson').read_text()); data=list(csv.DictReader((root/'route_results.csv').open())); paths=defaultdict(list)
def xy(lon,lat):return ((float(lon)+73.85)*850/.055,(40.735-float(lat))*700/.060)
def points(seq):return ' '.join(f'{x:.1f},{y:.1f}' for x,y in (xy(*p[:2]) for p in seq))
for r in csv.DictReader((root/'route_coordinates.csv').open()):paths[(r['scenario'],r['algorithm'])].append((r['longitude'],r['latitude']))
background=[]
for f in geo['features']:
 if f['geometry']['type']!='LineString':continue
 big=f['properties'].get('highway') in ['motorway','trunk'];background.append(f'<polyline points="{points(f["geometry"]["coordinates"])}" fill="none" stroke="{"#a8b4c2" if big else "#dbe1e6"}" stroke-width="{2 if big else .65}"/>')
FRIENDLY={'00:00-05:59':'Overnight (12-6 AM), average traffic','06:00-11:59':'Morning (6 AM-12 PM), average traffic','12:00-17:59':'Afternoon (12-6 PM), average traffic','18:00-23:59':'Evening (6 PM-12 AM), average traffic','2025-12-01T00:03:10.000':'Light-traffic sample (late night)','2025-12-01T07:58:11.000':'Heavy-traffic sample (morning rush)'}
scenarios=list(dict.fromkeys(r['scenario'] for r in data)); default=scenarios[-1]
colors={'BFS':'#c86b1e','Dijkstra':'#1767af','A*':'#23834e'}
options=''.join(f'<option value="{i}" {"selected" if sc==default else ""}>{html.escape(FRIENDLY.get(sc,sc))}</option>' for i,sc in enumerate(scenarios))
routegroups=[]
for i,sc in enumerate(scenarios):
 for j,a in enumerate(colors):
  routegroups.append(f'<polyline id="r{i}_{j}" points="{points(paths[(sc,a)])}" fill="none" stroke="{colors[a]}" stroke-width="{2.6 if j==2 else 5}" {"stroke-dasharray=\"7 5\"" if j==2 else ""} stroke-linejoin="round" stroke-linecap="round" style="display:none"/>')
labels=[]
for label,p in [('Start: Jamaica Ave',paths[(default,'BFS')][0]),('Goal: Jewel Ave',paths[(default,'BFS')][-1])]:
 x,y=xy(*p);labels.append(f'<circle cx="{x}" cy="{y}" r="5" fill="#17202a" stroke="white" stroke-width="2"/><text x="{x+9}" y="{y-9}" font-size="12" font-weight="bold" paint-order="stroke" stroke="white" stroke-width="3">{label}</text>')
controls=''.join(f'<label style="color:{colors[a]}"><input type="checkbox" id="c{j}" checked onchange="update()">{a} <span id="v{j}"></span></label>' for j,a in enumerate(colors))
head='''<!doctype html><meta charset="utf-8"><title>Van Wyck — historical traffic routing</title><style>body{font:16px system-ui;margin:24px auto;max-width:940px;padding:0 16px;color:#192637}h1{font-size:24px;margin:0}label{margin-right:20px}svg{width:100%;background:#f8fafb;border:1px solid #d8dfe5}small{color:#465564}p{line-height:1.5}select{font:inherit;padding:6px;max-width:100%}table{border-collapse:collapse;width:100%}td,th{padding:8px;border-bottom:1px solid #ddd;text-align:left}</style>'''
js='''<script>const data=DATA;const scenarios=SCENARIOS;function update(){let s=Number(document.getElementById('scenario').value);let a=data.filter(r=>r.scenario===scenarios[s]);for(let i=0;i<scenarios.length;i++)for(let j=0;j<3;j++)document.getElementById('r'+i+'_'+j).style.display=(i===s&&document.getElementById('c'+j).checked)?'':'none';for(let j=0;j<3;j++)document.getElementById('v'+j).textContent=Number(a[j].estimated_minutes).toFixed(2)+' min';document.getElementById('results').innerHTML=a.map(r=>'<tr><td>'+r.algorithm+'</td><td>'+Number(r.estimated_minutes).toFixed(2)+'</td><td>'+r.processed_nodes+'</td><td>'+Number(r.mean_microseconds).toFixed(2)+'</td></tr>').join('');}update();</script>'''.replace('DATA',json.dumps(data)).replace('SCENARIOS',json.dumps(scenarios))
page=head+'<h1>Jamaica–Van Wyck | Historical traffic route comparison</h1><p>295,139 uploaded NYC DOT records; 263,476 positive readings. <b>Historical highway speeds applied to approximately matched road edges; local-road times are estimates.</b> Not live traffic or a navigation product.</p><p><label for="scenario">Traffic scenario:</label><select id="scenario" onchange="update()">'+options+'</select></p><p>'+controls+'</p><svg viewBox="0 0 850 700" xmlns="http://www.w3.org/2000/svg">'+''.join(background+routegroups+labels)+'</svg><table><thead><tr><th>Algorithm</th><th>Modeled minutes</th><th>Nodes processed</th><th>Mean microseconds</th></tr></thead><tbody id="results"></tbody></table><p><small>© OpenStreetMap contributors, ODbL. <a href="https://www.openstreetmap.org/copyright">Attribution</a>. Traffic: <a href="https://data.cityofnewyork.us/d/i4gi-tjb9">NYC DOT Traffic Speeds</a>. The graph is derived from shared coordinates; turn restrictions and link matching are not fully verified. A* and Dijkstra may overlap.</small></p>'+js
(root/'Map_Preview.html').write_text(page,encoding='utf-8')
