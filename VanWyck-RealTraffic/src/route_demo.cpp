// AI-assisted educational prototype; road geometry from uploaded OpenStreetMap export.
// AI-assisted reference: measured historical speed inputs on approximately matched mainline edges; other road speeds estimated.
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <queue>
#include <algorithm>
#include <cmath>
#include <limits>
#include <functional>
#include <chrono>
#include <iomanip>
#include <stdexcept>
#include <map>
#include <array>
using namespace std;
struct Node {double lon,lat;};
struct Edge {int to; double meters,mph; bool vanwyck;};
using Graph=vector<vector<Edge>>;
struct Result {vector<int> path; double seconds; int explored;};
const double INF=numeric_limits<double>::infinity();
const double PI=3.14159265358979323846;
double distanceMeters(Node a,Node b){
    double p=a.lat*PI/180,q=b.lat*PI/180,d=(b.lon-a.lon)*PI/180;
    double x=pow(sin((q-p)/2),2)+cos(p)*cos(q)*pow(sin(d/2),2);
    return 6371000*2*asin(sqrt(min(1.0,x)));
}
double weight(const Edge& e,bool){return e.meters/(e.mph*0.44704);}
Result route(const Graph& graph,const vector<Node>& nodes,int start,int goal,int mode,bool congestion,double maxMph){
    int n=graph.size(), count=0; vector<double> dist(n,INF);vector<int> prev(n,-1);dist[start]=0;
    // BFS uses a FIFO queue; Dijkstra and A* use a minimum-priority queue.
    queue<int> fifo; using Pair=pair<double,int>; priority_queue<Pair,vector<Pair>,greater<Pair>> pq;
    auto h=[&](int u){return mode==2?distanceMeters(nodes[u],nodes[goal])/(maxMph*0.44704):0.0;};
    if(mode==0) fifo.push(start);else pq.push({h(start),start});
    while(mode==0?!fifo.empty():!pq.empty()){
        int u;
        if(mode==0){u=fifo.front();fifo.pop();}
        else {auto p=pq.top();pq.pop();u=p.second;if(p.first>dist[u]+h(u)+1e-8)continue;}
        ++count;if(u==goal)break;
        for(const Edge& e:graph[u]){
            double candidate=dist[u]+weight(e,congestion);
            // BFS visits once regardless of weight; other algorithms relax better costs.
            if(mode==0?isinf(dist[e.to]):candidate<dist[e.to]){
                dist[e.to]=candidate;prev[e.to]=u;
                if(mode==0)fifo.push(e.to);else pq.push({candidate+h(e.to),e.to});
            }
        }
    }
    vector<int> path;if(isfinite(dist[goal])){for(int u=goal;u!=-1;u=prev[u])path.push_back(u);reverse(path.begin(),path.end());}
    return {path,dist[goal],count};
}
int main(){try{
    ifstream nf("nodes.tsv"),ef("edges.tsv"),ep("endpoints.txt");if(!nf||!ef||!ep)throw runtime_error("Keep nodes.tsv, edges.tsv and endpoints.txt next to the program; run from that folder.");
    vector<Node> nodes;string line;getline(nf,line);int id;double lon,lat;
    while(getline(nf,line)){istringstream ss(line);if(!(ss>>id>>lon>>lat)||id!=(int)nodes.size())throw runtime_error("Bad node row");nodes.push_back({lon,lat});}
    Graph graph(nodes.size());getline(ef,line);int u,v,flag;double meters,mph,maxMph=8;size_t edgeCount=0;
    while(getline(ef,line)){istringstream ss(line);if(!(ss>>u>>v>>meters>>mph>>flag)||u<0||v<0||u>=int(nodes.size())||v>=int(nodes.size())||meters<=0||mph<=0)throw runtime_error("Bad edge row");graph[u].push_back({v,meters,mph,flag!=0});maxMph=max(maxMph,mph);++edgeCount;}
    int start,goal;if(!(ep>>start>>goal)||start<0||goal<0||start>=int(nodes.size())||goal>=int(nodes.size()))throw runtime_error("Bad endpoints");
    // Match only named Van Wyck motorway edges, using geographic interval and direction.
    // Boundaries are approximate, based on DOT link points and OSM study endpoints.
    auto link=[&](int from,const Edge& e)->string {
        if(!e.vanwyck)return "";
        double a=nodes[from].lat,b=nodes[e.to].lat,m=(a+b)/2;
        if(m>=40.7024204 && m<=40.7279205)return b>a?"4616298":"4616259";
        if(m>=40.67445 && m<40.7024204 && b<a)return "4616272";
        return "";
    };
    map<string,map<string,double>> speeds;
    ifstream wf("VanWyck_Route_Weights.csv"); if(!wf)throw runtime_error("Run data analysis first.");
    getline(wf,line);while(getline(wf,line)){
        istringstream ss(line);string l,b,c,speed,tt;
        if(getline(ss,l,',')&&getline(ss,b,',')&&getline(ss,c,',')&&getline(ss,speed,',')&&getline(ss,tt))speeds[b][l]=stod(speed);
    }
    // Two actual historical snapshots, same date: first valid reading and morning congestion.
    ifstream tf("VanWyck_Traffic_Data.csv");if(!tf)throw runtime_error("Missing traffic CSV");getline(tf,line);
    const string t1="2025-12-01T00:03:10.000",t2="2025-12-01T07:58:11.000";
    while(getline(tf,line)){
        if(line.find(t1)==string::npos && line.find(t2)==string::npos)continue;
        // The supplied link names contain no commas; fixed schema from this export.
        istringstream ss(line);string id,name,t,s,tt;
        if(getline(ss,id,',')&&getline(ss,name,',')&&getline(ss,t,',')&&getline(ss,s,',')&&getline(ss,tt,',')){
            double mph=stod(s),seconds=stod(tt);if(mph>0&&seconds>0&&(t==t1||t==t2))speeds[t][id]=mph;
        }
    }
    cout<<"OSM graph / historical DOT speed model / local roads estimated\n"<<"Graph: "<<nodes.size()<<" nodes, "<<edgeCount<<" directed edges\n";
    map<string,int> matched;for(int i=0;i<(int)graph.size();++i)for(auto& e:graph[i]){auto id=link(i,e);if(!id.empty())++matched[id];}
    for(auto& x:matched)cout<<"Approximate matched edges "<<x.first<<": "<<x.second<<"\n";
    ofstream out("route_results.csv"), paths("route_coordinates.csv"), mapping("matched_edges.csv");
    out<<"scenario,algorithm,estimated_minutes,edges,processed_nodes,mean_microseconds\n";
    paths<<"scenario,algorithm,step,node_id,longitude,latitude\n";
    mapping<<"from,to,link_id,meters\n";
    for(int i=0;i<(int)graph.size();++i)for(auto& e:graph[i]){auto id=link(i,e);if(!id.empty())mapping<<i<<','<<e.to<<','<<id<<','<<e.meters<<'\n';}
    const char* names[]={"BFS","Dijkstra","A*"};bool pass=true;
    for(auto& [scenario,byLink]:speeds){
        if(byLink.size()!=3)throw runtime_error("Missing measured speed for one or more segments: "+scenario);
        Graph weighted=graph;double upper=0;
        for(int i=0;i<(int)weighted.size();++i)for(auto& e:weighted[i]){auto id=link(i,e);if(byLink.count(id))e.mph=byLink.at(id);upper=max(upper,e.mph);}
        cout<<"\n"<<scenario<<"; northbound speed "<<byLink.at("4616298")<<" mph\n";
        Result r[3];
        for(int mode=0;mode<3;++mode){r[mode]=route(weighted,nodes,start,goal,mode,false,upper);if(r[mode].path.empty())throw runtime_error("No route between chosen points");
            auto t0=chrono::steady_clock::now();volatile double sink=0;for(int i=0;i<20;++i)sink=route(weighted,nodes,start,goal,mode,false,upper).seconds;
            double us=chrono::duration<double,micro>(chrono::steady_clock::now()-t0).count()/20;
            cout<<fixed<<setprecision(2)<<names[mode]<<": "<<r[mode].seconds/60<<" min; "<<r[mode].path.size()-1<<" edges; "<<r[mode].explored<<" processed; "<<us<<" us\n";
            out<<scenario<<','<<names[mode]<<','<<r[mode].seconds/60<<','<<r[mode].path.size()-1<<','<<r[mode].explored<<','<<us<<'\n';
            for(size_t j=0;j<r[mode].path.size();++j){int k=r[mode].path[j];paths<<scenario<<','<<names[mode]<<','<<j<<','<<k<<','<<fixed<<setprecision(7)<<nodes[k].lon<<','<<nodes[k].lat<<'\n';}
        }
        bool equal=abs(r[1].seconds-r[2].seconds)<1e-6 && r[1].seconds<=r[0].seconds+1e-6;pass&=equal;cout<<"Weighted route agreement/check: "<<(equal?"PASS":"FAIL")<<"\n";
    }return pass?0:1;
}catch(const exception& e){cerr<<e.what()<<'\n';return 1;}}
