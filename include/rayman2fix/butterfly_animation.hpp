#pragma once
#include "rayman2fix/dreamcast_butterflies.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace r2fix::butterflies {

// Coordinates stay in the game's Z-up space. The native axis matrix is
// the transpose of the conventional quaternion rotation matrix.
struct AnimatedPose {
    Vec offset{};
    unsigned object{}, target{};
    float weight{};
    Vec axis{};
    float w{1.f};

    Vec rotate(Vec p) const noexcept {
        const auto cross=[](Vec a,Vec b) {
            return Vec{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
        };
        const Vec t=cross(axis,p)*2.f;
        return p+t*w+cross(axis,t);
    }
};

// The verified GOG LEARN_10.GPT contains a paired idle, take-off and
// looping flight. Decode once, including separate object and morph tracks.
// No game bytes are compiled into the fix.
class ButterflyAnimation {
    static constexpr unsigned idle=45, lift=49, loop=65, length=idle+lift+loop;
    std::array<std::array<AnimatedPose,length>,2> poses_{};
    bool ready_{};
    struct Key {
        Vec direction,axis;
        float multiplier,w;
        unsigned frame;
    };
    static bool blend(AnimatedPose& dst,const Key& a,const Key& b,float t) noexcept {
        const float u=1.f-t;
        dst.offset=(a.direction*u+b.direction*t)*(a.multiplier*u+b.multiplier*t);
        const float s=dot(a.axis,b.axis)+a.w*b.w<0.f ? -t : t;
        const Vec axis=a.axis*u+b.axis*s;
        const float w=a.w*u+b.w*s;
        const float norm2=dot(axis,axis)+w*w;
        if(!(norm2>.25f && norm2<1.1f))return false;
        const float inv=1.f/std::sqrt(norm2);
        dst.axis=axis*inv;
        dst.w=w*inv;
        return true;
    }
public:
    static constexpr std::size_t file_size=1880460;
    bool decode(const unsigned char* data,std::size_t size) noexcept {
        ready_=false;
        if(!data || size!=file_size)return false;
        // Fixed-size GOG bank. Every indexed read below is range-checked
        // against the local slices for the four paired animation records.
        const auto word=[&](unsigned at)->unsigned {
            return unsigned(data[at])|(unsigned(data[at+1])<<8);
        };
        const auto scalar=[&](unsigned at) {
            float x;
            std::memcpy(&x,data+at,sizeof(x));
            return x;
        };
        const auto qvalue=[&](unsigned at) {
            const int v=int(word(at));
            return float(v<32768?v:v-65536)/32767.f;
        };
        struct Clip {
            unsigned index,start,frames,key,keys[2],shapes[2],morph,morphs;
        };
        // Key indices are relative to the pair's first key in the level
        // bank. The intervening landing animation belongs to a waypoint
        // route and is not selected by the cave actors.
        constexpr Clip clips[]={
            {0,0,idle,0,{11,12},{0,1},0,90},
            {3,idle,lift,149,{26,33},{228,276},162,36},
            {1,idle+lift,loop,23,{40,35},{2,67},90,19}
        };
        for(const auto& clip:clips) {
            const unsigned h=0x1764+56*clip.index;
            if(word(h)!=30 || word(h+12)!=2 || word(h+14)!=clip.frames ||
               word(h+16)!=clip.keys[0]+clip.keys[1] ||
               word(h+36)!=clip.morphs || word(h+52)!=351+clip.morph)return false;
            const unsigned first=word(h+46)-6964;
            if(first>212-clip.frames)return false;
            for(unsigned mate=0;mate<2;++mate) {
                const unsigned ch=0x6de8c+16*(clip.index*2+mate);
                unsigned key=clip.key+(mate?clip.keys[0]:0);
                if(word(ch)!=clip.keys[mate] || word(ch+2)!=mate+1 ||
                   word(ch+6)!=18692+clip.shapes[mate] ||
                   word(ch+12)!=24645+key || word(ch+14)!=0)return false;
                Key prev{};
                for(unsigned j=0;j<clip.keys[mate];++j,++key) {
                    const unsigned at=0x1066d8+36*key;
                    const unsigned qi=word(at+20)-16810,vi=word(at+26)-25347;
                    if(qi>=186 || vi>=188)return false;
                    const unsigned q=0x30660+8*qi,v=0x8578+12*vi;
                    const Key next{{scalar(v),scalar(v+4),scalar(v+8)},
                                   {-qvalue(q),-qvalue(q+2),-qvalue(q+4)},
                                   scalar(at+12),qvalue(q+6),word(at+16)};
                    if(!finite(next.direction) || dot(next.direction,next.direction)>1.01f ||
                       !(next.multiplier>=0.f && next.multiplier<20.f) ||
                       next.frame>=clip.frames || (!j && next.frame!=0) ||
                       (j && next.frame<=prev.frame))return false;
                    if(!j)prev=next;
                    for(unsigned fr=prev.frame;fr<=next.frame;++fr) {
                        auto& pose=poses_[mate][clip.start+fr];
                        const float t=j ? float(fr-prev.frame)/float(next.frame-prev.frame) : 0.f;
                        if(!blend(pose,prev,next,t))return false;
                    }
                    prev=next;
                }
                if(prev.frame!=clip.frames-1)return false;
                for(unsigned fr=0;fr<clip.frames;++fr) {
                    const unsigned index=word(0x59124+10*(first+fr)+8);
                    if(index>=word(h+10) || index+clip.shapes[mate]>=324)return false;
                    const unsigned obj=word(0x7530eu+2*(clip.shapes[mate]+index))-10688;
                    if(obj>=10)return false;
                    auto& pose=poses_[mate][clip.start+fr];
                    pose.object=pose.target=word(0x4dcc0+6*obj+2);
                    if(pose.object>2)return false;
                    pose.weight=0.f;
                }
            }
            for(unsigned j=0;j<clip.morphs;++j) {
                const unsigned at=0x1c535c+8*(clip.morph+j);
                const unsigned mate=word(at+2)-1,fr=word(at+4);
                if(mate>=2 || fr>=clip.frames || data[at]>2 || data[at+1]>100)return false;
                auto& pose=poses_[mate][clip.start+fr];
                pose.target=data[at];
                pose.weight=float(data[at+1])*.01f;
            }
        }
        ready_=true;
        return true;
    }
    bool load(const std::filesystem::path& path) noexcept {
        ready_=false;
        try {
            std::ifstream in(path,std::ios::binary|std::ios::ate);
            if(!in || in.tellg()!=std::streamoff(file_size))return false;
            std::vector<unsigned char> data(file_size);
            in.seekg(0);
            if(!in.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size())))return false;
            return decode(data.data(),data.size());
        } catch(...) {return false;}
    }
    AnimatedPose sample(unsigned mate,bool started,double seconds) const noexcept {
        if(!ready_ || mate>=2 || !std::isfinite(seconds) || seconds<0.f)return {};
        double frame=seconds*30.+.00001;
        if(!started)frame=std::fmod(frame,double(idle));
        else if(frame<lift)frame+=idle;
        else frame=idle+lift+std::fmod(frame-lift,double(loop));
        return poses_[mate][unsigned(frame)];
    }
};

} // namespace r2fix::butterflies
