#include "rayman2fix/dreamcast_butterflies.hpp"
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace r2fix::butterflies;
void check(bool ok,const char* why) { if(!ok)throw std::runtime_error(why); }
bool close(float a,float b) { return std::abs(a-b)<.0001f; }

int main() {
    // Replay the contiguous GOG fields across a mapmonde -> Learn_10 load.
    struct Engine { std::uint8_t mode; char current[30],destination[30]; };
    auto active=[](const Engine& engine) {
        SceneSnapshot scene{};
        static_assert(sizeof(scene)==31);
        std::memcpy(&scene,&engine,sizeof(scene));
        return scene.active();
    };
    check(!active({9,"mapmonde","Learn_10"}),"world map has no cave");
    check(!active({5,"Learn_10","Learn_10"}),"do not render while loading");
    check(active({9,"Learn_10","Learn_10"}),"world-map replay retains destination");
    check(active({9,"Learn_10","learn_10$1"}),"retained destination with entry suffix");
    check(active({9,"LEARN_10",""}),"first visit with empty destination");
    check(!active({6,"Learn_10","mapmonde"}),"stop on departure");
    check(!active({9,"learn_100",""}),"exact scene name only");
    Engine broken{9,"",""};
    std::memset(broken.current,'x',sizeof(broken.current));
    check(!active(broken),"unterminated name");
    check(!nearby({29,298,-8}) && !nearby({26,108,26}),"exclude opening and finale");
    check(!nearby({std::numeric_limits<float>::quiet_NaN(),170,-7}),"bad player");
    for(const auto& patch:cave) {
        check(nearby(patch.home),"anchors in cave");
        check(approaches(patch,patch.home+Vec{0,0,20}),"XY distance");
        check(!approaches(patch,patch.home+Vec{patch.radius+.01f,0,0}),"individual radius");
    }
    check(!approaches(Patch{{0,0,0},10},{10,0,0}),"strict comparison");
    Swarm s;
    check(s.step({21,199,-8},0)==0,"no early takeoff");
    unsigned all=0,steps=0;
    for(int y=198;y>=155;y--) {
        unsigned mask=s.step({21,float(y),-8},std::uint32_t(199-y)*40u);
        check((all&mask)==0,"trigger only once");
        if(mask)++steps;
        all|=mask;
    }
    check(steps>=3 && all!=1023,"approach launches local groups in stages");
    for(auto& p:cave)all|=s.step(p.home,2000);
    check(all==1023,"every group can launch");
    Swarm test;
    const auto home=cave[0].home;
    test.step(home,0xfffffff0u);
    test.step(home,0x22u);
    check(close(test.flights[0].age,.05f),"tick wrap");
    test.suspend();
    test.step(home,0x55u);
    check(close(test.flights[0].age,.05f),"pause");
    test.step(home,2000);
    check(close(test.flights[0].age,.05f),"large gap");
    for(unsigned now=2020;now<=7000;now+=20) {
        test.step(home,now);
        for(unsigned j=0;j<2;j++) {
            auto b=pose(test,0,j);
            check(finite(b.centre) && b.centre.z>=home.z-.15f,"finite, above floor");
            if(now==3000)check(b.centre.z>home.z+1.5f,"climbs on approach");
            if(now==7000)check(b.span==0,"departed");
        }
    }
    Swarm a,b;
    for(unsigned i=0;i<=1000;i+=50)a.step(home,i);
    for(unsigned i=0;i<=1000;i+=10)b.step(home,i);
    check(close(pose(a,0,1).centre.z,pose(b,0,1).centre.z),"independent of framerate");
    Camera cam{{-13,-8,194},{{1,0,0},{0,0,-1},{0,-1,0}},540,540,512,384,.1f};
    check(cam.valid(),"orthonormal camera");
    Vec out;
    check(cam.project({13,174,-8},out) && close(out.x,512) && close(out.y,384) &&
          close(out.z,.0125f),"perspective centre and reciprocal depth");
    check(!cam.project({13,195,-8},out),"behind camera");
    unsigned submitted=0;
    for(unsigned i=0;i<cave.size();i++)for(unsigned j=0;j<2;j++)
        mesh(pose(Swarm{},i,j),[&](Point p,Point q,Point r) {
            for(Point v:{p,q,r}) {
                check(cam.project(v.p,out),"visible geometry");
                check(out.x>0 && out.x<1024 && out.y>0 && out.y<768,"inside viewport");
            }
            ++submitted;
        });
    check(submitted==360,"bounded paired wing geometry");
    cam.axis[0]=cam.axis[1];
    check(!cam.valid(),"reject degenerate matrix");
    std::cout<<"Learn_10 butterfly flight and projection passed\n";
}
