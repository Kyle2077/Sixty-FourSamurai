"""Export the standalone GPU render at normal speed and in slow motion."""
from pathlib import Path
import json
import subprocess as sp
import tempfile

here = Path(__file__).resolve().parent
exe = str(here/'WaterJet.exe')
sp.run([exe, '--smoke'], check=True, timeout=60)
with tempfile.TemporaryDirectory() as tmp:
    raw = Path(tmp)/'jet.bgra'
    def capture(samples, fixed=False):
        frames = ''.join(f'{t:.7f} {a:.7f} {h:.4f}\n' for t,a,h in samples)
        sp.run([exe, '--export-fixed' if fixed else '--export'], cwd=tmp,
               input=frames.encode(), check=True, timeout=90)
        assert raw.stat().st_size == 960*720*4*len(samples)
    def encode(*args):
        sp.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','rawvideo',
                '-pixel_format','bgra','-video_size','960x720','-framerate','60',
                '-i',str(raw),'-an',*args],check=True,cwd=here)
    def video(name,n):
        encode('-c:v','libx264','-preset','fast','-crf','15','-pix_fmt','yuv420p',
               '-movflags','+faststart',name)
        info=json.loads(sp.check_output(['ffprobe','-v','error','-show_streams','-of','json',str(here/name)]))
        assert len(info['streams'])==1 and int(info['streams'][0]['nb_frames'])==n
        print(name,n,'frames')
    frames = [(i/60,0,1) for i in range(75)]*2
    frames += [(i/240,0,1) for i in range(252)]
    frames += [(i/150,i*.008,1) for i in range(168)]
    capture(frames)
    video('WaterJet.mp4',len(frames))
    encode('-vf',r'select=eq(n\,19)','-frames:v','1','Peak.png')
    frames = [(i/90,0,h) for h in (.65,1,1.3,1.55) for i in range(108)]
    capture(frames,True)
    video('Height.mp4',len(frames))
