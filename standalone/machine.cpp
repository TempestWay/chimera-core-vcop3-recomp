#include "machine.h"
#include "disk.hpp"
#include "vc3/recomp.h"
#include "vc3/memory.h"
#include "mmio.h"
#include "loader.h"
#include "kernel/kernel.h"
#include "kernel/ke.h"
#include "kernel/ps.h"
#include "io/jvs.h"
#include "io/ohci.h"
#include "io/baseboard.h"
#include "io/mediaboard.h"
#include "gpu/gl_backend.h"
#include "gpu/nv2a.h"
#include "audio/apu.h"
#include "det.h"
#include "gl-bridge.h"
#include <glad/gl.h>
#include <condition_variable>
#include <mutex>
#include "movie.hpp"
#define API extern "C" __attribute__((visibility("default"),used))
using namespace vc3;
namespace vc3::gpu { extern std::atomic<int> g_scene_fast; }
void wb_finish(){glFinish();}
void wb_transfer(unsigned id,int w,int h,unsigned* data,bool depth,bool upload){
    GLenum fmt=depth?GL_DEPTH_STENCIL:GL_RGBA;
    GLenum type=depth?GL_UNSIGNED_INT_24_8:GL_UNSIGNED_BYTE;
    if(upload)glTextureSubImage2D(id,0,0,0,w,h,fmt,type,data);
    else glGetTextureImage(id,0,fmt,type,w*h*4,data);
}
namespace vc3::gpu::pgraph::glb {void snapshot_gpu();void restore_gpu();}
namespace wb {
static bool rebuild=false;
// The history path notifies the guest BEFORE renewing GL. Defer all driver calls.
API void StateLoaded(){rebuild=true;}
API void StateSaving(){if(!rebuild)gpu::pgraph::glb::snapshot_gpu();}

static unsigned stats[12],buttons,prev,x=320,y=240,x2=320,y2=240,rapid[2];
static short samples[1600];
static short queue[4096];
static int pos=256; // One APU block of lead time for 800-frame video intervals.
static bool gl=false,done=false,start=false,boot=false;
static std::mutex m;
static std::condition_variable cv;
static std::string err;
void audio(const short* data,int n){
    int take=std::min(2048-pos,n);
    memcpy(queue+2*pos,data,4*take);pos+=take;
}
void vblank(unsigned addr){
    addr &= mem::kRamSize-1;
    stats[0]++;stats[1]=addr;stats[2]=pos;
    memcpy(stats+7,g_mem+0x3DDC28,4);
    memcpy(stats+8,g_mem+0x3DDC54,4);
    stats[9]=g_mem[0x3F3F68];
    stats[10]=x;stats[11]=y;
    capture(addr);
    std::unique_lock lock(m);
    done=true;cv.notify_all();
    cv.wait(lock,[]{return start;});start=false;
}
API void SetGpuBridge(uint64_t f){
    gl=chimera_gl_install((chimera_gl_bridge_fn)f);
    if(gl)gl=gladLoadGL((GLADloadfunc)chimera_gl_lookup)!=0;
}
API const char* GetLoadError(){return err.c_str();}
static unsigned entry,stack;
API int Init(){
    stats[3]=gl;
    if(!disk::mount(err))return 0;
    for(const char* v:{"VC3_GL_UPLOAD=copy","VC3_DETERMINISTIC=1","VC3_DET_PIPELINE=0","VC3_FREEPLAY=1","VC3_CALIBRATION=0","VC3_AUDIO=0","VC3_OUTPUTS=0","VC3_PROGRESS=1","VC3_SHADER_CACHE=0","VC3_WIDESCREEN=0","VC3_RES_SCALE=1","VC3_RENDERER=opengl"})putenv(const_cast<char*>(v));
    configureMovie();
    if(!mem::init(err))return 0;
    kernel::init();mmio::install();io::ohci::init();io::baseboard::init();io::mediaboard::init();
    auto game=Xbe::load("work/fs/vc3.xbe",err);
    if(!game||!load_xbe(*game,err))return 0;
    entry=game->entry;stack=game->stack_size;
    stats[4]=entry;stats[5]=vc3_func_table_size;
    return 1;
}
API void SetAxis(int i,int v){
    v=std::clamp(v,-10000,10000)+10000;
    if(i==2)x2=v*639/20000;if(i==3)y2=v*479/20000;
    if(i==0)x=v*639/20000;if(i==1)y=v*479/20000;
}
API void SetButton(int i,int on){if(unsigned(i)<15)buttons=(buttons&~(1u<<i))|(!!on<<i);}
static void advance(){
    if(!boot){
        boot=true;

        det::init();io::ohci::start_det();audio::apu::init(false);
        gpu::init_hardware();kernel::ke::start_worker();
    }
    float ext=io::aim_extent();
    unsigned effective=buttons;
    for(int p=0;p<2;p++){
        int offset=p*6;
        float ax=p?x2:x;
        io::set_player(p,ax+(ax/319.5f-1)*ext,p?y2:y,buttons&(2u<<offset));
        if(turbo==2&&(buttons&(1u<<(12+p)))){
            if(rapid[p]%4<2||!io::single_shot_weapon(p))effective|=1u<<offset;
            ++rapid[p];
        }else rapid[p]=0;
        auto send=[&](io::Button b,unsigned bit){
            bit<<=offset;
            io::set_button(p,b,!!(effective&~prev&bit),effective&bit);
        };
        send(io::kTrigger,1);send(io::kChange,4);send(io::kPedal,8);send(io::kStart,16);send(io::kCoin,32);
    }
    prev=effective;
    std::unique_lock lock(m);done=false;
    if(!stats[0])kernel::ps::start_boot_thread(entry,stack);
    else {start=true;cv.notify_all();}
    cv.wait(lock,[]{return done;});
    const int count=std::min(pos,800);
    memcpy(samples,queue,count*4);
    memset(samples+count*2,0,(800-count)*4);
    pos-=count;memmove(queue,queue+count*2,pos*4);
    stats[6]=0;
    for(short s:samples)stats[6]=std::max(stats[6],unsigned(std::abs(int(s))));
}
API void FrameAdvance(uint64_t){
    if(rebuild){gpu::pgraph::glb::restore_gpu();rebuild=false;}
    int steps=std::max(1,std::max(gpu::g_scene_fast.load(),(buttons&(1u<<14))?fast:0));
    for(int i=0;i<steps;i++)advance();
    drawCursor(0,x,y);
    if(player_in_game(1)||(buttons&0xfc0))drawCursor(1,x2,y2);
}
API unsigned* GetVideoBgra(){return pixels.data();}
API int GetVideoWidth(){return width;}
API int GetVideoHeight(){return height;}
API short* GetAudio(){return samples;}
API int GetAudioSampleCount(){return 800;}
API int GetMemoryDomainCount(){return 2;}
API const char* GetMemoryDomainName(int i){return i?"RAM":"Status";}
API void* GetMemoryDomainPtr(int i){return i?(void*)g_mem:(void*)stats;}
API long GetMemoryDomainSize(int i){return i?mem::kRamSize:sizeof stats;}
API int GetMemoryDomainWritable(int i){return 0;}
}
