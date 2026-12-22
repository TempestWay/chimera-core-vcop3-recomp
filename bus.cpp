#include "vc3/recomp.h"
namespace vc3 {
uint8_t* g_mem=nullptr;
namespace mem {
bool init(std::string& error) {
    if (g_mem) { error="RAM already initialized"; return false; }
    g_mem=static_cast<uint8_t*>(std::calloc(1,kRamSize));
    if (!g_mem) error="128 MiB RAM allocation failed";
    return g_mem!=nullptr;
}
bool map_ram_alias(uint32_t guest,uint32_t offset,uint32_t size) {
    if (!size || !bus::fits(offset,size,kRamSize) || size-1>UINT32_MAX-guest) return false;
    for (auto base:kRamMirrors)
        if (guest<=base+kRamSize-1 && guest+size-1>=base) return false;
    if (bus::alias.size && bus::alias.base!=guest) return false;
    bus::alias={guest,offset,size};
    return true;
}
void shutdown() {
    std::free(g_mem);
    g_mem=nullptr;
    bus::alias={};
    bus::count=0;
}
}
namespace mmio {
void register_range(uint32_t base,uint32_t size,const char*,ReadFn rd,WriteFn wr,void* ctx) {
    if (!size || size-1>UINT32_MAX-base || bus::count>=32) std::abort();
    bus::devices[bus::count++]={base,size,rd,wr,ctx};
}
void install() {} // Explicit access via rd/wr instead of process-wide fault handling.
}
}
