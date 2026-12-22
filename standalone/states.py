"""Exercise repeated full states against Chimera's public engine API on Windows."""
import ctypes as c, hashlib, os, sys
from pathlib import Path as P
b=P("build/standalone").resolve()
rom=P("../roms").resolve()
folder=P(r'H:\EMULADORES\chimera Nightly 2026-12-12 (414da0c9)\lib')
dllpath=os.add_dll_directory(str(folder))
lib=c.CDLL(str(folder/'libchimera.dll'))
err=c.c_char_p()
def fn(name,ret,*args):
    f=getattr(lib,'ce_'+name)
    f.argtypes=args
    f.restype=ret
    return f
ptr,txt,num,size=c.c_void_p,c.c_char_p,c.c_int,c.c_uint64
project=fn('project_open',ptr,txt,ptr)(os.fsencode(b/'test-aim.chimeraProject'),c.byref(err))
assert project,err.value
fn('project_resolve_dir',num,ptr,txt)(project,os.fsencode(rom))
fn('gl_request',None,num)(1)
s=fn('session_open_project',ptr,txt,ptr,txt,ptr,ptr,ptr,num,num,ptr)(os.fsencode(b/'dev.chimeraCore'),project,None,None,None,None,0,0,c.byref(err))
assert s,err.value
save=fn('session_save_state',ptr,ptr,ptr)
load=fn('session_load_state',num,ptr,ptr,size)
advance=fn('session_frame_advance',num,ptr,size,num)
video=fn('session_video',ptr,ptr)
width=fn('session_video_width',num,ptr)
height=fn('session_video_height',num,ptr)
axis=fn('session_set_axis',None,ptr,num,num)
error=fn('session_last_error',txt,ptr)
def tick(i):
    axis(s,0,-5743);axis(s,1,22)
    buttons=16 if i%100<6 else 1 if 50<=i%100<54 else 0
    assert advance(s,buttons,1)>=0,error(s)
def sequence(first,count):
    frames=[]
    for i in range(first,first+count):
        tick(i)
        frames.append(hashlib.sha256(c.string_at(video(s),width(s)*height(s)*4)).hexdigest())
    return frames
def capture():
    n=size()
    addr=save(s,c.byref(n))
    assert addr,error(s)
    print('state bytes',n.value,flush=True)
    return c.string_at(addr,n.value)
target=int(sys.argv[1])
for i in range(target):
    tick(i)
    if i%300==0:print('frame',i,flush=True)
a=capture()
ref=sequence(target,12)
bstate=capture()
ref2=sequence(target+12,12)
print('moving',len(set(ref+ref2)),flush=True)
assert len(set(ref+ref2))>1
bad=0
for i in range(8):
    data,expected,first=(a,ref,target) if i%3!=2 else (bstate,ref2,target+12)
    assert load(s,data,len(data))==0,error(s)
    result=sequence(first,len(expected))
    delta=sum(x!=y for x,y in zip(result,expected))
    print('load',i+1,'frame',first,'changed',len(set(result)),'mismatches',delta,flush=True)
    bad+=delta
fn('session_free',None,ptr)(s)
fn('project_free',None,ptr)(project)
assert bad==0,bad
