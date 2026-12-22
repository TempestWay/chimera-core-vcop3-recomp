// Included at the end of gl_backend.cpp. Only guest memory travels with a state.
// Preserve exact render resolution (including the parts outside Xbox 4:3 RAM).
namespace vc3::gpu {
namespace dev { void forget_gl(); }
namespace grade { void forget_gl(); }
namespace smaa { void forget_gl(); }
namespace pgraph::glb {
static std::vector<std::vector<u32>> images;
void snapshot_gpu() {
    if(!g_active)return;
    finish_readbacks(true);
    wb_finish();
    // Query results are also driver objects. Keep the values, not the handles.
    auto collect=[](const ZDraw& z){
        if(g_zcount.count(z.id))return;
        u64 samples=0;
        if(g_dev->query_result(z.id,samples))
            g_zcount[z.id]=double(samples)/double(z.scale*z.scale);
    };
    for(auto& z:g_zpass_draws)collect(z);
    for(auto& report:g_zreports)for(auto& z:report.draws)collect(z);
    images.resize(g_color.size()+g_zeta.size()+g_published.size());
    size_t i=0;
    auto save=[&](dev::Tex t,int w,int h,bool depth){
        auto& v=images[i++];v.resize(size_t(w)*h);
        wb_transfer(t.id,w,h,v.data(),depth,false);
    };
    for(auto& c:g_color)save(c.tex,c.gw,c.gh,false);
    for(auto& z:g_zeta)save(z.tex,z.w,z.h,true);
    // Scanout may still select the preceding flip on the first vblank after load.
    for(auto& [addr,f]:g_published)save(f.tex,f.w,f.h,false);
}
void restore_gpu(){
    if(!g_active)return;
    // No glDelete calls here. The old context has already been destroyed.
    delete g_dev;
    g_dev=nullptr;
    dev::forget_gl();grade::forget_gl();smaa::forget_gl();
    ++wb_generation;
    g_textures.clear();g_programs.clear();g_staging.clear();

    for(auto& slot:g_slots)slot=Slot{};
    g_cur_color_tex={};g_dc={};
    g_glow_tmp={};g_fb_copy={};g_smaa_tmp={};g_grade_tmp={};
    g_glow_w=g_glow_h=g_fb_copy_w=g_fb_copy_h=0;
    g_smaa_tmp_w=g_smaa_tmp_h=g_grade_tmp_w=g_grade_tmp_h=0;
    g_active=false;
    if(!init())return;
    size_t i=0;
    auto recreate=[&](dev::Tex& t,int w,int h,bool depth){
        t=g_dev->create_texture(w,h,1,depth?dev::Fmt::D24S8:dev::Fmt::BGRA8);
        if(i<images.size()&&images[i].size()==size_t(w)*h)
            wb_transfer(t.id,w,h,images[i].data(),depth,true);
        ++i;
    };
    for(auto& c:g_color){c.pending=false;c.read_id=0;recreate(c.tex,c.gw,c.gh,false);}
    for(auto& z:g_zeta)recreate(z.tex,z.w,z.h,true);
    for(auto& [addr,f]:g_published){
        auto& slot=g_slots[f.slot];
        slot.w=f.w;slot.h=f.h;
        recreate(slot.tex,f.w,f.h,false);
        f.tex=slot.tex;f.fence=0;
    }
    std::fprintf(stderr,"[VC3] restored %zu color and %zu depth surfaces\n",g_color.size(),g_zeta.size());
}
}
}
