from pathlib import Path
import numpy as np
# Root samples include an original transient and loops ending on a complete cycle.
root=Path(__file__).resolve().parents[1]
out=root/'vendor/keys';out.mkdir(exist_ok=True)
bank=[]
for kind in range(2):
 for note in [36,48,60,72,84]:
  hz=440*2**((note-69)/12); period=round(24000/hz); sr=period*hz
  t=np.arange(360*period if kind==0 else 96000)/sr; phase=t*hz*2*np.pi
  if kind==0:
   v=np.zeros(len(t))
   # The sampled 16-foot organ has a strong third and sixth partial.
   amps=[1,.76,.80,.028,.027,.29,.012,.065]; phase0=[0,.35,1.2,.3,.2,-.6,.1,.7]
   for j,(a,p) in enumerate(zip(amps,phase0),1):
    if hz*j<.45*sr:v+=a*np.sin(j*phase+p)*(1+(.09*j)*np.exp(-t/.016))
   v*=1-np.exp(-t/.0018)
  else:
   v=np.zeros(len(t))
   for j,a in enumerate([1,.56,.45,.28,.21,.17,.13,.09,.07,.07,.05,.04,.031,.023],1):
    if hz*j>.44*sr:continue
    for detune,weight in [(1,.65),(1.00085,.35)]:
     v+=weight*a*np.sin(j*phase*detune*np.sqrt(1+.00007*j*j)+j*.17)*(.22*np.exp(-t*(.9+.38*j))+.78*np.exp(-t*(.26+.18*j)))
   v*=(1-np.exp(-t/.0014))*np.minimum(1,(len(t)-1-np.arange(len(t)))/(sr*.2))
  bank.append(np.rint(v*26000/max(abs(v))).astype('<i2').tobytes())
# Extra bass keygroups keep the upper drawbars present below C2. Each
# response is relative to its fundamental, measured in an Organ 2 solo.
for note, levels in [(31, [0, 1.3, -2.5, -23.5, -30.7, -3.0, -36.7]),
                     (34, [0, -.7, -1.2, -35.2, -31.3, -7.5, -35.9])]:
 hz=440*2**((note-69)/12); period=round(24000/hz)
 t=np.arange(360*period)/(period*hz); phase=2*np.pi*hz*t
 v=np.zeros(len(t))
 for harmonic,(db,offset) in enumerate(zip(levels,[0,.35,1.2,.3,.2,-.6,.1]),1):
  v+=10**(db/20)*np.sin(harmonic*phase+offset)*(1+.09*harmonic*np.exp(-t/.016))
 v*=1-np.exp(-t/.0018)
 bank.append(np.rint(v*26000/max(abs(v))).astype('<i2').tobytes())
(out/'club-keys.pcm').write_bytes(b''.join(bank))
print([len(x)//2 for x in bank])
