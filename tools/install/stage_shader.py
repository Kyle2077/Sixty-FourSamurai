"""Build the SS64 stage pixel shader once, outside the game frame loop.

The game checks the exact HLSL string before using the result. Other build
systems, older compilers and stale headers keep the runtime compilation path.
"""
import ctypes as ct
from pathlib import Path
import re


def shader_text(runtime):
    source = (runtime / 'hd3d.cpp').read_text(encoding='utf-8')
    block = source.split('const char* kShader3D = ', 1)[1].split('const char* kShaderComp', 1)[0]
    block = re.sub(r'(?m)^#include "([^"]+)"', lambda m: (runtime / m[1]).read_text(encoding='utf-8'), block)
    return ''.join(m[2] for m in re.finditer(r'R"(\w*)\((.*?)\)\1"', block, re.S)).encode()


class Blob(ct.Structure):
    _fields_ = [('vtable', ct.POINTER(ct.c_void_p))]

    def data(self):
        pointer = ct.WINFUNCTYPE(ct.c_void_p, ct.c_void_p)(self.vtable[3])
        size = ct.WINFUNCTYPE(ct.c_size_t, ct.c_void_p)(self.vtable[4])
        return ct.string_at(pointer(ct.byref(self)), size(ct.byref(self)))

    def release(self):
        ct.WINFUNCTYPE(ct.c_ulong, ct.c_void_p)(self.vtable[2])(ct.byref(self))


def build(runtime, headers):
    target = Path(headers) / 'stage_ps.inc'
    source = shader_text(Path(runtime))
    dll = ct.WinDLL('d3dcompiler_47.dll')
    code, errors = ct.POINTER(Blob)(), ct.POINTER(Blob)()
    try:
        status = dll.D3DCompile(source, ct.c_size_t(len(source)), b'hd3d', None, None,
                                b'ps', b'ps_5_0', 1 << 15, 0, ct.byref(code), ct.byref(errors))
        if status:
            raise RuntimeError(errors.contents.data().decode(errors='replace') if errors else str(status))
        data = code.contents.data()
    finally:
        for blob in (code, errors):
            if blob:
                blob.contents.release()
    assert data.startswith(b'DXBC') and b')SS64_PS"' not in source
    rows = [','.join(map(str, data[i:i+24])) for i in range(0, len(data), 24)]
    target.write_bytes(b'static const char stageSource[] = R"SS64_PS(' + source +
                       b')SS64_PS";\nstatic const unsigned char stageCode[] = {\n' +
                       ',\n'.join(rows).encode() + b'\n};\n')
    return len(data)
