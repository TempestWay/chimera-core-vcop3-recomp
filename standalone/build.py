from pathlib import Path as P
import os,re
os.chdir(P(__file__).resolve().parents[1])
b=P('build/standalone')
m=P('../kit/extern/chimera-common-minibox')
mus=m/'extern/musl'
z=b/'deps/ziglang/lib'
rt=P('../source/runtime')
lib=P('../source/third_party/portable_libm')
def write(path,text):
    path.parent.mkdir(parents=True,exist_ok=True)
    if not path.exists() or path.read_text()!=text:path.write_text(text)
def types(r):
    kind,desc,key=r.groups()
    if kind=='TYPEDEF':
        desc,key='typedef '+desc+' '+key,key
    else:
        desc,key=(desc+' '+key).split(None,1)
        desc,key=kind.lower()+' '+desc+' '+key,kind.lower()+'_'+desc
    return f'#if defined(__NEED_{key}) && !defined(__DEFINED_{key})\n{desc};\n#define __DEFINED_{key}\n#endif\n'
raw=(mus/'arch/waterbox/bits/alltypes.h.in').read_text()+'\n'+(mus/'include/alltypes.h.in').read_text()
write(b/'bits/alltypes.h',re.sub(r'^(TYPEDEF|STRUCT|UNION) (.*) ([^ ]+);$',types,raw,flags=re.M))
raw=(mus/'arch/waterbox/bits/syscall.h.in').read_text()
write(b/'bits/syscall.h',raw+'\n'+raw.replace('__NR_','SYS_'))
write(b/'version.h','#define VERSION "1.2.5"\n')
write(b/'__config_site','''#define _LIBCPP_PSTL_CPU_BACKEND_SERIAL
#define _LIBCPP_ABI_VERSION 1
#define _LIBCPP_ABI_NAMESPACE __1
#define _LIBCPP_HAS_MUSL_LIBC
#define _LIBCPP_HAS_THREAD_API_PTHREAD
#define _LIBCPP_HAS_NO_VENDOR_AVAILABILITY_ANNOTATIONS
#define _LIBCPP_HARDENING_MODE _LIBCPP_HARDENING_MODE_NONE
''')
s=(rt/'include/vc3/recomp.h').read_text()
write(b/'vc3/recomp.h',s[:s.index('inline uint8_t* host_ptr')]+'}\n#include "bus.hpp"\nnamespace vc3 {\n'+s[s.index('inline void push32'):])
common='--target=x86_64-linux-musl -O2 -ffreestanding -nostdlibinc -fno-stack-protector -fno-pic -mcmodel=large -mno-red-zone -fvisibility=hidden -ffunction-sections -fdata-sections -ffp-contract=off -w'
includes=f'-I{b} -isystem {mus}/arch/waterbox -isystem {mus}/arch/generic -isystem {mus}/include'
cxx=f'-std=c++20 -nostdinc++ -fno-exceptions -fno-rtti -isystem {z}/libcxx/include -isystem {z}/libcxxabi/include -D_LIBCPP_DISABLE_VISIBILITY_ANNOTATIONS -D_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER -include __config_site -D_GNU_SOURCE'
game=f'-I{b} -I. -Istandalone -I{rt}/include -I{rt}/src -I../source/common -I{lib}'
lines=['rule cc','  command = clang '+common+' $flags -MD -MF $out.d -c $in -o $out','  depfile = $out.d','  description = CC $in']
def group(name,sources,flags):
    objs=[]
    for p in sources:
        obj=f'{b}/{name}/{p.stem}.o'
        if p.stem=='_Exit':obj=obj.replace('_Exit.o','_ExitUpper.o')
        assert obj not in objs,obj
        objs.append(obj)
        lines.extend([f'build {obj}: cc {p.as_posix()}',f'  flags = {flags} {includes}'])
    lines.append('build '+name+': phony '+' '.join(objs))
    return objs
lift=group('lifted',sorted(P('build/generated').glob('*.cpp')),cxx+' '+game)
pm=group('math',lib.glob('*.c'),f'-I{lib}/shim -Dhidden= -fno-builtin')
def finish():write(b/'port.ninja','\n'.join(lines).replace('\\','/')+'\n')
finish()


def archive(name,objs):
    lines.extend(['rule ar'+name,'  command = llvm-ar rcs $out @$out.rsp','  rspfile = $out.rsp','  rspfile_content = $in',f'build {b}/{name}.a: ar{name} '+' '.join(objs)])
    return str(b/f'{name}.a')
base={p.stem:p for p in mus.glob('src/*/*.c')}
for p in mus.glob('src/*/waterbox/*'):
    if p.suffix in {'.c','.s','.S'}:base[p.stem]=p
