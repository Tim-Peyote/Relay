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

    # A tutti in octaves and a fifth, with separate section attacks and a
    # low pitched strike. All three sources are synthesized at concert C4.
    hit = np.zeros_like(t)
    for ratio, level, delay, decay in [(1,.7,.006,5.3), (2,.5,.013,6.6),
                                        (1.5,.32,.018,7.1), (.5,.61,.002,5.8)]:
        u = np.maximum(0, t-delay)
        for detune in [.997, 1.004]:
            for h in range(1, 15):
                hit += (level/h * (1-np.exp(-u*155)) * np.exp(-u*(decay+.49*h))
                        * np.sin(h*(2*np.pi*C4*ratio*detune*u + .24*(1-np.exp(-48*u)))))
    hit += .42 * attack * np.exp(-13*t) * np.sin(.25*phase + 2.4*(1-np.exp(-48*t)))
    write("Orchestra stab", hit)

    organ = sum(level*np.sin(ratio*phase+.019*ratio*np.sin(2*np.pi*5.7*t))
                for ratio,level in [(1,1),(3,.69),(2,.85),(4,.28),(6,.13),(8,.06)])
    organ += .46*np.exp(-18*t)*np.sin(6*phase)
    write("House organ", (1-np.exp(-t/.0018))*organ)
    flute = np.zeros_like(t)
    air = np.random.default_rng(1973).standard_normal(len(t))
    air = np.convolve(air, np.hanning(17)/8, mode="same")
    for cents,delay in [(-6,.014),(0,0),(5,.023)]:
        u = np.maximum(0,t-delay)
        angle = (2*np.pi*C4*2**(cents/1200)*u + .19*np.sin(2*np.pi*4.9*u)*(1-np.exp(-4*u))
                 + .05*np.sin(2*np.pi*.63*u))
        flute += (1-np.exp(-37*u))*(np.sin(angle)+.21*np.sin(2*angle)+.09*np.sin(3*angle))
    write("Tape flute", (flute+.22*air*(.21+np.exp(-8*t))) * (1-np.exp(-t/.006)))

    # One bar of individually playable drum slices. Tails continue across
    # slice boundaries, as on a sampled break. No source recording is used.
    sixteenth = round(RATE * 15 / 168)
    drums = np.zeros(16 * sixteenth)
    rng = np.random.default_rng(411)
    for step in range(16):
        onset = step*sixteenth
        u = np.arange(len(drums)-onset)/RATE
        noise = rng.normal(0, .45, len(u))
        bright = noise - np.convolve(noise, np.ones(7)/7, mode="full")[:len(u)]
        hat = (.23 if step%2==0 else .13) * bright * np.exp(-u*(37 if step==14 else 91))
        hit = hat
        if step in (0, 3, 10):
            hit += .96*np.sin(2*np.pi*51*u + 7.7*(1-np.exp(-53*u)))*np.exp(-15*u)
        if step in (4, 7, 9, 12, 15):
            strength = 1 if step in (4,12) else .31
            shell = np.sin(2*np.pi*178*u+1.6*(1-np.exp(-68*u))) + .34*np.sin(2*np.pi*292*u)
            hit += strength*(.67*shell*np.exp(-30*u) + .91*bright*np.exp(-21*u))
        drums[onset:] += (1-np.exp(-1800*u))*hit
    write("Relay spring break", np.tanh(drums*1.35))


if __name__ == "__main__":
    main()
