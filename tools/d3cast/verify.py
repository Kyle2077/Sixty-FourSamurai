from pathlib import Path
import ctypes as c,re,time
runtime=Path(__file__).resolve().parents[2]/'recomp/runtime'
def read(s):return (runtime/s).read_text(encoding='utf-8-sig')
def raw(s):return ''.join(t[1] for t in re.findall(r'R"(\w*)\((.*?)\)\1"',s,re.S))
hd=read('hd3d.cpp')
prefix=hd[hd.index('const char* kShader3D'):hd.index('float4 shade(')]
prefix=raw(re.sub(r'#include "([^"]+)"',lambda m:read(m[1]),prefix)+'\n)"')
compile=c.WinDLL('d3dcompiler_47.dll').D3DCompile
ptr=c.c_void_p
def data(blob):
    vt=c.cast(blob,c.POINTER(c.POINTER(ptr)))[0]
    return c.string_at(c.WINFUNCTYPE(ptr,ptr)(vt[3])(blob),c.WINFUNCTYPE(c.c_size_t,ptr)(vt[4])(blob))
def check(code,entry,profile,flags=0):
    b=ptr();e=ptr()
    src=code.encode()
    t=time.time()
    status=compile(src,c.c_size_t(len(src)),b'cast',None,None,entry,profile,flags,0,c.byref(b),c.byref(e))
    if status:
        print(data(e).decode(errors='replace')[:1200])
        for k in re.findall(r'cast\((\d+),',data(e).decode(errors='replace'))[:4]:print(k,code.splitlines()[int(k)-1])
        return False
    print(entry,len(data(b)),round(time.time()-t,2))
    return True
if __name__=='__main__':
    ok=True
    for who in 'nguahsroky':
        print(who)
        code=prefix+raw(read('cast_'+who+'.h'))
        ok &= check(code,b'cps',b'ps_5_0')
        if who in 'noy':ok &= check(code,b'cvs',b'vs_5_0')
    assert ok