musobj=group('musl',base.values(),f'-std=c99 -O1 -fno-builtin -fno-strict-aliasing -D_XOPEN_SOURCE=700 -I{mus}/src/include -I{mus}/src/internal')
libc=archive('libc',musobj)
startup=group('startup',[mus/'crt/waterbox/crt1.c',m/'extern/emulibc/emulibc.c',m/'source/guest/cxxglue.c'],f'-D_GNU_SOURCE -I{mus}/src/include -I{mus}/src/internal')
cxxsrc=z/'libcxx/src'
names='call_once future algorithm any atomic charconv chrono condition_variable condition_variable_destructor error_category exception functional hash memory memory_resource mutex mutex_destructor new new_handler optional random_shuffle stdexcept string system_error thread typeinfo vector verbose_abort'
cppobj=group('cpp',[cxxsrc/(n+'.cpp') for n in names.split() if (cxxsrc/(n+'.cpp')).exists()]+list((cxxsrc/'ryu').glob('*.cpp')),cxx+f' -I{cxxsrc} -D_LIBCPP_BUILDING_LIBRARY -DLIBCXX_BUILDING_LIBCXXABI -D_LIBCPP_BUILDING_LIBRARY -D_LIBCPP_HAS_NO_VENDOR_AVAILABILITY_ANNOTATIONS')
libcpp=archive('libcpp',cppobj)
lines.append(f'build sysroot: phony {libc} {libcpp} startup')
finish()
write(b/'linux/futex.h','#define FUTEX_WAIT_PRIVATE 128\n#define FUTEX_WAKE_PRIVATE 129\n')
rtfiles='det dispatch game_state hooks loader scheduler pause kernel/clock_trace kernel/io kernel/ke kernel/kernel kernel/misc kernel/mm kernel/objects kernel/ps kernel/rtl io/baseboard io/jvs io/mediaboard io/ohci io/usb audio/aci audio/apu gpu/gl_backend gpu/grade gpu/smaa gpu/crosshair_image gpu/gl_device gpu/nv2a gpu/pgraph gpu/timed_device gpu/vk_device_stub'.split()
import runpy
runpy.run_path('standalone/patch.py')
def source(n):
    n=n+'.cpp'
    p=b/'port'/n
    return p if p.exists() else rt/'src'/n
rtflags=cxx+f' -I{b}/port -I{rt}/src/kernel -I{rt}/src/gpu '+game+' -Ibridge -Ibuild/gl/include -Ibuild/deps/SDL3-3.4.0/include -Ibuild/deps/stb -Ibuild/deps/smaa/Textures -Ibuild/native/smaa'
rtobjs=group('game',[source(n) for n in rtfiles]+[P('bus.cpp'),b/'port/xbe.cpp'],rtflags)
finish()


import subprocess,sys
gen=m/'source/gl/gen-gl-bridge.py'
header=P('../kit/extern/glad/include/glad/gl.h')
points=m/'source/gl/gl-entry-points.txt'
guest=b/'gl-bridge-guest.cpp'
if not guest.exists() or guest.stat().st_mtime < max(f.stat().st_mtime for f in (gen,header,points)):
    subprocess.run([sys.executable,gen,header,points,b],check=True)
glflags=f'-I{m}/source/gl -I../kit/extern/glad/include'
globj=group('gl',[P('../kit/extern/glad/src/gl.c')],glflags)
chd=P('build/deps/libchdr')
extra=f'-I{chd}/include -I{chd}/deps/miniz-3.1.1 -I{chd}/deps/lzma-25.01/include -I{chd}/deps/zstd-1.5.7 -I{m}/extern/jsmn -D_FILE_OFFSET_BITS=64'
co=group('chdr',sorted((chd/'src').glob('libchdr_*.c'))+[chd/'deps/miniz-3.1.1/miniz.c',chd/'deps/zstd-1.5.7/zstddeclib.c',chd/'deps/lzma-25.01/src/LzmaDec.c'],extra+' -D_GNU_SOURCE')
wb=group('wb',[b/'gl-bridge-guest.cpp',*P('standalone').glob('*.cpp')],glflags+' '+rtflags+' '+extra)
abi=z/'libcxxabi/src'
abiobj=group('abi',[abi/(n+'.cpp') for n in 'cxa_thread_atexit cxa_guard cxa_virtual cxa_handlers cxa_default_handlers abort_message stdlib_exception stdlib_new_delete stdlib_stdexcept'.split() if (abi/(n+'.cpp')).exists()],cxx+' -D_LIBCXXABI_BUILDING_LIBRARY -D_LIBCXXABI_NO_EXCEPTIONS -D_LIBCPP_BUILDING_LIBRARY -I'+str(cxxsrc))
fsobj=group('files',list((cxxsrc/'filesystem').glob('*.cpp')),cxx+f' -I{cxxsrc} -D_LIBCPP_BUILDING_LIBRARY')
libfs=archive('libfs',fsobj)
args=' '.join(startup+rtobjs+globj+wb+co+lift+pm+abiobj+[libcpp,libfs,libc])
lines.extend(['rule link',f'  command = ld.lld.exe -static --gc-sections --error-limit=0 --build-id=sha1 -T {m}/source/guest/linkscript.T -u Init -u StateSaving -u StateLoaded -u FrameAdvance -u SetGpuBridge -u GetLoadError -u SetButton -u SetAxis -u GetVideoBgra -u GetVideoWidth -u GetVideoHeight -u GetAudio -u GetAudioSampleCount -u GetMemoryDomainCount -u GetMemoryDomainName -u GetMemoryDomainPtr -u GetMemoryDomainSize -u GetMemoryDomainWritable -u __wbxsysinfo -o $out @$out.rsp','  rspfile = $out.rsp','  rspfile_content = $in',f'build {b}/core.wbx: link {args}',f'build core: phony {b}/core.wbx'])
finish()
