#include "Riders/Pose.h"
#include "Scenery/Layout.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <map>
using namespace moto;
static std::vector<float> buf;static std::string js;
static void P(const Place&p,float s,const V3&a,const V3&b,int pic){for(float f:{p.At.X,p.At.Y,p.At.Z,p.X.X,p.X.Y,p.X.Z,p.Y.X,p.Y.Y,p.Y.Z,p.Z.X,p.Z.Y,p.Z.Z,s,a.X,a.Y,a.Z,b.X,b.Y,b.Z,(float)pic})buf.push_back(f);}
int main(int n,char**v){Tuning T;for(auto&a:Tuning::Areas()){std::ifstream f(std::string(CONTENT_DIR)+"/Tuning/"+a+".ini");std::stringstream s;s<<f.rdbuf();T.Load(a,s.str());}
Track K(T);Land L(T,K);Layout Y(T,K,L);Race R(T,K);R.Watching=true;R.Line(5,"Pro");R.Now=Stage::Racing;float tt=n>1?atof(v[1]):0;
for(float t=0;t<tt;t+=1/60.f)R.Advance(1/60.f,{});if(n>2){auto&r=R.Riders[0];r.Doing=(Trick)atoi(v[2]);r.TrickAmount=1;}
Y.Move(30+tt,K.At(R.Riders[R.Order[0]].S,0,5),tt>1?1:0);
js="{\"ground\":[";long tris=0;auto wm=[&](const Mesh&m,bool f){char b[200];snprintf(b,200,"%s{\"o\":%zu,\"n\":%zu,",f?"":",",buf.size(),m.Points.size());js+=b;for(size_t i=0;i<m.Points.size();i++){for(float q:{m.Points[i].X,m.Points[i].Y,m.Points[i].Z,m.Normals[i].X,m.Normals[i].Y,m.Normals[i].Z,m.Colours[i].X,m.Colours[i].Y,m.Colours[i].Z,m.Worn[i],m.U[i],m.V[i]})buf.push_back(q);}
snprintf(b,200,"\"io\":%zu,\"in\":%zu}",buf.size(),m.Corners.size());js+=b;for(int c:m.Corners)buf.push_back(c);tris+=m.Corners.size()/3;};
bool f=true;for(auto&m:L.TrackPieces()){wm(m,f);f=false;}printf("track tris %ld\n",tris);for(auto&m:L.LandPieces())wm(m,false);printf("ground tris %ld\n",tris);
js+="],\"batches\":[";f=true;auto wb=[&](const std::string&m,int st,const std::vector<Copy>&c){char b[200];snprintf(b,200,"%s{\"m\":\"%s\",\"s\":%d,\"o\":%zu,\"n\":%zu}",f?"":",",m.c_str(),st,buf.size(),c.size());js+=b;f=false;for(auto&x:c)P(x.At,x.Size,x.Main,x.Second,x.Picture);printf("%s %zu\n",m.c_str(),c.size());};
for(auto&b:Y.Batches)wb(b.Model,(int)b.Made,b.Copies);for(auto&b:Y.Movers)if(b.Model!="Gate"&&b.Model!="FairCabin"&&b.Model!="Balloon"&&b.Model!="Boat")wb(b.Model,(int)b.Made,b.Copies);
for(const char*g:{"Gate","FairCabin","Balloon","Boat"}){std::vector<Copy> c;for(auto&b:Y.Movers)if(b.Model==g)c.push_back(b.Copies[0]);wb(g,0,c);}
std::vector<V3> col;for(auto&c:T.List("World","Colours","Bright"))col.push_back(Palette::Hex(c));
std::vector<Pose> ps;for(auto&r:R.Riders)ps.push_back(Arrange(r,R.BikeAt(r),tt));
for(int p=0;p<PartCount;p++){std::vector<Copy> c;for(size_t i=0;i<ps.size();i++){Copy q;q.At=ps[i].At[p];q.Main=col[i%10];q.Second=col[(i*3+4)%10==i%10?(i+5)%10:(i*3+4)%10];q.Picture=100+R.Riders[i].Number;c.push_back(q);}wb(PartModel(p),p>=PartNumberFront?9:0,c);}
js+="],\"riders\":[";f=true;for(int i:R.Order){auto&r=R.Riders[i];auto b=R.BikeAt(r);char s[300];snprintf(s,300,"%s{\"id\":%d,\"p\":[%f,%f,%f],\"x\":[%f,%f,%f],\"s\":%f,\"air\":%d,\"down\":%d,\"lean\":%f}",f?"":",",i,b.At.X,b.At.Y,b.At.Z,b.X.X,b.X.Y,b.X.Z,r.S,r.InAir,r.IsDown(),r.Lean);js+=s;f=false;}
js+="],\"mid\":[";for(int s=-165;s<K.Lap();s++){auto m=K.Middle(s);char b[200];snprintf(b,200,"%s[%f,%f,%f,%f,%f]",s==-165?"":",",m.At.X,m.At.Y,K.Ground(s,0),m.X.X,m.X.Y);js+=b;}js+="]}";
std::ofstream("scene.json")<<js;std::ofstream o("scene.bin",std::ios::binary);o.write((char*)buf.data(),buf.size()*4);printf("bytes %zu lamps %zu\n",buf.size()*4,Y.Lamps.size());for(auto&m:T.Missing())printf("missing %s\n",m.c_str());}
