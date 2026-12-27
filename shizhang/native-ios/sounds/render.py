"""Offline design for the four Rizhang UI sounds. Run with Python, NumPy and SciPy."""
from pathlib import Path
import wave

import numpy as np
from scipy.signal import butter, sosfilt
from levels import RATE, k_rms, check_cues

DEST = Path(__file__).resolve().parent


def frames(ms):
    return round(ms * RATE / 1000)


def resonances(t, modes):
    """Impulse responses of damped modes (Hz, amplitude, decay time in ms)."""
    return sum(gain * np.exp(-t / decay) * np.sin(2 * np.pi * hz * t / 1000)
               for hz, gain, decay in modes)


def texture(t, seed, low, high):
    noise = np.random.default_rng(seed).standard_normal(len(t))
    band = butter(2, [low, high], btype='bandpass', fs=RATE, output='sos')
    x = sosfilt(band, noise)
    return x / np.std(x)


def touch(t, pitch, seed):
    # The soft support and contact edge are shared by all four gestures.
    body = resonances(t, [(pitch, .68, 6.2), (pitch * 1.52, .46, 4),
                          (pitch * 2.58, .27, 2.3), (pitch * 4.3, .14, 1.4)])
    grain = texture(t, seed, 650, 3800) * np.exp(-t / 2.4)
    return body + .115 * grain


def struck(t, pitch, decay, seed):
    # A light mallet excites a pair of close modes, then the higher modes
    # die away sooner than the fundamental. Keep the resonator small and dry.
    bar = resonances(t, [(pitch, .83, decay), (pitch * 1.019, .19, decay * .52),
                         (pitch * 2.014, -.37, decay * .60), (pitch * 2.72, .43, decay * .37),
                         (pitch * 3.95, -.2, 6), (pitch * 5.19, .067, 3.3)])
    return .97 * touch(t, pitch * .46, seed) + bar * (1 - np.exp(-t / 1.51))


def record(t):
    def glass(u, pitch, decay, seed):
        # Faster, slightly inharmonic flexure modes of the thin glass face.
        face = resonances(u, [(pitch * 1.996, .38, decay * .77), (pitch * 2.68, .28, decay * .56),
                              (pitch * 3.15, -.126, decay * .39), (pitch * 4.93, .097, decay * .23)])
        air = texture(u, seed + 177, 1300, 3950) * np.exp(-u / 10)
        return .84 * struck(u, pitch, decay, seed) + .52 * (face + .077 * air) * (1 - np.exp(-u / .38))

    x = .54 * glass(t, 790, 18, 1)
    i = frames(51)
    x[i:] += glass(t[:-i], 944, 38, 2)
    return x


def save(t):
    x = struck(t, 632, 31, 3) + .44 * struck(t, 790, 38, 4)
    i = frames(72)
    x[i:] += .76 * struck(t[:-i], 790, 46, 5) + .28 * struck(t[:-i], 632, 39, 6)
    return x


def card(t):
    pitch = 338
    x = touch(t, pitch, 7)
    i = frames(3.2)
    x[i:] += .46 * touch(t[:-i], pitch * 1.2, 8)
    ring = resonances(t, [(pitch * .8, .35, 8.2), (pitch * 2.15, -.26, 5.5), (pitch * 3.25, .1, 3)])
    return 1.88 * (x + ring + .097 * texture(t, 85, 900, 3150) * np.exp(-t / 6))


def remove(t):
    # The paper flexes at the contacting edge. A few progressively lighter
    # releases overlap as the card disperses, with no second collision.
    x = .24 * touch(t, 364, 9)
    edges = [(0, 628, .34), (7, 697, .26), (20, 507, .225), (33, 617, .174),
             (52, 491, .133), (76, 405, .082), (105, 385, .05)]
    for k, (delay, pitch, gain) in enumerate(edges):
        i = frames(delay)
        u = t[:len(t) - i]
        flex = resonances(u, [(pitch, .9, 20), (pitch * 1.47, -.38, 13), (pitch * 2.72, .32, 7)])
        grain = texture(u, 32 + k, 1110, 4750) * np.exp(-u / 6)
        x[i:] += gain * (flex * (1 - np.exp(-u / 1.1)) + .38 * touch(u, pitch * .61, 20 + k) + .115 * grain)
    fade = np.exp(-((t - 70) / 40)**2) + .57 * np.exp(-((t - 108) / 53)**2)
    air = texture(t, 18, 1410, 3650) + .88 * texture(t, 22, 660, 1170)
    return 1.8 * (x + .013 * air * fade)


def render(name, ms, design, level, cutoff):
    t = np.arange(frames(ms)) * (1000 / RATE)
    x = design(t)
    # Very short, quiet early reflections on the resonant bodies only.
    if design in (record, save):
        for delay, gain in [(4.1, .055), (7.7, -.038), (13.4, .021)]:
            i = frames(delay)
            x[i:] += gain * x[:-i]
    # Ease in from the zero crossing. No silence is inserted before the hit.
    x *= 1 - np.exp(-t / .15)
    x = sosfilt(butter(2, 120, btype='highpass', fs=RATE, output='sos'), x)
    x = sosfilt(butter(1, 28, btype='highpass', fs=RATE, output='sos'), np.tanh(.87 * x))
    x = sosfilt(butter(2, cutoff, btype='lowpass', fs=RATE, output='sos'), x)
    x *= np.sin(np.pi / 2 * np.minimum(1, (t[-1] - t) / (ms * .18))) ** 2
    x *= 10 ** (level / 20) / k_rms(x)
    assert np.max(np.abs(x)) < .75
    samples = np.rint(x * 32768).astype('<i2')
    with wave.open(str(DEST / (name + '.wav')), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', 'PCM'))
        f.writeframes(samples.tobytes())


if __name__ == '__main__':
    render('rz-01-record', 208, record, -20.5, 4900)
    render('rz-02-save', 294, save, -20.5, 4600)
    render('rz-03-card', 62, card, -25.5, 3200)
    render('rz-04-remove', 244, remove, -22.0, 5100)
    check_cues(verbose=True)
