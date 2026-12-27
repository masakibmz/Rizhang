"""Check the packaged cue contract without requiring any audio libraries."""
from math import log10, sqrt
from pathlib import Path
import struct
import wave

RATE = 48000
DURATIONS_MS = {
    'rz-01-record.wav': (180, 240),
    'rz-02-save.wav': (260, 360),
    'rz-03-card.wav': (40, 75),
    'rz-04-remove.wav': (220, 340),
}


def biquad(samples, b0, b1, b2, a1, a2):
    z1 = z2 = 0.
    for x in samples:
        y = b0*x + z1
        z1, z2 = b1*x - a1*y + z2, b2*x - a2*y
        yield y


def k_rms(samples):
    # BS.1770 pre-filter and RLB coefficients at 48 kHz. Measure each short
    # gesture over its own length without gating or adding silent frames.
    shelf = biquad(samples, 1.53512486, -2.69169619, 1.19839281, -1.69065929, .73248077)
    weighted = biquad(shelf, 1, -2, 1, -1.99004745, .99007225)
    return sqrt(sum(x*x for x in weighted) / len(samples))


def check_cues(folder=Path(__file__).resolve().parent, verbose=False):
    levels = {}
    for name, (lo, hi) in DURATIONS_MS.items():
        with wave.open(str(folder / name), 'rb') as f:
            assert (f.getframerate(), f.getsampwidth(), f.getnchannels(), f.getcomptype()) == (RATE, 2, 1, 'NONE'), name
            frames = f.getnframes()
            ms = frames * 1000 / RATE
            assert lo <= ms <= hi, (name, ms)
            samples = struct.unpack(f'<{frames}h', f.readframes(frames))
        peak = max(map(abs, samples))
        assert 0 < peak < 32767, (name, peak)
        assert abs(sum(samples)) < frames, f'{name} DC offset exceeds one quantization step'
        assert samples[0] == 0 and samples[1] != 0, f'{name} must start at a single zero crossing'
        assert max(map(abs, samples[:48])) > max(328, peak * .25), f'{name} slow onset'
        assert samples[-1] == 0 and max(map(abs, samples[-48:])) < 33, f'{name} hard cut'
        levels[name] = 20 * log10(k_rms(samples) / 32768)
        if verbose:
            onset = next(i for i, v in enumerate(samples) if abs(v) >= 328)
            print(f'{name}  {ms:g} ms  -40 dBFS at {onset*1000/RATE:.3f} ms  '
                  f'{levels[name]:.1f} dBFS (K)  {20*log10(peak/32768):.2f} dBFS peak')
    main = levels['rz-01-record.wav']
    assert 4 <= main - levels['rz-03-card.wav'] <= 6, levels
    assert abs(main - levels['rz-02-save.wav']) <= 1 and abs(main - levels['rz-04-remove.wav']) <= 2, levels
    return tuple(levels)


if __name__ == '__main__':
    check_cues(verbose=True)
