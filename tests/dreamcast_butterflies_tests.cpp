#include "rayman2fix/butterfly_wings.hpp"
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace r2fix::butterflies;
void check(bool ok,const char* why) { if(!ok)throw std::runtime_error(why); }
bool close(float a,float b) { return std::abs(a-b)<.0001f; }

// A synthetic local bank exercises transitions without shipping any level data.
void test_butterfly_animation() {
    ButterflyAnimation bank;
    std::vector<unsigned char> data(ButterflyAnimation::file_size);
    const auto put16=[&](unsigned at,unsigned n){
        data[at]=static_cast<unsigned char>(n);
        data[at+1]=static_cast<unsigned char>(n>>8);
    };
    const auto putf=[&](unsigned at,float n){std::memcpy(data.data()+at,&n,sizeof(n));};
    check(!bank.decode(nullptr,0) && !bank.decode(data.data(),data.size()),"reject absent or blank bank");
    put16(0x30660+6,32767);
    putf(0x8578,1.f);
    put16(0x7530e,10688);
    put16(0x4dcc0+2,1);
    auto clip=[&](unsigned id,unsigned frames,unsigned key,unsigned n0,unsigned n1,
                  unsigned shape,unsigned stride,unsigned morph,unsigned count) {
        const unsigned h=0x1764+56*id;
        put16(h,30);put16(h+10,1);put16(h+12,2);put16(h+14,frames);
        put16(h+16,n0+n1);put16(h+36,count);put16(h+46,6964);put16(h+52,351+morph);
        for(unsigned j=0;j<2;++j) {
            const unsigned c=0x6de8c+16*(id*2+j),n=j?n1:n0;
            put16(c,n);put16(c+2,j+1);put16(c+6,18692+shape+j*stride);put16(c+12,24645+key);
            put16(0x7530eu+2*(shape+j*stride),10688);
            for(unsigned k=0;k<n;++k,++key) {
                const unsigned at=0x1066d8+36*key;
                putf(at+12,float(id*2+j+1));put16(at+16,k*(frames-1)/(n-1));
                put16(at+20,16810);put16(at+26,25347);
            }
        }
        for(unsigned w=0;w<count;++w) {
            const unsigned at=0x1c535c+8*(morph+w);
            data[at]=2;data[at+1]=50;put16(at+2,1+w%2);put16(at+4,w/2);
        }
    };
    clip(0,45,0,11,12,0,1,0,90);
    clip(3,49,149,26,33,228,48,162,36);
    clip(1,65,23,40,35,2,65,90,19);
    check(bank.decode(data.data(),data.size()),"valid paired animation bank");
    const auto idle=bank.sample(0,false,1.5f);
    check(idle.offset.x==1.f && idle.object==1 && idle.target==2 && idle.weight==.5f,"idle loop and wing shapes");
    check(bank.sample(1,true,48.f/30).offset.x==8.f,"take-off channel 2");
    check(bank.sample(0,true,49.f/30).offset.x==3.f,"first flight frame");
    check(bank.sample(0,true,114.f/30).offset.x==3.f,"repeat flight");
    check(bank.sample(1,true,120.f).offset.x==4.f,"no flight timeout");
    put16(0x1066d8+20,65535);
    check(!bank.decode(data.data(),data.size()) && bank.sample(0,false,0).offset.x==0.f,"invalid bank cannot reuse stale animation");
}

