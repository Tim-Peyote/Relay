"""Generate the original C4 source tones used by Relay's sampler and granulator."""
from pathlib import Path
import wave

import numpy as np

RATE = 48000
C4 = 440 * 2 ** (-9 / 12)
OUT = Path(__file__).resolve().parents[1] / "app" / "factory"


def write(name, x):
    fade = int(.018 * RATE)
    x[-fade:] *= np.linspace(1, 0, fade)
    pcm = np.rint(x / np.max(np.abs(x)) * 24576).astype("<i2")
    with wave.open(str(OUT / (name + ".wav")), "wb") as wav:
        wav.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        wav.writeframes(pcm.tobytes())


def main():
    t = np.arange(2 * RATE) / RATE
    phase = 2 * np.pi * C4 * t
    attack = 1 - np.exp(-t / .002)
    tine = np.sin(phase + 1.8 * np.exp(-5.1*t) * np.sin(phase*2.003))
    tine += .23 * np.exp(-3*t) * np.sin(phase*6.19)
    write("Felt tine", attack * tine * np.exp(-2.6*t))
    glass = sum(level * np.sin(phase*ratio) * np.exp(-decay*t)
                for ratio, level, decay in [(1, 1, 1.8), (2.71, .38, 2.2),
                                             (4.09, .22, 2.8), (6.83, .1, 4.7)])
    write("Glass strike", attack * glass)

    bow = np.zeros_like(t)
    vibrato = .10 * np.sin(2*np.pi*5.1*t) * (1-np.exp(-3*t))
    for h in range(1, 23):
        level = (1 + .4*np.cos(h*.84))/h
        bow += level * (1-np.exp(-t*(27+2*h))) * np.sin(h*(phase+vibrato))
    write("Bowed wire", bow * (.74+.18*np.sin(2*np.pi*.62*t)))
    vowel = np.zeros_like(t)
    for h in range(1, 25):
        hz = h*C4
        formant = .09/h + sum(level*np.exp(-.5*((hz-center)/width)**2)
                              for center,width,level in [(570,120,.85),(1040,160,.55),(2540,240,.14)])
        for ratio,offset in [(.998,0), (1,.13), (1.003,.31)]:
            vowel += formant * np.sin(h*(phase*ratio+offset+.026*np.sin(2*np.pi*4.8*t+offset)))
    write("Vowel ensemble", vowel * (1-np.exp(-t/.022)) * (.83+.17*np.cos(2*np.pi*.52*t)))


if __name__ == "__main__":
    main()
