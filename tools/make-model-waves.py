#!/usr/bin/env python3
"""Build original Relay multisounds for the M1 and D-50 program readers.

All sources are generated here. The layer IDs follow the oscillator tables in
the two owners' manuals. No sample data comes from a hardware or plugin ROM.
Requires NumPy. Output is little-endian 16-bit mono at 24.2 kHz.
"""
from pathlib import Path
import struct
import numpy as np

RATE = 24200
PITCH = 220.0
PERIOD = 110
TAU = 2 * np.pi
DEST = Path(__file__).resolve().parents[1] / "app/factory/model-waves.rwp"

M1 = """
piano tine tine clav harpsi organ organ organ guitar guitar
electric sitar sitar upright bass bass fretless synbass synbass vibes
bell tubular bell kalimba kalimba mallet flute pipe bottle choir
choir strings brass brass sax mute trumpet tuba reed koto
bamboo rhythm lore lore flex windbell pole pole block block
snap pop drop drop breath breath pluck pluck vibes vibes
hammer metal metal pick dirt dirt slap slap slap wire
pipe ping choir choir choir choir choir tine tine tine
piano clav vibes synbass bass bell organ organ choir square
spectrum saw spectrum pulse pulse spectrum spectrum spectrum tri sine
""".split()
D50 = """
marimba vibes xylo xylo block hammer tom kalimba pluck chink
agogo triangle bell wire pick piano piano piano harpsi harp
organ guitar nylon electric electric dirt bass pop slap upright
reed breath steam pipe flute guiro pipe flute lip lip
trumpet brass upright cello violin strings pizz organ organ organ
tine tine clav harpsi bass upright bass fretless electric cello
violin reed sax sax choir choir choir spectrum spectrum spectrum
spectrum spectrum spectrum spectrum choir noise
""".split()
DRUM = """
kick kick kick snare snare snare snare stick tom tom
hatc hato hatc hato crash conga conga timbale timbale cowbell
clap tamb tom ride rap whip shaker pole block snap
drop vibes hammer metal pluck flex windbell tubular tubular tubular
tubular bell click click
""".split()
assert (len(M1),len(D50),len(DRUM)) == (100,76,44)

# Partials are in ratios of the fundamental. Individual modal decay matters for
# wood, bars and struck metal. It also keeps the attack from being a static EQ.
MODES = {
    "marimba": (1,4,9.3), "vibes": (1,3.98,9.99,13.3),
    "mallet": (1,2.77,5.48,8.3), "xylo": (1,3,6.1,10.4),
    "bell": (1,2.39,3,4.14,5.43,6.72), "tubular": (1,1.51,2,2.57,3.21,4.02),
    "windbell": (1,1.253,1.502,2.38,4.12), "kalimba": (1,5.94,14.7),
    "block": (1,2.64,4.55), "bamboo": (1,3.12,6.2), "bottle": (1,2.23,4.3),
    "ping": (1,2.76,5.4), "pole": (1,2.92,5.58), "hammer": (1,2.61,4.2,7),
    "metal": (1,1.43,1.91,2.6,4.13,7.23), "chink": (1,2.4,4.8,7.57),
    "agogo": (1,1.83,2.95,5.3), "triangle": (1,1.53,2.63,3.4,6.78),
    "wire": (1,1.992,3.04,5.19,7.33), "flex": (1,2.13,4.4),
    "cowbell": (1,1.48,2.97,4.43)
}
STRINGS = {"piano","clav","harpsi","guitar","electric","sitar","upright","bass",
           "fretless","koto","pluck","pick","dirt","slap","nylon","harp","pizz"}
FORMANTS = {"choir":(610,1120,2580),"sax":(630,1320,2450),"reed":(570,1600,2950),
            "mute":(1400,2200,3200),"trumpet":(820,1850,2920),"brass":(610,1380,2450),
            "tuba":(320,680,1190),"cello":(380,780,1800),"strings":(480,1320,2700),
            "violin":(600,1500,2900),"lip":(420,1090,2500)}
