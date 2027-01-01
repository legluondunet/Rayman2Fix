#pragma once
#include "rayman2fix/butterfly_animation.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace r2fix::butterflies {
struct PcWings {
    std::array<std::array<Vec,6>,4> vertices{};
    unsigned tmu{},start{},mask{};
    std::array<unsigned,5> info{};
};

// Called on the camera thread during Learn_10 only. The stock driver
// allocates fresh texture handles on load. Borrow the current allocation
// for this batch and never retain its pointers across a flip or unload.
template<class Read>
bool read_pc_wings(std::uintptr_t base,PcWings& out,Read&& copy) {
    // Learn_10.ptx has 257 fixed slots and this texture at local index 73.
    constexpr unsigned slot=257u+73u;
    std::uint32_t owner=0,tx=0;
    if(base<0x10000u || base>0xffefc000u ||
       !copy(base+0x101660u+slot*4,&owner,4) || owner!=2 ||
       !copy(base+0x102680u+slot*4,&tx,4) || (tx&3u) ||
       tx<0x10200u || tx>0xfffff900u)return false;

    // The four six-vertex morph targets share a single relocated level
    // block with TextureInfo. Copy one bounded slice of the GOG layout.
    constexpr unsigned origin=0x1e0u;
    std::array<unsigned char,origin+0x6dcu> block{};
    if(!copy(tx-origin,block.data(),block.size()))return false;
    const auto word=[&](unsigned at) {
        std::uint32_t v=0;
        std::memcpy(&v,block.data()+at,sizeof(v));
        return v;
    };
    constexpr char name[]="textures_personnages\\divers\\popolopoi2_nz.tga";
    // The GLI driver sets resident to 1 after assigning TMU space. It
    // clears this field on unload even if the old driver pointer remains.
    if(word(origin)!=1 || std::memcmp(block.data()+origin+0x46,name,sizeof(name)))return false;
    const auto drv=word(origin+0x10);
    if(drv<0x10000u || drv>0xffffffccu || (drv&3u))return false;
    std::array<std::uint32_t,7> bind{};
    if(!copy(drv+0x10u,bind.data(),sizeof(bind)))return false;
    // TMU 0, both mip levels, 1:2 aspect, RGB565, ARGB1555 or ARGB4444.
    if(bind[0]!=0 || bind[1]>=0x400000u || bind[2]!=3 ||
       bind[3]<bind[4] || bind[3]>8 || bind[4]<1 || bind[4]>4 ||
       bind[5]!=4 || bind[6]<10 || bind[6]>12)return false;
    PcWings result{};
    result.tmu=bind[0];result.start=bind[1];result.mask=bind[2];
    // grTexSource uses only the first four fields. Leave data null.
    result.info={bind[3],bind[4],bind[5],bind[6],0};
    constexpr unsigned offsets[]={origin+0x1dc,origin+0x438,origin-0x1dc,origin+0x694};
    static_assert(sizeof(Vec)==12);
    for(unsigned i=0;i<4;i++) {
        const auto at=offsets[i];
        if(word(at-4)!=0x13)return false;
        auto& v=result.vertices[i];
        std::memcpy(v.data(),block.data()+at,6*sizeof(Vec));
        for(unsigned j=0;j<6;j++) {
            if(!finite(v[j]) || std::abs(v[j].x)>1.f || std::abs(v[j].y)>1.f ||
               std::abs(v[j].z-(j<3?-.967f:.967f))>.001f)return false;
        }
        if(!(v[0].x<0 && v[1].x==0 && v[2].x>0 && v[4].x==0))return false;
    }
    out=result;
    return true;
}

struct Butterfly {
    AnimatedPose pose;
    Vec centre;
    bool blue;
};

// Sort the translucent wings back to front without changing world depth.
inline auto ordered(const Camera& camera,const ButterflyAnimation& animation,const Swarm& swarm) {
    std::array<Butterfly,2*cave.size()> list{};
    for(unsigned i=0;i<cave.size();i++) {
        for(unsigned j=0;j<2;j++) {
            const auto pose=animation.sample(j,swarm.flights[i].started,swarm.seconds(i));
            list[i*2+j]={pose,cave[i].home+pose.offset,cave[i].blue};
        }
    }
    std::sort(list.begin(),list.end(),[&](const Butterfly& a,const Butterfly& b){
        return camera.view(a.centre).z>camera.view(b.centre).z;
    });
    return list;
}

template<class Emit>
void textured_mesh(const Butterfly& b,const PcWings& wings,Emit&& emit) {
    const auto& p=b.pose;
    std::array<Point,6> v{};
    for(unsigned i=0;i<v.size();i++) {
        const auto local=wings.vertices[p.object][i]*(1-p.weight)+wings.vertices[p.target][i]*p.weight;
        v[i]={b.centre+p.rotate(local),0xffffffu,i%3==1?1.f:0.f,i>=3?1.f:0.f};
    }
    emit(v[0],v[1],v[4]);emit(v[4],v[3],v[0]);
    emit(v[1],v[2],v[5]);emit(v[5],v[4],v[1]);
}

// Original two-lobed silhouette for frames where the game's wing surface
// is not resident. Follow the same paired animation and wing bends.
template<class Emit>
void untextured_mesh(const Butterfly& b,Emit&& emit) {
    constexpr Vec bends[]={{.79f,.59f,0},{.97f,-.14f,0},{.75f,-.60f,0}};
    const auto& p=b.pose;
    const Vec fold=bends[p.object]*(1-p.weight)+bends[p.target]*p.weight;
    const auto ink=b.blue?0x041c38u:0x471941u;
    const auto shade=b.blue?0x03658eu:0xac6c28u;
    const auto mid=b.blue?0x009accu:0xffbd25u;
    const auto bright=b.blue?0x41c7f5u:0xffdb31u;
    const auto light=b.blue?0xe1ffffu:0xffedcbu;
    for(float side:{-1.f,1.f}) {
        const Vec side_axis=p.rotate({side*fold.x,fold.y,0});
        const Vec up=p.rotate({0,0,.967f});
        const auto pt=[&](float x,float z,unsigned c){return Point{b.centre+side_axis*x+up*z,c};};
        const auto root=pt(0,.01f,mid),neck=pt(0,.54f,ink),waist=pt(.65f,-.20f,ink);
        const auto back=pt(.01f,-.49f,ink),a=pt(.28f,-.75f,ink),tip=pt(.97f,-.96f,ink);
        const auto tail=pt(.78f,-.55f,ink),lobe=pt(.46f,-.37f,shade);
        emit(root,back,lobe);emit(lobe,back,a);emit(lobe,a,tip);emit(tip,tail,lobe);
        emit(tail,waist,lobe);emit(lobe,waist,root);
        const auto v=pt(.48f,.27f,bright),w=pt(.76f,.03f,mid),f=pt(.78f,.42f,bright);
        const auto edge=pt(.97f,.21f,ink),wing=pt(.9f,.53f,ink),top=pt(.53f,.78f,ink);
        const auto apex=pt(.19f,.73f,ink),eye=pt(.16f,.31f,light);
        emit(root,waist,w);emit(waist,edge,w);emit(w,edge,f);
        emit(f,edge,wing);emit(f,wing,top);emit(f,top,v);
        emit(v,top,apex);emit(v,apex,eye);emit(eye,apex,neck);
        emit(eye,neck,root);emit(root,w,v);emit(root,v,eye);emit(v,w,f);
    }
}
} // namespace r2fix::butterflies
