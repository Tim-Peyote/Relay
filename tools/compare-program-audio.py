#!/usr/bin/env python3
"""Compare aligned excerpts from two recordings of a synth program."""
import argparse
import json
import wave

import numpy as np


def spectrum(path, start, duration):
    with wave.open(path, 'rb') as audio:
        rate = audio.getframerate()
        frames = round(rate * duration)
        offset = round(rate * start)
        if audio.getsampwidth() != 2 or audio.getcomptype() != 'NONE':
            raise ValueError(f'{path} must be a 16-bit PCM WAV')
        if offset + frames > audio.getnframes() or frames < 256:
            raise ValueError(f'{path} does not cover the analysis window')
        audio.setpos(offset)
        samples = np.frombuffer(audio.readframes(frames), '<i2')
        samples = samples.reshape(frames, audio.getnchannels()).astype(float) / 32768
    samples -= samples.mean(axis=0)
    if np.max(np.abs(samples)) < .0001:
        raise ValueError(f'{path} is silent in the analysis window')
    transformed = np.fft.rfft(samples * np.hanning(frames)[:, None], axis=0)
    # Sum channel powers so a wide stereo patch survives phase cancellation.
    power = np.sum(np.abs(transformed) ** 2, axis=1)
    return np.fft.rfftfreq(frames, 1 / rate), power


def partials(frequencies, power, note, count):
    fundamental = 440 * 2 ** ((note - 69) / 12)
    width = max(1.5 * (frequencies[1] - frequencies[0]), fundamental * .06)
    if width >= fundamental * .5 or count * fundamental + width > frequencies[-1]:
        raise ValueError('Choose a longer window or a note within the common bandwidth')
    energy = [power[np.abs(frequencies - harmonic * fundamental) <= width].sum()
              for harmonic in range(1, count + 1)]
    if energy[0] < power.sum() * .0001:
        raise ValueError('The selected note has no measurable fundamental')
    return 10 * np.log10(np.maximum(np.array(energy) / energy[0], 1e-10))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('relay')
    parser.add_argument('reference')
    parser.add_argument('--note', required=True, type=int, choices=range(128), metavar='MIDI')
    parser.add_argument('--relay-start', type=float, default=.2)
    parser.add_argument('--reference-start', type=float, default=.2)
    parser.add_argument('--duration', type=float, default=.25)
    args = parser.parse_args()
    if min(args.relay_start, args.reference_start) < 0 or args.duration <= 0:
        parser.error('Offsets must be nonnegative and duration must be positive')
    result = {}
    try:
        for key, path, start in [('relay', args.relay, args.relay_start),
                                 ('reference', args.reference, args.reference_start)]:
            freq, power = spectrum(path, start, args.duration)
            result[key] = partials(freq, power, args.note, 7).round(2).tolist()
    except (OSError, EOFError, ValueError, wave.Error) as err:
        parser.exit(1, f'{err}\n')
    print(json.dumps({'sounding_midi': args.note, 'harmonics_db_relative_to_fundamental': result},
                     indent=2))


if __name__ == '__main__':
    main()