NOISES = {"breath","steam","noise","hatc","hato","crash","ride","tamb","shaker",
          "snare","stick","clap","rap","whip","snap","guiro","click"}
SUSTAIN = set(FORMANTS) | {"flute","pipe","organ","synbass","lore","rhythm","spectrum","noise"}

def sound(kind, index, mode, looped):
    seed = 41 + index + 313 * mode
    rng = np.random.default_rng(seed)
    variation = rng.uniform(.86,1.14)
    periods = 272 if looped else (330 if kind in STRINGS or kind in ("tine","bell","tubular") else 140)
    if mode == 1 and not looped:
        periods = 40 + (17*index) % 46
    t = np.arange(periods*PERIOD) / RATE
    angle = TAU*PITCH*t
    noise = rng.normal(0,1,len(t))
    # Frequency-shaped noise for breath at a mouthpiece, brushes, and pick transients.
    freq = np.fft.rfftfreq(len(t), 1/RATE)
    def band(lo,hi):
        curve = (1-np.exp(-(freq/lo)**2)) * np.exp(-(freq/hi)**4)
        return np.fft.irfft(np.fft.rfft(noise)*curve,n=len(t))
    air = band(580,7100)
    if kind in MODES:
        y = np.zeros_like(t)
        for k,r in enumerate(MODES[kind]):
            decay = (1.0 if kind in ("bell","tubular","windbell","triangle","vibes") else .28)*variation
            bend = .013*np.exp(-78*t) if kind=="flex" else 0
            y += np.sin(angle*r+bend)/(1+k*.82) * np.exp(-t*(1+.8*k)/decay)
        y += air*.15*np.exp(-100*t)
    elif kind in STRINGS:
        bright = .91 if kind in ("clav","sitar","harpsi","dirt","koto","electric") else 1.5
        position = rng.uniform(.12,.28)
        y = np.zeros_like(t)
        for k in range(1,38):
            stiffness = .00008 if kind=="piano" else .000015
            phase = angle*k*np.sqrt(1+stiffness*k*k)
            strength = np.sin(np.pi*k*position) / k**bright
            decay = .5 if looped else (.66 + .11*k) / variation
            y += strength*np.cos(phase)*np.exp(-t*decay)
        y += air*(.29 if kind in ("slap","pick","harpsi") else .10)*np.exp(-t*95)
        if kind in ("dirt","sitar"):
            y = np.tanh((1.7 if kind=="dirt" else 1.35)*y+.22)
    elif kind in FORMANTS:
        y = np.zeros_like(t)
        centers = np.array(FORMANTS[kind])*variation
        for k in range(1,45):
            hz = k*PITCH
            shape = (.13 + 2.8*np.exp(-((hz-centers)/[200,280,450])**2).sum())/k**.97
            if kind=="reed" and k%2==0: shape *= .28
            depth = .007 if kind in ("choir","strings","cello","violin") else .002
            y += shape*np.sin(k*angle+depth*k*np.sin(TAU*(4.4+.2*variation)*t))
        y = y*(1-np.exp(-t*(28 if kind in ("choir","strings") else 85))) + .06*air*np.exp(-10*t)
    elif kind in NOISES:
        bp = band(3000 if kind in ("hatc","hato","crash","ride","shaker") else 300,9500)
        if kind in ("hatc","hato","ride","crash","tamb"):
            metallic = sum(np.sin(angle*r + 1.6*np.sin(angle*r*.773)) for r in (3.17,4.62,6.93,9.14,13.51))/4
            decay = {"hatc":36,"hato":7,"ride":3.4,"crash":3,"tamb":9}[kind]
            y = (.64*bp+metallic)*np.exp(-decay*t)
        elif kind in ("snare","stick","click"):
            shell = np.sin(TAU*((173+index*2)*t+.8*(1-np.exp(-40*t))))
            y = .8*shell*np.exp(-29*t) + bp*np.exp(-t*(16 if kind=="snare" else 115))
        elif kind in ("clap","snap","rap","whip"):
            env = np.exp(-23*t)
            for d in (.014,.029): env += (t>=d)*np.exp(-110*np.maximum(t-d,0))
            y = bp*env
        else:
            env = (1-np.exp(-40*t))*(1 if looped else np.exp(-5*t))
            y = bp*env*(.67+.33*np.sin(23*angle/PITCH) if kind=="guiro" else env)
    elif kind in ("kick","tom","conga","timbale","drop","pop"):
        end = {"kick":49,"tom":101,"conga":190,"timbale":289,"drop":410,"pop":310}[kind]*variation
        y = np.sin(TAU*(end*t+2.25*(1-np.exp(-58*t))))*np.exp(-t*(7 if kind=="kick" else 13))
        y += .18*air*np.exp(-150*t)
    elif kind=="tine":
        y = np.sin(angle + (1.5+variation)*np.exp(-6*t)*np.sin(angle*(2 if index%2 else 1)))
        y = (y + .24*np.sin(2*angle)*np.exp(-3.3*t))*np.exp(-t*(.55 if looped else 1.3))
    elif kind in ("flute","pipe","organ"):
        coeff = (.93,.26,.29,.12,.08,.19) if kind=="organ" else (.94,.18,.12,.032,.018,.012)
        y = sum(a*np.sin((k+1)*angle) for k,a in enumerate(coeff))
        y += air*(.016 if kind=="organ" else .14)*np.exp(-16*t)
    else:
        y = np.zeros_like(t)
        for k in range(1,32):
            envelope = .48 + .52*np.cos(k*(.3+.045*(index%9)))**2
            y += envelope*np.sin(k*angle+.18*np.sin(TAU*(2+index%4)*t)*k)/k**(1.05 if kind=="synbass" else 1.3)
        if kind in ("rhythm","lore"): y *= .62 + .38*np.cos(TAU*t*(3+index%3))
    y -= np.mean(y)
    y *= np.minimum(1,t/.0014)
    if looped:
        # Crossfade the end into an earlier sustain segment and jump to its end.
        start, length = 92*PERIOD, 30*PERIOD
        gain = .5-.5*np.cos(np.pi*np.arange(length)/length)
        y[-length:] = y[-length:]*(1-gain) + y[start:start+length]*gain
        loop = start+length
    else:
        loop = 0
        y *= np.minimum(1,(t[-1]-t)/.014)
    return y,loop

