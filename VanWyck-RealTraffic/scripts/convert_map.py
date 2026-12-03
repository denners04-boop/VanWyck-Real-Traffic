"""Convert Overpass Turbo GeoJSON lines to an approximate directed road graph.
Requires Python 3 only. Uses exact shared coordinates, not original OSM node IDs.
"""
import json, math, csv, pathlib, re, sys
P=pathlib.Path(sys.argv[1] if len(sys.argv)>1 else 'data').resolve()
D=json.loads((P/'export.geojson').read_text(encoding='utf-8'))
coords=[]; lookup={}; edges=[]; excluded=0
fallback={'motorway':50,'motorway_link':25,'trunk':35,'trunk_link':25,'primary':25,'primary_link':20,'secondary':25,'secondary_link':20,'tertiary':25,'tertiary_link':20,'residential':25,'unclassified':25}
def node(p):
    key=tuple(p[:2]);
    if key not in lookup: lookup[key]=len(coords); coords.append(key)
    return lookup[key]
def distance(a,b):
    lon1,lat1,lon2,lat2=map(math.radians,(*a,*b)); x=math.sin((lat2-lat1)/2)**2+math.cos(lat1)*math.cos(lat2)*math.sin((lon2-lon1)/2)**2
    return 6371000*2*math.asin(min(1,math.sqrt(x)))
for f in D['features']:
    t=f['properties']; h=t.get('highway',''); geom=f['geometry'];
    if h not in fallback or geom['type']!='LineString': continue
    if any(t.get(k) in {'no','private','destination','customers','delivery','agricultural','forestry'} for k in ('access','vehicle','motor_vehicle','motorcar')): excluded+=1; continue
    m=re.fullmatch(r'(\d+) mph',t.get('maxspeed','')); mph=float(m[1]) if m else fallback[h]
    way=t.get('@id',''); name=t.get('name',''); congested=int(h=='motorway' and name=='Van Wyck Expressway'); direction=t.get('oneway', 'yes' if h=='motorway' or t.get('junction')=='roundabout' else 'no')
    for a,b in zip(geom['coordinates'],geom['coordinates'][1:]):
        u,v=node(a),node(b); meters=distance(coords[u],coords[v]);
        if not meters: continue
        row=(meters,mph,congested,way,name,'OSM speed limit' if m else 'assumed speed')
        if direction!='-1': edges.append((u,v,*row))
        if direction not in ('yes','1','true'): edges.append((v,u,*row))
with (P/'nodes.tsv').open('w',newline='',encoding='utf-8') as f:
    w=csv.writer(f,delimiter='\t'); w.writerow(['id','longitude','latitude']); w.writerows((i,*p) for i,p in enumerate(coords))
with (P/'edges.tsv').open('w',newline='',encoding='utf-8') as f:
    w=csv.writer(f,delimiter='\t'); w.writerow(['from','to','meters','mph','vanwyck_motorway','osm_way','road_name','speed_basis']); w.writerows(edges)
start=lookup[(-73.8159391,40.7024679)]
# A point on Jewel Avenue near the expressway. Both endpoints are actual exported coordinates.
goal=lookup[(-73.8326211,40.7279178)]
(P/'endpoints.txt').write_text(f'{start} {goal}\n',encoding='utf-8')
print(f'{len(D["features"])} ways; {excluded} restricted ways excluded; {len(coords)} nodes; {len(edges)} directed edges; start={start}; goal={goal}')
