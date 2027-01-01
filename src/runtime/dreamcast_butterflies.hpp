#pragma once
#include "rayman2fix/butterfly_wings.hpp"
#include <windows.h>
#include <array>
#include <cstdint>
#include <cstring>

namespace r2fix::butterflies {
inline bool copy_game(std::uintptr_t address,void* dest,SIZE_T length) {
    SIZE_T n=0;
    return address>=0x10000 && length<=0xffffu && address<=0xffffffffu-length &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),
                          dest,length,&n) && n==length;
}

inline bool load_animation(ButterflyAnimation& bank) noexcept {
    try {
        std::wstring exe(32768,L'\0');
        const auto n=GetModuleFileNameW(nullptr,exe.data(),DWORD(exe.size()));
        if(!n || n>=exe.size())return false;
        exe.resize(n);
        return bank.load(std::filesystem::path(exe).parent_path() /
                         L"data/world/levels/learn_10/learn_10.gpt");
    } catch(...) {return false;}
}

// GOG camera 1, the world view used by the game. It is refreshed more
// often than the FOV adjustment callback. Never keep a borrowed pointer.
inline bool read_camera(std::uintptr_t base,Camera& cam) {
    std::uint32_t list=0,world=0,screen=0;
    if(!copy_game(base+0x100550u,&list,4) || list>0xfffffff0u ||
       !copy_game(list+8u,&world,4) || !copy_game(base+0x10054cu,&screen,4) ||
       !world || world==screen)return false;
    std::array<unsigned char,0x8c> data{};
    if(!copy_game(world,data.data(),data.size()))return false;
    std::uint32_t type=0;
    std::memcpy(&type,data.data()+8,4);
    if(type!=102 && type!=103)return false;
    const auto scalar=[&](unsigned at) {
        float v=0;
        std::memcpy(&v,data.data()+at,sizeof(v));
        return v;
    };
    const auto vector=[&](unsigned at) {
        return Vec{scalar(at),scalar(at+4),scalar(at+8)};
    };
    cam.translation=vector(0x10);
    for(unsigned i=0;i<3;i++)cam.axis[i]=vector(0x1c+12*i);
    cam.near_z=scalar(0x6c);
    cam.scale_x=scalar(0x74)*scalar(0x78);
    cam.scale_y=scalar(0x74)*scalar(0x7c);
    cam.cx=scalar(0x84);
    cam.cy=scalar(0x88);
    return cam.valid();
}

// The bundled GameFrame owns OpenGL on another thread. Submit only
// Glide geometry from the original render thread. Reuse resident TMU
// data without writing any texture memory.
struct Vertex {
    float x,y,z,r,g,b,ooz,a,oow;
    float tmu[2][3];
};
static_assert(sizeof(Vertex)==60);
struct Glide {
    using State=void(WINAPI*)(void*);
    using Mode=void(WINAPI*)(unsigned);
    using Combine=void(WINAPI*)(unsigned,unsigned,unsigned,unsigned,unsigned);
    using Blend=void(WINAPI*)(unsigned,unsigned,unsigned,unsigned);
    using Mask=void(WINAPI*)(unsigned,unsigned);
    using TexSource=void(WINAPI*)(unsigned,unsigned,unsigned,const unsigned*);
    using TextureMode=void(WINAPI*)(unsigned,unsigned,unsigned);
    using Bias=void(WINAPI*)(int);
    using Triangle=void(WINAPI*)(const Vertex*,const Vertex*,const Vertex*);
    HMODULE handle{};
    State get{},restore{};
    Combine rgb{},alpha{};
    Blend blend{},clip{};
    Mask colour_mask{},texture_combine{};
    TextureMode tex_clamp{},tex_filter{};
    TexSource tex_source{};
    Bias bias{};
    Mode cull{},fog{},chroma{},depth{},compare{},depth_mask{},origin{},test{};
    Triangle triangle{};