def encode(stream,group,index,a,loop):
    # Keep impulses and slowly varying pads in a comparable headroom range.
    rms = max(.035,np.sqrt(np.mean(a*a)))
    gain = min(.83/max(.01,np.max(np.abs(a))),.30/rms)
    data = np.rint(a*(32767*gain)).astype("<i2")
    stream.write(struct.pack("<BBBBIIII",group,index,57,0,RATE,len(data),loop,len(data) if loop else 0))
    stream.write(data.tobytes())

def main():
    rows = []
    for i,kind in enumerate(M1):
        if i not in (0,6,89,91,93,94,98,99):
            wave,loop = sound(kind,i,0,kind in SUSTAIN)
            rows.append((0,i,wave,loop))
    library = []
    for i,kind in enumerate(D50):
        wave,loop = sound(kind,i,1,i>=47)
        library.append(wave)
        rows.append((1,i,wave,loop))
    # The final 24 LA slots are collages. Create original changing loops from
    # the attack and sustain repertoire rather than repeating a single period.
    for i in range(24):
        span = PERIOD*28
        parts = [library[(i*7+j*(5+i%3))%76][:span].copy() for j in range(4)]
        for part in parts:
            edge = np.sin(np.linspace(0,np.pi/2,126))**2
            part[:126] *= edge
            part[-126:] *= edge[::-1]
        cycle = np.concatenate(parts)
        rows.append((1,76+i,np.tile(cycle,2),len(cycle)))
    for i,kind in enumerate(DRUM,1):
        wave,loop = sound(kind,i,2,False)
        rows.append((2,i,wave,loop))
    with DEST.open("wb") as stream:
        stream.write(struct.pack("<4sI",b"RWP1",len(rows)))
        for row in rows: encode(stream,*row)

if __name__=="__main__":
    main()
