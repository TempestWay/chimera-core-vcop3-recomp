#pragma once
#include "gpu/grade.h"
#include "gpu/crosshair_image.h"
#include <cmath>
namespace disk { std::map<std::string,std::string> metadata(const char*,bool); }
namespace wb {
using namespace vc3;
static int width=640,height=480;
static std::vector<unsigned> pixels,scratch;
static int mask=3,fast=0,turbo=0;
static float cursorSize=1;
static unsigned rgb[2]={0xff2828,0x288cff};
static void configureMovie(){
    auto opts=disk::metadata("settings",false);
    auto slots=disk::metadata("slots",true);
    // Only pass the declared settings into the recomp.
    for(auto name:{"res_scale","widescreen","wide_hud","anisotropic","smaa","haze","arcade_timing","gamma","contrast","brightness","crosshair","crosshair_style","crosshair_color_p1","crosshair_color_p2","crosshair_size","freeplay","difficulty","life","collision","gun_looseness","advertise_sound","region","cheat_ammo","cheat_lives","cheat_slowmo","cheat_final","cheat_turbo","cheat_weapon"}){
        auto value=opts[name];if(value.empty())continue;
        std::string env="VC3_";for(char c:std::string(name))env+=char(toupper(c));
        setenv(env.c_str(),value.c_str(),1);
    }
    for(int p=0;p<2;p++){
        auto path=slots[p?"cursor_p2":"cursor_p1"];
        if(!path.empty())setenv(p?"VC3_CROSSHAIR_IMAGE_P2":"VC3_CROSSHAIR_IMAGE_P1",path.c_str(),1);
        auto color=opts[p?"crosshair_color_p2":"crosshair_color_p1"];
        if(!color.empty())rgb[p]=strtoul(color.c_str(),nullptr,16);
    }
    struct Preset{const char* name;const char* values[4];};
    static const Preset presets[]={{"very_easy",{"0","5","5","9"}},{"easy",{"1","4","4","7"}},{"normal",{"2","3","3","5"}},{"hard",{"3","3","2","3"}},{"very_hard",{"4","2","2","1"}},{"impossible",{"4","1","1","0"}}};
    for(auto& p:presets)if(opts["difficulty_preset"]==p.name){
        int i=0;for(auto name:{"VC3_DIFFICULTY","VC3_LIFE","VC3_COLLISION","VC3_GUN_LOOSENESS"})setenv(name,p.values[i++],1);
    }
    fast=std::clamp(atoi(opts["cheat_fast_forward"].c_str()),0,8);
    turbo=atoi(opts["cheat_turbo"].c_str());
    auto number=[&](const char* key,float def){return opts[key].empty()?def:float(atof(opts[key].c_str()));};
    gpu::grade::set(number("brightness",0),number("contrast",1),number("gamma",1));
    cursorSize=std::clamp(number("crosshair_size",1),0.25f,4.f);
    auto mode=opts["crosshair"];
    mask=mode=="off"?0:mode=="p1"?1:mode=="p2"?2:3;
    gpu::pgraph::glb::configure();
    height=480*std::clamp(int(number("res_scale",1)),1,8);
    width=std::min(8960,2*int(std::lround(height*2./3/gpu::pgraph::glb::widescreen_factor())));
    pixels.resize(width*height);
    fprintf(stderr,"[VC3] %dx%d cursor=%d style=%s life=%s SMAA=%s\n",width,height,mask,opts["crosshair_style"].c_str(),getenv("VC3_LIFE"),opts["smaa"].c_str());
}
static void blit(const unsigned* src,int w,int h){
    if(w==width&&h==height){memcpy(pixels.data(),src,w*h*4);return;}
    for(int y=0;y<height;y++){
        auto line=src+(y*h/height)*w;
        for(int x=0;x<width;x++)pixels[y*width+x]=line[x*w/width];
    }
}
static void capture(unsigned addr){
    namespace glb=gpu::pgraph::glb;
    glb::DisplayFrame f;
    if(glb::display_frame(addr,f)){
        if(f.fence)glDeleteSync(reinterpret_cast<GLsync>(uintptr_t(f.fence)));
        const bool cpu=f.ram_sparse&&glb::sparse_ram_hash(addr,f.bytes)!=f.ram_sparse;
        if(!cpu&&f.tex&&f.w>0&&f.h>0&&f.w<=9000&&f.h<=4096){
            bool exact=f.w==width&&f.h==height;
            if(!exact)scratch.resize(f.w*f.h);
            glGetTextureImage(f.tex.id,0,GL_BGRA,GL_UNSIGNED_BYTE,f.w*f.h*4,exact?pixels.data():scratch.data());
            if(!exact)blit(scratch.data(),f.w,f.h);
            glb::display_done(f.slot,0);return;
        }
        glb::display_done(f.slot,0);
    }
    if(addr&&addr<=mem::kRamSize-640*480*4)blit(reinterpret_cast<unsigned*>(g_mem+addr),640,480);
    else std::fill(pixels.begin(),pixels.end(),0);
}
static void drawCursor(int p,int ax,int ay){
    if(!(mask&(1<<p)))return;
    int x=int(std::lround(ax*(width-1)/639.)),y=int(std::lround(ay*(height-1)/479.));
    auto dot=[&](int dx,int dy,unsigned color){
        if(unsigned(x+dx)<unsigned(width)&&unsigned(y+dy)<unsigned(height))pixels[(y+dy)*width+x+dx]=color|0xff000000;
    };
    int size=std::max(8,int(cursorSize*height*.05f+.5f));
    if(auto im=gpu::crosshair::get(p,size)){
        for(int j=0;j<im->h;j++)for(int i=0;i<im->w;i++){
            auto c=im->px[j*im->w+i];if(c>>24)dot(i-im->w/2,j-im->h/2,c);
        }
        return;
    }
    int t=size/36;
    for(int i=-size/2;i<=size/2;i++)for(int j=-t;j<=t;j++){
        dot(i,j,rgb[p]);dot(j,i,rgb[p]);
    }
}
}
