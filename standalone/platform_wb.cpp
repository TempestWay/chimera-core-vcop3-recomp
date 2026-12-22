#include "vc3/helpers.h"
#include "platform.h"
#include "det.h"
#include "io/outputs.h"
#include "io/input.h"
#include "netplay.h"
#include "gpu/device.h"
#include "profiler.h"
#include "log.h"
#include <thread>
namespace vc3 {
static bus::Device ports[32];
static unsigned count;
void mmio::register_ports(uint32_t base,uint32_t n,const char*,ReadFn rd,WriteFn wr,void* ctx){
    if(count==32)abort();
    ports[count++]={base,n,rd,wr,ctx};
}
u32 port_in(Cpu&,u32 p,unsigned size){
    for(auto& d:ports)if(p-d.base<d.size&&d.read)return d.read(d.context,p,size);
    return size==1?255:size==2?65535:~0u;
}
void port_out(Cpu&,u32 p,u32 v,unsigned size){
    for(auto& d:ports)if(p-d.base<d.size&&d.write)return d.write(d.context,p,v,size);
}
namespace platform{
void sleep_for(std::chrono::nanoseconds d){if(d.count()>0)std::this_thread::sleep_for(d);}
void sleep_until(std::chrono::steady_clock::time_point t){std::this_thread::sleep_until(t);}
void set_thread_priority(Priority){}
bool coarse_sleep(){return false;}
double memory_mb(){return 128;}
void relaunch(bool,bool){fprintf(stderr,"[core] guest reboot requested\n");}
}
namespace log{
double uptime(){return det::now_ns()/1e9;}
void on_crash(void(*)()){}
void end(const char*){}
}
namespace profiler{void thread_start(const char*){} void vblank(long){}}
namespace netplay{
bool sync_active(){return false;}
bool in_game(){return false;}
bool is_host(){return true;}
bool pause_wanted(){return false;}
void set_pause_wanted(bool){}
int my_player(){return 0;}
void sync_frame(uint64_t,io::PadFrame*){}
}
namespace io::input{
double take_loop_gap_ms(){return 0;}
void test_gun_error(float& x,float& y){x=y=0;}
void calibration_offset(int,float& x,float& y){x=y=0;}
void set_calibration_offset(int,float,float){}
void rumble(int,float,float,int){}
void trigger_weapon(int,int,bool){}
}
namespace io::outputs{void set(Id,int){}void set_paused(bool){}void jvs_general(const uint8_t*,size_t){}}
}
using Big=unsigned __int128;
extern "C" Big __udivti3(Big a,Big b){
    if(!b)abort();
    Big q=0,shift=1;
    while(b<=a/2){b<<=1;shift<<=1;}
    while(shift){if(a>=b){a-=b;q|=shift;}shift>>=1;b>>=1;}
    return q;
}
extern "C" __int128 __divti3(__int128 a,__int128 b){
    Big q=__udivti3(a<0?-Big(a):Big(a),b<0?-Big(b):Big(b));
    return (a<0)!=(b<0)?-q:q;
}
