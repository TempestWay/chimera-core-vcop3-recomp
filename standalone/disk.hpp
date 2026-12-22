#pragma once
#include <map>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <algorithm>
#include <system_error>
#include <cstdio>
namespace disk {
using namespace std;
struct path{
    string s;
    path()=default;
    path(string a):s(move(a)){}
    path(const char* a):s(a){}
    bool operator==(const path& a)const{return s==a.s;}
    path operator/(const path& rhs)const{return s+"/"+rhs.s;}
    bool empty()const{return s.empty();}
    void clear(){s.clear();}
    path parent_path()const{return s.substr(0,s.rfind('/'));}
    path filename()const{return s.substr(s.rfind('/')+1);}
    const std::string& string()const{return s;}
};
struct File{
    bool dir=false,disc=false;
    unsigned size=0,offset=0;
    vector<unsigned char> data;
    vector<unsigned> clusters;
};
ssize_t disc_read(File&,void*,size_t,long long);
bool mount(string&);
inline map<string,File> files;
inline map<int,File*> handles;
inline int next=1;
inline path current_path(error_code&){return "work";}
inline bool exists(const path& p){return files.count(p.s);}
inline bool exists(const path& p,error_code&){return exists(p);}
inline void create_directory(const path& p){files[p.s].dir=true;}
inline void create_directories(const path& p){create_directory(p);}
inline size_t file_size(const path& p,error_code&){return files[p.s].size;}
inline bool remove(const path& p,error_code&){return !files[p.s].disc && files.erase(p.s);}
struct Entry{disk::path value;const disk::path& path()const{return value;}};
inline vector<Entry> directory_iterator(const path& dir,error_code&){
    vector<Entry> entries;
    for(auto& [s,f]:files)if(path(s).parent_path()==dir)entries.push_back({path(s)});
    return entries;
}
inline int op(const char* name,int flags,...){
    if(!files.count(name) && !(flags&O_CREAT))return -1;
    File& f=files[name];
    if(f.disc && (flags&(O_RDWR|O_WRONLY)))return -1;
    if(flags&O_TRUNC){f.data.clear();f.size=0;}
    handles[++next]=&f;
    return next;
}
inline int close(int fd){handles.erase(fd);return 0;}
inline int info(File& f,struct stat* st){
    *st={};st->st_mode=f.dir?S_IFDIR:S_IFREG;st->st_size=f.size;return 0;
}
inline int statfile(const char* p,struct stat* st){return files.count(p)?info(files[p],st):-1;}
inline int fstat(int fd,struct stat* st){return handles.count(fd)?info(*handles[fd],st):-1;}
inline ssize_t readat(int fd,void* buf,size_t n,long long pos){
    if(!handles.count(fd)||pos<0)return -1;
    File& f=*handles.at(fd);
    if(pos>=f.size)return 0;
    n=min<size_t>(n,f.size-pos);
    if(f.disc)return disc_read(f,buf,n,pos);
    memcpy(buf,f.data.data()+pos,n);return n;
}
inline int truncate(int fd,long long size){
    if(!handles.count(fd)||size<0||size>128*1024*1024)return -1;
    File& f=*handles.at(fd);if(f.disc)return -1;
    f.data.resize(size);f.size=size;return 0;
}
inline ssize_t writeat(int fd,const void* buf,size_t n,long long pos){
    if(!handles.count(fd)||pos<0||pos>128*1024*1024||n>128*1024*1024)return -1;
    File& f=*handles.at(fd);
    if(f.disc||(pos+n>f.size && truncate(fd,pos+n)))return -1;
    memcpy(f.data.data()+pos,buf,n);return n;
}
}
