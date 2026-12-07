"""Generate the original chromatically sliced sampler strips used by the break templates."""
from array import array
from math import exp, pi, sin, tanh
from pathlib import Path
import random
import sys
import wave

RATE = 48000
CELL = RATE // 2
TARGET = Path(__file__).resolve().parents[1] / "app" / "samples"
# The eight performance pads play offsets 0, 2, 3, 5, 7, 8, 10, 12.
# The intervening chromatic keys carry alternate articulations for the tracker.
KINDS = ("kick","kick","snare","hat","snare","ghost","hat","rim",
         "open","ghost","tom","rim","flam","tom","open","flam")
PAD_OFFSETS = (0,2,3,5,7,8,10,12)


def strike(kind, brush, seed, alternate):
    rng = random.Random(seed)
    out = []
    low = middle = previous = phase = 0.
    for i in range(CELL):
        t = i / RATE * (1.16 if alternate else 1.)
        noise = rng.uniform(-1., 1.)
        low += .055 * (noise - low)
        middle += .49 * (noise - middle)
        wire = .68 * (middle - low) + .32 * (noise - previous)
        previous = noise
        if kind == "kick":
            fundamental = 54 if brush else 46
            phase += 2*pi/RATE * (fundamental + 94*exp(-t/.016))
            y = sin(phase)*exp(-t/(.124 if brush else .148))
            y += .23*sin(2.81*phase)*exp(-t/.026) + .22*wire*exp(-t/.008)
        elif kind in ("snare", "ghost", "flam"):
            ghost = kind == "ghost"
            f = (187 if brush else 167) * (1.2 if ghost else 1.)
            body = sin(2*pi*f*t + .9*(1-exp(-t/.015)))*exp(-t/.075)
            shell = .40*sin(2*pi*1.58*f*t)*exp(-t/.043)
            wires = (wire + .38*(middle-low)) * exp(-t/(.097 if brush else .077))
            y = (.28 if brush else .48)*body + .48*shell + (1.35 if brush else 1.12)*wires
            if ghost:
                y *= .61
        elif kind in ("hat", "open"):
            ring = .17*sin(2*pi*5239*t + 3*sin(2*pi*1321*t))
            ring += .14*sin(2*pi*7891*t + 4*sin(2*pi*1093*t))
            y = (.90*(noise-middle) + ring)*exp(-t/(.119 if kind=="open" else .027))
            if brush:
                y *= .83 + .17*sin(2*pi*43*t)
        elif kind == "rim":
            y = sum(a*sin(2*pi*f*t)*exp(-t/tau) for a,f,tau in
                    ((.54,790,.018),(.32,1317,.011),(.24,2045,.007)))
            y += .33*wire*exp(-t/.008)
        else:
            phase += 2*pi/RATE*(108+59*exp(-t/.034))
            y = .79*sin(phase)*exp(-t/.14)+.29*sin(1.54*phase)*exp(-t/.072)
            y += .26*wire*exp(-t/.011)
        out.append(y * min(1.,t/.00065))
    if kind == "flam":
        offset = round((.032 if brush else .021)*RATE)
        out = [.42*v + (.84*out[i-offset] if i>=offset else 0.) for i,v in enumerate(out)]
    return out


def write_strip(name, brush):
    pcm = array("h")
    for index, kind in enumerate(KINDS):
        src = strike(kind,brush,1500 + index + 97*brush,index not in PAD_OFFSETS)
        pair = []
        for i,v in enumerate(src):
            lr = []
            for taps in ((.0051,.013,.027),(.0078,.018,.032)):
                room = sum(g*src[i-d] for sec,g in zip(taps,(.21,-.12,.075))
                           if i >= (d := round(sec*RATE)))
                drive = 1.12 if brush else 1.85
                signal = v + room*(.52 if kind=="kick" else 1.)
                # Finish every slice exactly at zero to preserve its boundary.
                lr.append(tanh(drive*signal) * min(1., (CELL-1-i)/768))
            pair.extend(lr)
        peak = max(map(abs,pair))
        gain = (.52 if kind=="ghost" else .65 if kind in ("hat","open") else .87)/peak
        pcm.extend(round(x*gain*32767) for x in pair)
    if sys.byteorder=="big":
        pcm.byteswap()
    TARGET.mkdir(parents=True,exist_ok=True)
    with wave.open(str(TARGET/name),"wb") as f:
        f.setparams((2,2,RATE,0,"NONE","not compressed"))
        f.writeframes(pcm.tobytes())


if __name__ == "__main__":
    write_strip("Relay Room Cuts.wav",False)
    write_strip("Relay Brush Cuts.wav",True)
