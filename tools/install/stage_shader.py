"""Build the SS64 stage pixel shader once, outside the game frame loop.

The game checks the exact HLSL string before using the result. Other build
systems, older compilers and stale headers keep the runtime compilation path.
"""
import ctypes as ct
from pathlib import Path
import re


def raw_hlsl(runtime, block):
    block = re.sub(r'(?m)^#include "([^"]+)"', lambda m: (runtime / m[1]).read_text(encoding='utf-8'), block)
    return ''.join(m[2] for m in re.finditer(r'R"(\w*)\((.*?)\)\1"', block, re.S)).encode()


def shader_text(runtime):
    source = (runtime / 'hd3d.cpp').read_text(encoding='utf-8')
    block = source.split('const char* kShader3D = ', 1)[1].split('const char* kShaderComp', 1)[0]
    return raw_hlsl(runtime, block)


class Blob(ct.Structure):
    _fields_ = [('vtable', ct.POINTER(ct.c_void_p))]

    def data(self):
        pointer = ct.WINFUNCTYPE(ct.c_void_p, ct.c_void_p)(self.vtable[3])
        size = ct.WINFUNCTYPE(ct.c_size_t, ct.c_void_p)(self.vtable[4])
        return ct.string_at(pointer(ct.byref(self)), size(ct.byref(self)))

    def release(self):
        ct.WINFUNCTYPE(ct.c_ulong, ct.c_void_p)(self.vtable[2])(ct.byref(self))


def compile_hlsl(source, entry, profile):
    # Match hd3d.cpp including the lower optimization level used for large actors.
    flags = 0 if entry in ('hps', 'cps') else 1 << 15
    dll = ct.WinDLL('d3dcompiler_47.dll')
    code, errors = ct.POINTER(Blob)(), ct.POINTER(Blob)()
    try:
        status = dll.D3DCompile(source, ct.c_size_t(len(source)), b'hd3d', None, None,
                                entry.encode(), profile.encode(), flags, 0, ct.byref(code), ct.byref(errors))
        if status:
            raise RuntimeError(errors.contents.data().decode(errors='replace') if errors else str(status))
        data = code.contents.data()
    finally:
        for blob in (code, errors):
            if blob:
                blob.contents.release()
    assert data.startswith(b'DXBC') and b')SS64_PS"' not in source
    return data


def build(runtime, headers):
    target = Path(headers) / 'stage_ps.inc'
    source = shader_text(Path(runtime))
    data = compile_hlsl(source, 'ps', 'ps_5_0')
    rows = [','.join(map(str, data[i:i+24])) for i in range(0, len(data), 24)]
    target.write_bytes(b'static const char stageSource[] = R"SS64_PS(' + source +
                       b')SS64_PS";\nstatic const unsigned char stageCode[] = {\n' +
                       ',\n'.join(rows).encode() + b'\n};\n')
    return len(data)


def actor_sources(runtime):
    """Mirror the actual source strings assembled by haoh_draw and cast_draw."""
    def read(name):
        return (runtime / name).read_text(encoding='utf-8-sig')

    stage = shader_text(runtime)
    prefix = stage[:stage.index(b'float4 shade(')]
    yield prefix + raw_hlsl(runtime, read('haoh_shader.h')), ('hvs', 'hps')
    # The first actor drawn supplies the shared input layout. Any actor may
    # be first, and Sogetsu also uses his own vertex program.
    for name in re.findall(r'^#include "(cast_\w+\.h)"', read('cast_draw.h'), re.M):
        yield prefix + raw_hlsl(runtime, read(name)), ('cvs', 'cps')
    yield raw_hlsl(runtime, read('haoh_mask.h')), ('cover',)


def build_actors(runtime, headers):
    """Embed immutable DXBC. The runtime still supports a missing or stale file."""
    target = Path(headers) / 'actor_shaders.inc'
    arrays, table, unique = [], [], {}
    for index, (src, entries) in enumerate(actor_sources(Path(runtime))):
        if not src or b')SS64_ACTOR"' in src:
            raise ValueError('Invalid character shader source')
        name = f'actorSrc{index}'
        arrays.append(f'static const char {name}[]=R"SS64_ACTOR('.encode() + src + b')SS64_ACTOR";\n')
        for entry in entries:
            profile = 'cs_5_0' if entry == 'cover' else entry[1:] + '_5_0'
            data = compile_hlsl(src, entry, profile)
            if data not in unique:
                symbol = f'actorCode{len(unique)}'
                unique[data] = symbol
                rows = [','.join(map(str, data[i:i+32])) for i in range(0, len(data), 32)]
                arrays.append((f'static const unsigned char {symbol}[]={{\n' +
                               ',\n'.join(rows) + '\n};\n').encode())
            symbol = unique[data]
            table.append(f'{{"{entry}","{profile}",{name},{symbol},sizeof({symbol})}},\n')
    target.write_bytes(b''.join(arrays) + b'static const ActorShader actorShaders[]={\n' +
                       ''.join(table).encode() + b'};\n')
    return len(table)
