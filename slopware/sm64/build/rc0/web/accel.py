"""accel.py: web/accel.c from Python: ctypes on the PC, the page's WebAssembly there. call(name, args): numbers, bytes and arrays; those in `back` are changed"""
import os, sys
import numpy as np
if sys.platform == 'emscripten':
    import js
    from pyodide.ffi import to_js

    def call(name, *args, back=()):
        a = [to_js(np.ascontiguousarray(x).view(np.uint8).reshape(-1) if isinstance(x, np.ndarray) else np.frombuffer(x, np.uint8)) if isinstance(x, (np.ndarray, bytes, bytearray)) else x for x in args]
        r = js.accelCall(name, to_js(a))
        for i in back:
            args[i].reshape(-1).view(np.uint8)[:] = np.asarray(a[i].to_py())
        return r
else:
    import ctypes
    _here = os.path.dirname(os.path.abspath(__file__)); _so = _here + '/_accel.bin'
    if not os.path.exists(_so):
        assert os.system('gcc -O2 -ffp-contract=off -shared -fPIC -o %s.%d %s/accel.c && mv %s.%d %s' % (_so, os.getpid(), _here, _so, os.getpid(), _so)) == 0
    _lib = ctypes.CDLL(_so)

    def call(name, *args, back=()):
        return getattr(_lib, name)(*(x.ctypes.data_as(ctypes.c_void_p) if isinstance(x, np.ndarray) else bytes(x) if isinstance(x, bytearray) else ctypes.c_double(x) if isinstance(x, float) else x for x in args))


def mio0(buf, off):
    b = buf[off:off + (1 << 21)] if len(buf) - off > 1 << 21 else buf[off:]
    out = np.zeros(call('mio0', bytes(b[:16]), 0), np.uint8)
    n = int.from_bytes(b[12:16], 'big') + len(out)      # no more than that is read
    call('mio0', bytes(b[:n]), out, back=(1,))
    return out.tobytes()
