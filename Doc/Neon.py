"""Build the original Neon Overdrive pack with Python, NumPy and Pillow."""
from pathlib import Path
import json
import wave
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1] / 'Themes' / 'Neon'
root.mkdir(exist_ok=True)
pack = dict(version=1, name='Neon Overdrive', author='Neon Overdrive contributors',
            license='CC0-1.0', dataSets=['PINBALL.DAT'], textures={},
            ballSkins={'Flux': 'flux.png'}, sounds={}, music='night-run.wav')


def png(name, rgb):
    Image.fromarray(np.clip(rgb, 0, 255).astype('uint8')).save(root / name)
    return name


def grid(w, h):
    y, x = np.mgrid[:h, :w]
    return (x + .5) / w * 2 - 1, (y + .5) / h * 2 - 1


def light(v, color):
    return v[..., None] * np.array(color)


cyan, pink, ice = (15, 210, 255), (255, 30, 142), (210, 250, 255)
# Circular coils, six segmented contacts, diamond core and four upgrade levels.
sizes = [(25, 26, 25, 24), (24, 24, 24, 22), (24, 25, 24, 23),
         (23, 24, 22, 21), (20, 20, 20, 19), (21, 20, 20, 18), (21, 21, 20, 19)]
for n, dims in enumerate(sizes, 1):
    frames = pack['textures'][f'a_bump{n}'] = []
    for level in range(4):
        for flash in range(2):
            w, h = dims[2*flash:2*flash+2]
            x, y = grid(w*4, h*4)
            r, a = np.hypot(x, y), np.arctan2(y, x)
            ring = lambda radius, k: np.exp(-((r-radius)/k)**2)
            rgb = light(.16 + .15 * (1-y) + ring(.9, .07), cyan)
            rgb += light(ring(.76, .085) * (.2 + (np.cos(6*a) > -.72)), pink)
            rgb += light(ring(.56, .035) + ring(.97, .025), ice)
            d = np.abs(x) + np.abs(y)
            rgb += light(np.exp(-((d-.38)/.07)**2) + (d < .21), pink if level%2 else cyan)
            rgb += light((r > .61) * (r < .89) * (np.cos((level+1)*a) > .94), ice)
            rgb += light(flash * (np.exp(-r*r*3) * 1.8 + ring(.81, .1)), ice)
            frames.append(png(f'coil-{w}-{h}-{level}-{flash}.png', rgb))

for side in (1, 2):
    frames = pack['textures'][f'a_flip{side}'] = []
    for i, (w, h) in enumerate([(43,36),(46,30),(49,23),(50,16),(50,16),(49,23),(47,29),(43,35)]):
        x, y = grid(w*4, h*4)
        x = (1 + x * (1 if side == 1 else -1)) * w/2 - 7.5
        y = (1 + y * (1 if i < 4 else -1)) * h/2 - 7.5
        angle = np.arctan2(h-13, w-13)
        u = x*np.cos(angle) + y*np.sin(angle)
        v = x*np.sin(angle) - y*np.cos(angle)
        r = np.hypot(x, y)
        stripe = np.abs(v) + .065*np.maximum(u, 0)
        rgb = light(.1 + .85*np.exp(-((stripe-5.7)/1.25)**2), pink)
        rgb += light(.19 + .84*np.exp(-((stripe-4.1)/.62)**2), cyan)
        rgb += light((u>7) * (np.abs(v)<2.5) * ((u+np.abs(v))%6<2.5), cyan)
        rgb += light(np.exp(-((r-3.6)/.65)**2) + (r < 1.9), ice)
        frames.append(png(f'blade-{side}-{i}.png', rgb))

x, y = grid(96, 96)
r = np.hypot(x, y)
rgb = light(.23 + .8*np.maximum(0, -y) + np.exp(-((r-.88)/.08)**2), cyan)
rgb += light(np.exp(-((y-.34+.32*x*x)/.2)**2), pink)
rgb += light(1.5*np.exp(-((x+.27)**2+(y+.42)**2)/.12), ice)
png('flux.png', rgb)

rate = 22050
tau = np.pi * 2
rng = np.random.default_rng(103)
def wav(name, signal):
    with wave.open(str(root / name), 'wb') as out:
        out.setparams((1, 2, rate, 0, 'NONE', 'NONE'))
        out.writeframes((np.tanh(signal)*27000).astype('<i2').tobytes())
    return name


for cue, name, hz, end, seconds in [(12,'coil',988,1480,.31),(104,'strike',400,100,.085),
        (105,'return',210,65,.068),(62,'charge',155,640,.36),(4,'feed',740,440,.21),(22,'launch',150,1100,.32)]:
    t = np.arange(int(seconds*rate))/rate
    phase = tau * (hz*t + (end-hz)*t*t/(2*seconds))
    signal = (.58*np.sin(phase) + .23*np.sin(phase*2.005) + .12*rng.normal(size=t.size)*np.exp(-t*70))
    env = np.minimum(1,t*900)*np.exp(-5*t/seconds)
    pack['sounds'][f'SOUND{cue}.WAV'] = wav(name+'.wav', signal*env)

# Night Run, 16 bars at 120 BPM. Wrap decays over the loop boundary.
mix = np.zeros(rate*32)
def voice(at, beats, note, level, kind):
    t = np.arange(int(beats*rate/2))/rate
    p = tau * 440*2**((note-69)/12)*t
    if kind == 'kick':
        s = np.sin(tau*(49*t + 5*(1-np.exp(-40*t))))*np.exp(-11*t)
    elif kind == 'hat':
        s = np.diff(rng.normal(size=len(t)+1))*np.exp(-65*t)
    elif kind == 'snare':
        s = (rng.normal(size=len(t)) + np.sin(tau*175*t))*np.exp(-20*t)
    elif kind == 'pad':
        s = (np.sin(p) + .65*np.sin(p*1.004))*np.minimum(1,t*4)
    elif kind == 'bass':
        s = np.sin(p) + .38*np.sin(2*p) + .16*np.sin(3*p)
    else:
        s = (np.sin(p + .9*np.sin(2*p)*np.exp(-7*t)) + .2*np.sin(2.005*p))*np.exp(-6*t)
    env = np.minimum(1,t*350)*np.minimum(1,(beats/2-t)*min(60,5/beats))
    mix[(int(at*rate/2)+np.arange(len(t)))%len(mix)] += level*s*env


for bar in range(16):
    base = bar*4
    chord = [(38,53,57,64),(34,53,57,62),(41,53,60,64),(36,55,60,64),
             (38,53,57,60),(34,53,57,62),(43,55,58,65),(33,52,57,64)][bar%8]
    for note in chord[1:]:
        voice(base, 4.25, note, .062, 'pad')
    for j in range(8):
        beat = base + j*.5
        if j%2==0:
            voice(beat,.85,0,.47,'kick')
        if j in (2,6):
            voice(beat,.55,0,.13,'snare')
        voice(beat,.25,0,.025 if j%2 else .012,'hat')
        voice(beat,.44,chord[0]+(12 if j in (3,7) else 0),.18 if j%2 else .105,'bass')
        if j in (0,3,4,6) or bar >= 8:
            pitch = chord[[1,2,3,2,3,1,2,3][j]] + (12 if bar >= 8 else 0)
            voice(beat,.97,pitch,.11,'keys')
            voice(beat+.75,.8,pitch,.036,'keys')
wav('night-run.wav', mix)
(root/'theme.json').write_text(json.dumps(pack, indent=2)+'\n', encoding='utf-8')
