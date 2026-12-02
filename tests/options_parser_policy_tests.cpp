#include "rayman2fix/options_parser_policy.hpp"
#include <array>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string>
#include <vector>

using namespace r2fix;
static void check(bool ok,const char* message) {
    if(!ok){std::cerr<<message<<'\n';std::exit(1);}
}
struct Fixture {
    std::array<std::uint8_t,24> key{}, pad{}, other{};
    Fixture() {
        key[0]=6;key[1]=0xf0;key[8]=77;
        pad[0]=0x1a;pad[1]=0xf0;pad[8]=9;pad[16]=10;
        other[0]=0x10;other[1]=0xf0;other[8]=12;
    }
    OptionsReadResult run(std::initializer_list<std::uint8_t> bytes) {
        const std::vector<std::uint8_t> data(bytes);
        std::size_t offset=0;
        return read_native_options([&](void* dst,std::size_t n) {
            // Simulate fread including partial transfer on EOF.
            const auto avail=data.size()-offset;
            const auto actual=n<avail?n:avail;
            if(actual)std::memcpy(dst,data.data()+offset,actual);
            offset+=actual;
            return actual==n;
        },[&](const char* name)->OptionsBinding {
            const std::string s(name);
            if(s=="Jump")return {key.data(),true};
            if(s=="Pad")return {pad.data(),true};
            if(s=="Other")return {other.data(),true};
            if(s=="Null")return {nullptr,true};
            return {};
        });
    }
};
static void test(std::initializer_list<std::uint8_t> data,OptionsReadStatus expected,
                 unsigned applied,unsigned key,const char* label) {
    Fixture f;
    const auto result=f.run(data);
    check(result.status==expected && result.applied==applied &&
          (unsigned(f.key[8])|(unsigned(f.key[9])<<8))==key,label);
}
int main() {
    using S=OptionsReadStatus;
    test({255},S::complete,0,77,"empty list");
    test({5,'J','u','m','p',0,32,0,255},S::complete,1,32,"valid key");
    test({8,'U','n','k','n','o','w','n',0,255},S::unknown_name,0,77,"unknown name");
    test({5,'J','u','m','p',0,32,0},S::short_read,1,32,"missing end marker");
    test({5,'J','u','m','p',0,0,1,255},S::invalid_key,0,77,"key 256");
    test({8,'U','n','k'},S::short_read,0,77,"truncated name");
    test({5,'J','u','m','p',0,32},S::short_read,0,77,"truncated value");
    test({5,'J','u','m','p',0,255,0,255},S::complete,1,255,"maximum key");
    test({5,'J','u','m','p',0,0,0,255},S::complete,1,0,"minimum key");
    test({5,'J','u','m','p',0,255,255,255},S::invalid_key,0,77,"negative signed key");
    test({},S::short_read,0,77,"empty stream");
    test({0,255},S::invalid_name,0,77,"zero length");
    test({4,'J','u','m','p',255},S::invalid_name,0,77,"missing NUL");
    test({6,'J','u','m','p',0,0,255},S::invalid_name,0,77,"interior NUL");
    test({5,'N','u','l','l',0,255},S::invalid_entry,0,77,"null keyword table");
    test({5,'J','u','m','p',0,42,0,8,'U','n','k','n','o','w','n',0,255},
         S::unknown_name,1,42,"previous valid value retained");
    {
        Fixture f;auto r=f.run({4,'P','a','d',0,0x34,0x12,0x78,0x56,255});
        check(r.status==S::complete && r.applied==1 &&
              f.pad[8]==0x34 && f.pad[9]==0x12 && f.pad[16]==0x78 &&
              f.pad[17]==0x56,"complete native pad values unchanged");
    }
    {
        Fixture f;auto r=f.run({4,'P','a','d',0,0x34,0x12,0x78});
        check(r.status==S::short_read && r.applied==0 &&
              f.pad[8]==9 && f.pad[9]==0 && f.pad[16]==10 &&
              f.pad[17]==0,"partial pad record must be atomic");
    }
    test({6,'O','t','h','e','r',0,5,'J','u','m','p',0,32,0,255},
         S::complete,1,32,"retain known no-value keyword path");
    std::cout<<"options parser: all 19 cases passed\n";
}
