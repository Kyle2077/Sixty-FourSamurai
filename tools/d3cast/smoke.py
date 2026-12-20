"""D3D11 software-device check. No game boot or writes to settings / saves."""
from pathlib import Path
import os,subprocess,shutil
here=Path(__file__).resolve().parent
rt=here.parents[1]/'recomp/runtime'
lab=Path(os.environ['D3LAB'])
hd=(rt/'hd3d.cpp').read_text(encoding='utf8')
def part(start,end):return hd[hd.index(start):hd.index(end,hd.index(start))]
code='''#include "hd3d.h"
#include <string>
#include <cassert>
void fe_shader_ready(){}
struct {bool haoh_d3=true;} g_settings;
'''+part('#define WIN32_LEAN_AND_MEAN','const char* kShaderComp')+part('typedef HRESULT(WINAPI* D3DCompileFn','bool make_tex(')+'''
#include "haoh_draw.h"
#include "haoh_mask.h"
#include "cast_draw.h"
}
'''+part('bool haoh_has_block(uint32_t id','float hd3d_wide_factor')+(here/'smoke.inc').read_text(encoding='utf-8-sig')
(lab/'smoke.cpp').write_text(code,encoding='utf8')
for f in ['haoh.d3m','haoh.hdm','nako.d3m','genjuro.d3m','ukyo.d3m','galford.d3m','hanzo.d3m','shiki.d3m','rimururu.d3m','sogetsu.d3m','kazuki.d3m','hanma.d3m']:
    if lab!=here.parents[1]: shutil.copy2(here.parents[1]/f,lab/f)
subprocess.run(['clang++','-std=c++17','-static','-I',rt,'smoke.cpp','-ld3d11','-o','smoke.exe'],cwd=lab,check=True)
subprocess.run([lab/'smoke.exe',Path(os.environ['D3ROOT'])/'roms/sams64/002-tx01a.13'],cwd=lab,check=True)
