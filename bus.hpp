#pragma once
#include <cstdlib>
#include <cstring>
#include "vc3/memory.h"
#include "mmio.h"

namespace vc3::bus {
struct Alias { uint32_t base, offset, size; };
inline Alias alias{};
struct Device {
    uint32_t base, size;
    mmio::ReadFn read;
    mmio::WriteFn write;
    void* context;
};
inline Device devices[32]{};
inline unsigned count{};
inline bool fits(uint32_t offset, size_t bytes, uint32_t size) {
    return offset < size && bytes <= size - offset;
}
inline uint8_t* ram(uint32_t address, size_t bytes) {
    for (auto base : mem::kRamMirrors)
        if (fits(address-base,bytes,mem::kRamSize))
            return g_mem + (address-base);
    if (fits(address-alias.base,bytes,alias.size))
        return g_mem + alias.offset + (address-alias.base);
    return nullptr;
}
inline Device& device(uint32_t a, size_t n) {
    for (unsigned i=0; i<count; ++i)
        if (fits(a-devices[i].base,n,devices[i].size)) return devices[i];
    std::abort();
}
inline uint32_t read(uint32_t a, unsigned n) {
    auto& d=device(a,n);
    if (!d.read) std::abort();
    return d.read(d.context,a,n);
}
inline void write(uint32_t a,uint32_t v,unsigned n) {
    auto& d=device(a,n);
    if (!d.write) std::abort();
    d.write(d.context,a,v,n);
}
}
namespace vc3 {
inline uint8_t* host_ptr(uint32_t a) {
    if (auto* p=bus::ram(a,1)) return p;
    std::abort();
}
template<class T> inline T rd(uint32_t a) {
    T v;
    if (auto* p=bus::ram(a,sizeof(T))) std::memcpy(&v,p,sizeof v);
    else if constexpr (sizeof(T)<=4) {
        auto raw=bus::read(a,sizeof(T));
        std::memcpy(&v,&raw,sizeof v);
    } else if constexpr (sizeof(T)==8) {
        uint32_t raw[2]={bus::read(a,4),bus::read(a+4,4)};
        std::memcpy(&v,raw,8);
    } else std::abort();
    return v;
}
template<class T> inline void wr(uint32_t a,T v) {
    if (auto* p=bus::ram(a,sizeof(T))) std::memcpy(p,&v,sizeof v);
    else if constexpr (sizeof(T)<=4) {
        uint32_t raw=0;
        std::memcpy(&raw,&v,sizeof v);
        bus::write(a,raw,sizeof v);
    } else if constexpr (sizeof(T)==8) {
        uint32_t raw[2];
        std::memcpy(raw,&v,8);
        bus::write(a,raw[0],4);
        bus::write(a+4,raw[1],4);
    } else std::abort();
}
}
