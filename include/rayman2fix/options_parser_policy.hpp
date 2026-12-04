#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace r2fix {
// Independently implemented bounded reader for the original V1 input list.
// Each native keyword record is eight bytes; values are 16-bit little-endian.
// The caller owns the stream and closes it, exactly as with the retail reader.
enum class OptionsReadStatus { complete, short_read, invalid_name, unknown_name,
                               invalid_entry, invalid_key };
struct OptionsReadResult {
    OptionsReadStatus status;
    unsigned applied;
};
struct OptionsBinding {
    std::uint8_t* keywords = nullptr;
    bool found = false;
};
template<class Read, class Find>
OptionsReadResult read_native_options(Read read, Find find) {
    unsigned applied=0;
    const auto stop=[&](OptionsReadStatus status) {
        return OptionsReadResult{status,applied};
    };
    for (;;) {
        std::uint8_t length=0;
        if(!read(&length,1))return stop(OptionsReadStatus::short_read);
        if(length==255)return stop(OptionsReadStatus::complete);
        if(length==0)return stop(OptionsReadStatus::invalid_name);
        char name[256]{};
        if(!read(name,length))return stop(OptionsReadStatus::short_read);
        // The native writer includes exactly one trailing NUL in the length.
        if(name[length-1]!='\0' || std::memchr(name,'\0',length-1))
            return stop(OptionsReadStatus::invalid_name);
        const auto binding=find(name);
        if(!binding.found)return stop(OptionsReadStatus::unknown_name);
        if(!binding.keywords)return stop(OptionsReadStatus::invalid_entry);
        const auto* k=binding.keywords;
        const unsigned type=unsigned(k[0])|(unsigned(k[1])<<8);
        // Preserve the retail no-value path for other known keyword types.
        if(type!=0xf006u && type!=0xf01au)continue;
        std::uint8_t values[4]{};
        const unsigned count=type==0xf006u?2u:4u;
        if(!read(values,count))return stop(OptionsReadStatus::short_read);
        if(type==0xf006u && values[1]!=0)
            return stop(OptionsReadStatus::invalid_key);
        // No partial assignments. Pad ranges have not yet been established;
        // preserve original complete pad values, rather than invent a limit.
        std::memcpy(binding.keywords+8,values,2);
        if(count==4)std::memcpy(binding.keywords+16,values+2,2);
        ++applied;
    }
}
} // namespace r2fix
