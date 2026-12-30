from pathlib import Path
import ctypes as c, array, json, hashlib
root=Path(__file__).resolve().parents[2];libs=root.parent/'reference/openmpt/usr/lib/x86_64-linux-gnu'
for name in ['libmpg123.so.0','libvorbisfile.so.3']:c.CDLL(str(libs/name),mode=c.RTLD_GLOBAL)
lib=c.CDLL(str(libs/'libopenmpt.so.0'))
lib.openmpt_module_create_from_memory.argtypes=[c.c_void_p,c.c_size_t,c.c_void_p,c.c_void_p,c.c_void_p];lib.openmpt_module_create_from_memory.restype=c.c_void_p
lib.openmpt_module_read_interleaved_stereo.argtypes=[c.c_void_p,c.c_int32,c.c_size_t,c.POINTER(c.c_int16)];lib.openmpt_module_read_interleaved_stereo.restype=c.c_size_t
lib.openmpt_module_destroy.argtypes=[c.c_void_p]
def render(name):
 data=(root/'out/audio-tests'/(name+'.it')).read_bytes();buf=c.create_string_buffer(data)
 mod=lib.openmpt_module_create_from_memory(buf,len(data),None,None,None);assert mod,name
 samples=(c.c_int16*(64000*2))()
 try:n=lib.openmpt_module_read_interleaved_stereo(mod,32000,64000,samples)
 finally:lib.openmpt_module_destroy(mod)
 assert n==64000,(name,n)
 result=array.array('h',samples)
 out=root/'out/audio-it-reference';out.mkdir(exist_ok=True)
 (out/(name+'.pcm')).write_bytes(result.tobytes())
 return result
audio={n:render(n) for n in ['base','fine','offset','offset-reference','map','map-reference','multisample','multisample-reference','muted','missing-instrument','missing-reference','stereo','zero-instrument','zero-instrument-reference']}
def hz(audio):
 left=audio[16000:48000:2];cross=[i for i in range(1,len(left)) if left[i-1]<=0<left[i]]
 return (len(cross)-1)*32000/(cross[-1]-cross[0])
ratio=hz(audio['fine'])/hz(audio['base']);print('OpenMPT fine ratio',ratio);assert abs(ratio-8363/10000)<0.004,ratio
errors={}
for a,b in [('offset','offset-reference'),('map','map-reference'),('multisample','multisample-reference'),('missing-instrument','missing-reference'),('zero-instrument','zero-instrument-reference')]:
 error=max(abs(i-j) for i,j in zip(audio[a][1000:],audio[b][1000:]));errors[a]=error;print(a,'max PCM difference',error);assert error<=3,(a,error)
assert max(map(abs,audio['muted']))<=1
stereo_right=array.array('h',audio['stereo']);stereo_right[::2]=audio['stereo'][1::2]
assert abs(hz(audio['stereo'])/hz(stereo_right)-2)<0.01
report=dict(status='passed',renderer='libopenmpt 0.6.1-1 Ubuntu Jammy',fine_ratio=ratio,reference_pcm_errors=errors,
 library_sha256=hashlib.sha256((libs/'libopenmpt.so.0').read_bytes()).hexdigest(),
 fixture_sha256={n:hashlib.sha256((root/'out/audio-tests'/(n+'.it')).read_bytes()).hexdigest() for n in audio})
(root/'out/audio-it-reference/reference.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