void test_wing_residency() {
    // Synthetic game memory, with no executable or level content.
    std::vector<unsigned char> data(0x160000);
    const auto put=[&](unsigned at,std::uint32_t n){std::memcpy(data.data()+at,&n,4);};
    constexpr unsigned base=0x10000,tx=0x130000,driver=0x140000;
    put(base+0x101660+330*4,2);
    put(base+0x102680+330*4,tx);
    put(tx,1);put(tx+16,driver);
    constexpr char name[]="textures_personnages\\divers\\popolopoi2_nz.tga";
    std::memcpy(data.data()+tx+0x46,name,sizeof(name));
    put(driver+20,3200);put(driver+24,3);put(driver+28,7);
    put(driver+32,3);put(driver+36,4);put(driver+40,11);
    for(auto at:{tx+0x1dc,tx+0x438,tx-0x1dc,tx+0x694}) {
        put(at-4,0x13);
        for(unsigned j=0;j<6;j++){
            const Vec v{(float(j%3)-1)*.8f,0,j<3?-.967f:.967f};
            std::memcpy(data.data()+at+j*sizeof(v),&v,sizeof(v));
        }
    }
    PcWings out{};
    const auto copy=[&](std::uintptr_t at,void* to,std::size_t n) {
        if(at>=data.size() || n>data.size()-at)return false;
        std::memcpy(to,data.data()+at,n);return true;
    };
    check(read_pc_wings(base,out,copy) && out.start==3200 && out.info[4]==0,"borrow native texture without a data pointer");
    put(tx,0);
    check(!read_pc_wings(base,out,copy),"unloaded texture");
    put(tx,1);put(driver+36,3);
    check(!read_pc_wings(base,out,copy),"wrong aspect");
    put(driver+36,4);put(tx+0x694-4,0);
    check(!read_pc_wings(base,out,copy),"mismatched level data");
    put(base+0x102680+330*4,0xfffffffcu);
    check(!read_pc_wings(base,out,copy),"bad texture pointer");
}

int main() {
    test_wing_residency();
    test_butterfly_animation();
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
    check(!approaches(Patch{{0,0,0},10,false},{10,0,0}),"strict comparison");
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
    check(close(test.seconds(0),.05f),"tick wrap");
    test.suspend();
    test.step(home,0x55u);
    check(close(test.seconds(0),.05f),"pause");
    test.step(home,2000);
    check(close(test.seconds(0),.05f),"large gap");
    for(unsigned now=2020;now<=12000;now+=20)test.step(home,now);
    check(close(test.seconds(0),10.05f),"continuous flight");
    test.step({29,298,-8},12020);
    check(!(test.step(home,12040)&1u),"no second take-off on return to the cave");
    Swarm a,b;
    for(unsigned i=0;i<=1000;i+=50)a.step(home,i);
    for(unsigned i=0;i<=1000;i+=10)b.step(home,i);
    check(a.seconds(0)==b.seconds(0),"independent of framerate");
    Camera cam{{-13,-8,194},{{1,0,0},{0,0,-1},{0,-1,0}},540,540,512,384,.1f};
    check(cam.valid(),"orthonormal camera");
    Vec out;
    check(cam.project({13,174,-8},out) && close(out.x,512) && close(out.y,384) &&
          close(out.z,.0125f),"perspective centre and reciprocal depth");
    check(!cam.project({13,195,-8},out),"behind camera");
    PcWings wings{};
    check(!read_pc_wings(0x400000,wings,[](auto,void*,std::size_t){return false;}),"unavailable wings");
    for(auto& shape:wings.vertices)
        for(unsigned i=0;i<6;i++)shape[i]={float(i%3)-1,0,i<3?-.95f:.95f};
    unsigned submitted=0,blue=0,alternative=0;
    float depth=100.f;
    for(const auto& item:ordered(cam,ButterflyAnimation{},Swarm{})) {
        const auto z=cam.view(item.centre).z;
        check(z<=depth,"draw far to near");
        depth=z;
        if(item.blue)++blue;
        textured_mesh(item,wings,[&](Point p,Point q,Point r) {
            for(Point v:{p,q,r}) {
                check(cam.project(v.p,out),"visible geometry");
                check(out.x>0 && out.x<1024 && out.y>0 && out.y<768,"inside viewport");
                check((v.u==0 || v.u==1) && (v.v==0 || v.v==1),"native wing UV");
            }
            ++submitted;
        });
        untextured_mesh(item,[&](Point p,Point q,Point r) {
            check(finite(p.p) && finite(q.p) && finite(r.p),"finite fallback");
            ++alternative;
        });
    }
    check(blue==6 && submitted==80 && alternative>0,"ten pairs and two palettes");
    cam.axis[0]=cam.axis[1];
    check(!cam.valid(),"reject degenerate matrix");
    std::cout<<"Learn_10 butterfly flight and projection passed\n";
}