    bool bind() {
        HMODULE dll=GetModuleHandleW(L"glide2x.dll");
        if(!dll)return false;
        if(dll==handle)return true;
        handle=nullptr;
        if(!GetProcAddress(dll,"_r2fixDrawControllerOverlay@40"))return false;
        tex_source=reinterpret_cast<TexSource>(GetProcAddress(dll,"_grTexSource@16"));
        tex_clamp=reinterpret_cast<TextureMode>(GetProcAddress(dll,"_grTexClampMode@12"));
        tex_filter=reinterpret_cast<TextureMode>(GetProcAddress(dll,"_grTexFilterMode@12"));
        texture_combine=reinterpret_cast<Mask>(GetProcAddress(dll,"_grTexCombineFunction@8"));
        get=reinterpret_cast<State>(GetProcAddress(dll,"_grGlideGetState@4"));
        restore=reinterpret_cast<State>(GetProcAddress(dll,"_grGlideSetState@4"));
        rgb=reinterpret_cast<Combine>(GetProcAddress(dll,"_grColorCombine@20"));
        alpha=reinterpret_cast<Combine>(GetProcAddress(dll,"_grAlphaCombine@20"));
        blend=reinterpret_cast<Blend>(GetProcAddress(dll,"_grAlphaBlendFunction@16"));
        clip=reinterpret_cast<Blend>(GetProcAddress(dll,"_grClipWindow@16"));
        colour_mask=reinterpret_cast<Mask>(GetProcAddress(dll,"_grColorMask@8"));
        bias=reinterpret_cast<Bias>(GetProcAddress(dll,"_grDepthBiasLevel@4"));
        cull=reinterpret_cast<Mode>(GetProcAddress(dll,"_grCullMode@4"));
        fog=reinterpret_cast<Mode>(GetProcAddress(dll,"_grFogMode@4"));
        chroma=reinterpret_cast<Mode>(GetProcAddress(dll,"_grChromakeyMode@4"));
        depth=reinterpret_cast<Mode>(GetProcAddress(dll,"_grDepthBufferMode@4"));
        compare=reinterpret_cast<Mode>(GetProcAddress(dll,"_grDepthBufferFunction@4"));
        depth_mask=reinterpret_cast<Mode>(GetProcAddress(dll,"_grDepthMask@4"));
        origin=reinterpret_cast<Mode>(GetProcAddress(dll,"_grSstOrigin@4"));
        test=reinterpret_cast<Mode>(GetProcAddress(dll,"_grAlphaTestFunction@4"));
        triangle=reinterpret_cast<Triangle>(GetProcAddress(dll,"_grDrawTriangle@12"));
        if(!get || !restore || !rgb || !alpha || !blend || !cull || !fog ||
           !clip || !colour_mask || !bias || !chroma || !depth || !compare || !depth_mask || !origin || !test || !triangle)
            return false;
        handle=dll;
        return true;
    }
};
struct Batch {
    Glide& gl;
    const Camera& cam;
    std::array<std::uint32_t,64> state{};
    unsigned count{};
    bool changed{},blue{};
    const PcWings* texture{};
    explicit Batch(Glide& api,const Camera& camera):gl(api),cam(camera){}
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
    ~Batch() { if(changed)gl.restore(state.data()); }

    bool begin() {
        gl.get(state.data());
        if(state[0]!=0x47465332u || state[16]>2u)return false; // pinned GFS2
        changed=true;
        gl.origin(0);
        gl.clip(0,0,unsigned(cam.cx*2.f+.5f),unsigned(cam.cy*2.f+.5f));
        gl.colour_mask(1,0);gl.bias(0);
        gl.cull(0);gl.fog(0);gl.chroma(0);gl.test(7);
        gl.rgb(1,0,0,0,0);gl.alpha(1,0,0,0,0);gl.blend(4,0,4,0);
        // Respect world depth while leaving the game's depth surface intact.
        // On return from a UI pass the world W buffer may be disabled.
        gl.depth(state[16]==1u ? 1u : 2u);
        gl.compare(state[16]==1u ? 6u : 3u);
        gl.depth_mask(0);
        return true;
    }
    bool bind_wings(const PcWings& wings) {
        if(!gl.tex_source || !gl.tex_clamp || !gl.tex_filter || !gl.texture_combine)return false;
        if(!changed && !begin())return false;
        // Shadow::restore can only rebind a previous texture if one was set.
        if(state[37]!=1u)return false;
        texture=&wings;
        gl.tex_source(wings.tmu,wings.start,wings.mask,wings.info.data());
        gl.tex_clamp(0,1,1);
        gl.tex_filter(0,1,1);
        gl.texture_combine(0,1);
        gl.rgb(3,8,0x523259u,1,0);
        gl.alpha(3,8,0,1,0);
        gl.blend(1,5,4,0);
        return true;
    }
    void palette(bool cyan) {
        if(blue==cyan)return;
        // Private local-colour selector in apply_butterfly_tint.py.
        gl.rgb(3,8,cyan?0x523242u:0x523259u,1,0);
        blue=cyan;
    }
    bool project(Point p,Vertex& out) const {
        Vec q{};
        if(!cam.project(p.p,q))return false;
        out={q.x,q.y,0.f,float((p.colour>>16)&255u),float((p.colour>>8)&255u),
             float(p.colour&255u),65535.f*q.z,255.f,q.z,{}};
        if(texture) {
            out.tmu[0][0]=p.u*127.f*q.z;
            out.tmu[0][1]=p.v*255.f*q.z;
            out.tmu[0][2]=q.z;
        }
        return true;
    }
    void emit(Point a,Point b,Point c) {
        Vertex x{},y{},z{};
        if(!project(a,x) || !project(b,y) || !project(c,z))return;
        if((x.x<0 && y.x<0 && z.x<0) || (x.y<0 && y.y<0 && z.y<0) ||
           (x.x>cam.cx*2 && y.x>cam.cx*2 && z.x>cam.cx*2) ||
           (x.y>cam.cy*2 && y.y>cam.cy*2 && z.y>cam.cy*2))return;
        if(!changed && !begin())return;
        gl.triangle(&x,&y,&z);
        ++count;
    }
};
} // namespace r2fix::butterflies
