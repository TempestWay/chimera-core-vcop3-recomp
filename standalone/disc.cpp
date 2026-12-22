#include "disk.hpp"
#include <cctype>
#include <memory>
#include <mutex>
#include <libchdr/chd.h>
#include <miniz.h>
#include <jsmn.h>
namespace disk {
static string file_name(string s){return s;}
#include "import.inc"

// MiniBox mounts slots and settings as separate JSON files.
map<string,string> metadata(const char* path,bool slots){
    char buf[16384];
    int fd=::open(path,O_RDONLY);
    if(fd<0)return {};
    int n=::read(fd,buf,sizeof buf);::close(fd);
    if(n<=0||n==sizeof buf)return {};
    jsmn_parser parser;jsmn_init(&parser);
    jsmntok_t tokens[256];
    int count=jsmn_parse(&parser,buf,n,tokens,256);
    auto token=[&](int i){return string(buf+tokens[i].start,tokens[i].end-tokens[i].start);};
    map<string,string> fields;
    for(int i=1;i+1<count;){
        if(slots && tokens[i+1].size==0){i+=2;continue;}
        if(slots && (i+2>=count||tokens[i+1].type!=JSMN_ARRAY||tokens[i+1].size!=1))return {};
        fields[token(i)]=token(i+(slots?2:1));i+=slots?3:2;
    }
    return fields;
}
static Disc disc;
static unique_ptr<Des> cipher;
static IsoFile volume;
static unsigned cluster,base;
static mutex guard;
// Direct mapped cache for decrypted 16 KiB pages, independent of host file paths.
static constexpr unsigned page=16384;
struct Block{unsigned tag=~0u;u8 data[page];};
static unique_ptr<Block[]> cache;
static bool fetch(u64 offset,void* dst,size_t n){
    if(offset>volume.size||n>volume.size-offset)return false;
    auto out=(u8*)dst;
    while(n){
        unsigned index=offset/page,at=offset%page;
        Block& b=cache[index%1024];
        if(b.tag!=index){
            b.tag=~0u;
            unsigned len=min(page,volume.size-index*page);
            if(!disc.read(volume.lba,index*page,len,b.data))return false;
            for(unsigned i=0;i<len;i+=8){
                u64 v;memcpy(&v,b.data+i,8);v=cipher->crypt(v,true);memcpy(b.data+i,&v,8);
            }
            b.tag=index;
        }
        unsigned k=min<size_t>(page-at,n);
        memcpy(out,b.data+at,k);out+=k;offset+=k;n-=k;
    }
    return true;
}
ssize_t disc_read(File& f,void* dst,size_t n,long long pos){
    lock_guard lock(guard);
    size_t done=0;
    while(done<n){
        size_t idx=pos/cluster,at=pos%cluster,k=min(cluster-at,n-done);
        if(idx>=f.clusters.size()||!fetch(f.clusters[idx]+at,(u8*)dst+done,k))return -1;
        done+=k;pos+=k;
    }
    return done;
}
static unsigned word(const u8* b){unsigned v;memcpy(&v,b,4);return v;}
static unsigned entry,budget=32768;
static bool directory(unsigned id,string path,int depth){
    if(depth>12||!id)return false;
    create_directory(path);
    vector<u8> data(cluster);
    while(id && id<(entry==2?0xfff8:0xfffffff8)){
        if(!budget||!fetch(base+u64(id-1)*cluster,data.data(),cluster))return false;
        --budget;
        for(unsigned i=0;i<cluster;i+=64){
            auto r=data.data()+i;
            if(!r[0]||r[0]==255)return true;
            if(r[0]>42)continue;
            string name((char*)r+2,r[0]);
            if(name.find_first_of("/\\")!=string::npos||name=="."||name=="..")return false;
            string key=path+"/"+name;
            unsigned c=word(r+44),size=word(r+48);
            if(r[1]&16){if(!directory(c,key,depth+1))return false;continue;}
            File& f=files[key];f.disc=true;f.size=size;
            while(size){
                u64 addr=base+u64(c-1)*cluster;
                if(!c||addr>=volume.size||!budget)return false;
                --budget;f.clusters.push_back(addr);size-=min(size,cluster);
                c=c*entry+4096;unsigned next=0;
                if(!fetch(c,&next,entry))return false;c=next;
            }
        }
        unsigned next=0;
        if(!fetch(4096+u64(id)*entry,&next,entry))return false;id=next;
    }
    return true;
}
bool mount(string& err){
    auto slots=metadata("slots",true);
    vector<u8> pic;
    err="Select vcop3.zip and gdx-0003b.chd";
    if(slots["pic"].empty()||slots["disc"].empty())return false;
    if(!read_pic(slots["pic"],pic,err))return false;
    err="Invalid vcop3.zip PIC";
    if(pic.size()<56||sha1_of(pic.data(),pic.size())!=kPicSha1)return false;
    if(!open_disc(slots["disc"],disc,err))return false;
    auto iso=iso_root(disc);
    auto k=iso[string((char*)&pic[0x21],strnlen((char*)&pic[0x21],7))];
    err="Invalid GD-ROM directory";
    u8 kf[224],key[8]={pic[0x29]};
    if(k.size<sizeof kf||!disc.read(k.lba,0,sizeof kf,kf))return false;
    for(int i=1;i<8;i++)key[i]=pic[0x38-i];
    volume=iso[string((char*)kf+192,strnlen((char*)kf+192,32))];
    if(!volume.size||volume.size%8)return false;
    cipher=make_unique<Des>(key);cache=make_unique<Block[]>(1024);
    err="Invalid FATX partition";
    u8 h[16];
    if(!fetch(0,h,16)||memcmp(h,"FATX",4)||!word(h+8)||word(h+8)>256)return false;
    cluster=512*word(h+8);unsigned root=word(h+12);
    for(u64 part=volume.size;part<=(1ull<<33);part=1ull<<(64-__builtin_clzll(part))){
        auto n=part/cluster;entry=n<0xfff0?2:4;
        base=4096+((n*entry+4095)&~4095ull);
        files.clear();budget=volume.size/cluster+1024;
        if(!directory(root,"work/fs",0)||!files.count("work/fs/vc3.xbe"))continue;
        auto& exe=files.at("work/fs/vc3.xbe");
        if(exe.size>16<<20)return false;
        vector<u8> data(exe.size);
        err="Unexpected vc3.xbe";
        if(disc_read(exe,data.data(),exe.size,0)!=exe.size||sha1_of(data.data(),data.size())!=kXbeSha1)return false;
        fprintf(stderr,"[VC3] ZIP + CHD, verified XBE, %zu entries\n",files.size());
        err.clear();return true;
    }
    return false;
}
}
