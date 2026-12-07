"""Render Relay's original stereo 168 BPM break. Each sixteenth is a slice."""
from pathlib import Path
import wave

import numpy as np

RATE = 48000
STEP = round(15 * RATE / 168)
rng = np.random.default_rng(8142)


def band_noise(n, short, long):
    noise = rng.normal(0, 1, n)
    def smooth(width):
        return np.convolve(noise, np.ones(width) / width, mode="full")[:n]
    return smooth(short) - smooth(long)


def shell(t, modes):
    return sum(gain * np.exp(-t / decay) * np.sin(2 * np.pi * hz * t)
               for hz, gain, decay in modes)


def kick(t, strength):
    # The beater relaxes to a 53 Hz shell; the front head rings at 86 Hz.
    phase = 2*np.pi*(53*t + 1.65*(1-np.exp(-58*t)))
    beater = band_noise(len(t), 4, 29)*np.exp(-t/.005)
    return strength*(np.sin(phase)*np.exp(-t/.104) + .21*beater +
                     .24*np.sin(2*np.pi*86*t)*np.exp(-t/.040))


def snare(t, strength):
    bend = 1+.08*strength*np.exp(-t/.016)
    drum = shell(t*bend, [(174,.93,.079),(261,.46,.049),(343,.23,.033),(467,.16,.022)])
    wires = band_noise(len(t), 2, 20)*(1-np.exp(-t/.0013))*np.exp(-t/(.047+.055*strength))
    stick = band_noise(len(t), 3, 37)*np.exp(-t/.0027)
    return strength*(.67*drum + (1.1+.77*strength)*wires + .49*stick)


def hat(t, opened):
    mod = np.sin(2*np.pi*t*1313 + .8*np.sin(2*np.pi*t*811))
    bell = sum(np.sin(2*np.pi*t*f + 1.4*mod + rng.uniform(-np.pi,np.pi))
               for f in [3929,5531,6823,8009])*.17
    return (bell+.82*band_noise(len(t),1,5))*np.exp(-t/(.111 if opened else .021))


def main():
    drums=np.zeros((16*STEP,2))
    def add(step, late_ms, fn, pan):
        start=step*STEP+round(RATE*late_ms/1000)
        t=np.arange(len(drums)-start)/RATE
        hit=fn(t)*(1-np.exp(-t/.00045))
        drums[start:,0]+=hit*np.sqrt(1-pan)
        drums[start:,1]+=hit*np.sqrt(pan)
    for step,amp in [(0,1.10),(3,.78),(10,1.02)]:
        add(step,0,lambda t:kick(t,amp),.50)
    for step,amp,late in [(4,1,1.6),(7,.34,4.0),(9,.42,3.8),(12,1.13,1.2),(15,.47,3.4)]:
        add(step,late,lambda t:snare(t,amp),.47)
    for step in range(16):
        gain=(.27,.09,.20,.14)[step%4]
        add(step,1.3 if step%2 else .3,lambda t:gain*hat(t,step==14),.66)
    # Opposite-side reflections put the individual hits in the same room.
    source=drums.copy()
    for ms,gain in [(6.7,.145),(12.3,.102),(19.9,.072),(31.1,.044)]:
        lag=round(RATE*ms/1000)
        drums[lag:]+=gain*source[:-lag,::-1]
    drums=.70*drums+.30*np.tanh(2.4*drums)
    drums[-72:]*=np.linspace(1,0,72)[:,None]
    pcm=np.rint(drums*(28500/np.max(np.abs(drums)))).astype('<i2')
    path=Path(__file__).resolve().parents[1]/'app/factory/Rivet break.wav'
    with wave.open(str(path),'wb') as f:
        f.setparams((2,2,RATE,0,'NONE','not compressed'));f.writeframes(pcm.tobytes())


if __name__=='__main__':
    main()
