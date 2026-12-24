#!/usr/bin/env python3
"""The two diagrams of the documentation of roomreverb.lib, docs/images/roomreverb-{model,library}.svg, in the style of
those of faust-violin."""
import re
from html import escape
from pathlib import Path

DOCS = Path(__file__).resolve().parents[1] / 'docs/images'
STYLE = '''  <style>
    text { fill: #24292f; font-size: 13px }
    .bt { font-size: 16px; font-weight: bold }
    .t { font-size: 14.5px; font-weight: bold }
    .rate { fill: #57606a; font-style: italic }
    .l { fill: #57606a; font-size: 12px }
    .k, .f { font-family: Menlo, Consolas, monospace; font-size: 11.5px }
    .k { fill: #b0440a; font-weight: bold }
    .f { fill: #57606a }
    .b1 { fill: #fdf0e2 } .b2 { fill: #e6eff9 } .b3 { fill: #e9f4e6 } .b4 { fill: #f0ebf7 } .b5 { fill: #f3f1ea }
    .box { fill: #ffffff; stroke: #6e7781; stroke-width: 1.2 }
    .key { stroke: #24292f; stroke-width: 2.2 }
    .s { fill: none; stroke: #24292f; stroke-width: 1.8 }
    .c { fill: none; stroke: #b0440a; stroke-width: 1.6; stroke-dasharray: 5 4 }
  </style>
  <defs>
    <marker id="s" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0 L10 5 L0 10 z" fill="#24292f"/></marker>
    <marker id="c" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0 L10 5 L0 10 z" fill="#b0440a"/></marker>
  </defs>'''


class Drawing:
    def __init__(self, height, title, desc):
        self.out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 {height}" font-family="Helvetica, Arial, sans-serif" '
                    'role="img" aria-labelledby="title desc">', f'  <title id="title">{title}</title>', f'  <desc id="desc">{desc}</desc>', STYLE,
                    f'  <rect width="1000" height="{height}" fill="#ffffff"/>']
        self.head, self.bands = len(self.out), []   # the bands are drawn first, under the arrows

    def text(self, x, y, s, cls, anchor='middle'):
        self.out.append(f'  <text x="{x}" y="{y}" class="{cls}" text-anchor="{anchor}">{escape(s)}</text>')

    def band(self, y, h, n, title, rate=''):
        self.bands.append(f'  <rect x="10" y="{y}" width="980" height="{h}" rx="10" class="b{n}"/>')
        self.text(34, y + 24, title, 'bt', 'start')
        self.text(974, y + 24, rate, 'rate', 'end') if rate else None

    def box(self, x, y, w, h, title, *lines, key=False):
        """A line is plain text, k:parameters or f:names of the library."""
        self.out.append(f'  <rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" class="box{" key" if key else ""}"/>')
        at = y + h / 2 - (len(lines) * 17) / 2 + 5
        self.text(x + w / 2, at, title, 't')
        for i, line in enumerate(lines):
            m = re.match(r'([kf]):(.*)', line)
            self.text(x + w / 2, at + 18 + 17 * i, m[2] if m else line, m[1] if m else 'd')

    def arrow(self, *points, kind='s', head=True):
        d = 'M' + ' L'.join(f'{x} {y}' for x, y in points)
        self.out.append(f'  <path d="{d}" class="{kind}"' + (f' marker-end="url(#{kind})"' if head else '') + '/>')

    def dot(self, x, y, kind='s'):
        self.out.append(f'  <circle cx="{x}" cy="{y}" r="3.2" fill="{"#24292f" if kind == "s" else "#b0440a"}"/>')

    def sign(self, x, y, s):
        self.out.append(f'  <circle cx="{x}" cy="{y}" r="10" class="box"/>')
        self.text(x, y + 5, s, 't')

    def save(self, name):
        (DOCS / name).write_text('\n'.join(self.out[:self.head] + self.bands + self.out[self.head:]) + '\n</svg>\n')


def model():
    d = Drawing(1010, 'The structure of the reverb of roomreverb.lib',
                'The design, which runs while a control moves, goes from the room to the image sources, the decay times, the filters of the lines and the '
                'mixture of the outputs. The sound path has three branches: the direct sound, the early reflections with the early diffuse field, and the '
                'late field, a feedback delay network. The capsules are then mixed to the outputs.')
    d.band(10, 330, 1, 'Design', 'in ondemand, while a control moves · one part per sample of a frame')
    d.box(34, 46, 210, 118, 'Room', 'plan, walls, vault, air,', 'positions, capsules', 'k:shape, roomWidth …', 'k:sourceX, listenerX …', 'k:micArray, format')
    d.box(290, 46, 214, 118, 'Image sources', 'orders 0 to 2, what is hidden,', 'delay and gain per capsule', 'k:directivity', 'k:scattering', key=True)
    d.box(550, 46, 196, 118, 'Walls', '8 filters, by least squares,', 'from the materials', 'f:linearSystem', 'k:absorption')
    d.box(792, 46, 182, 118, 'Early diffuse field', 'the energy that the', 'images leave out', 'k:diffuseLevel')
    d.box(34, 206, 210, 118, 'Reverberation time', 'in twelve bands', 'f:decayTime, airAbsorption', 'k:absorption, humidity', 'k:decayMode, decay')
    d.box(290, 206, 214, 118, 'Lines', 'lengths, and 12 sections per', 'line, by least squares', 'f:linearSystem', 'k:order', key=True)
    d.box(550, 206, 196, 118, 'Level and start', 'of the late field, after', 'the last image', 'k:lateLevel')
    d.box(792, 206, 182, 118, 'Diffuse field', 'coherence between', 'the capsules', 'k:spatialization')
    for a, b in ((244, 290), (504, 550), (746, 792)):
        d.arrow((a, 105), (b, 105), kind='c')
    d.arrow((139, 164), (139, 206), kind='c')
    d.arrow((244, 265), (290, 265), kind='c')
    d.arrow((504, 265), (550, 265), kind='c')
    d.arrow((883, 164), (883, 185), (648, 185), (648, 206), kind='c')
    d.arrow((746, 265), (792, 265), kind='c')

    d.band(380, 118, 2, 'Direct sound and early reflections', 'at each sample')
    d.box(34, 416, 150, 66, 'Pre-delay', 'k:preDelay')
    d.box(244, 416, 260, 66, 'Taps', 'one per image source and capsule', key=True)
    d.box(564, 416, 182, 66, 'Wall filters', '7 sections each')
    d.box(792, 416, 182, 66, 'Early level', 'k:earlyLevel')
    d.arrow((184, 449), (244, 449))
    d.arrow((504, 449), (564, 449))
    d.arrow((746, 449), (792, 449))
    d.arrow((397, 340), (397, 416), kind='c')
    d.arrow((655, 340), (655, 416), kind='c')

    d.band(514, 306, 3, 'Early diffuse field and late field', 'at each sample')
    d.box(34, 550, 150, 84, 'Diffusers', 'four all-passes', 'per input', 'k:diffusion')
    d.box(244, 550, 260, 84, 'Lines', '4 to 32 delays, an all-pass inside', 'k:modRate, modDepth', 'k:lineDiffusion', key=True)
    d.box(564, 550, 182, 84, 'Decay filters', '12 sections per line')
    d.box(792, 550, 182, 84, 'Outputs', 'sums of the lines', 'with signs of their own')
    d.box(564, 672, 182, 66, 'Rotations', 'k:matrixModulation', 'k:matrixRate')
    d.box(244, 672, 260, 66, 'Matrix', 'f:householder, nestedHouseholder,', 'f:hadamardMatrix', key=True)
    d.box(34, 746, 150, 60, 'Sparse echoes', 'fixed random times')
    d.box(792, 746, 182, 60, 'Mixture', 'two bands')
    d.arrow((184, 592), (244, 592))
    d.arrow((504, 592), (564, 592))
    d.arrow((746, 592), (792, 592))
    d.arrow((655, 634), (655, 672))
    d.arrow((564, 705), (504, 705))
    d.arrow((374, 672), (374, 634))
    d.arrow((184, 776), (792, 776))
    d.arrow((883, 634), (883, 746))
    d.text(520, 654, 'feedback', 'l')
    d.arrow((34, 449), (20, 449), (20, 776), (34, 776))
    d.arrow((20, 592), (34, 592))
    d.dot(20, 592)

    d.band(836, 124, 4, 'Outputs', 'at each sample')
    d.box(34, 872, 240, 74, 'Direct sound', 'the image of order 0,', 'first output of dryAndWet')
    d.box(330, 872, 416, 74, 'From the capsules to the outputs', 'array of microphones, tree of 5 or 7, head; none in Ambisonics', 'k:format, width')
    d.box(792, 872, 182, 74, 'dryAndWet', 'direct sound, reverb', key=True)
    d.arrow((274, 909), (330, 909))
    d.arrow((746, 909), (792, 909))
    d.arrow((974, 449), (984, 449), (984, 828), (640, 828), (640, 872))
    d.arrow((883, 806), (883, 828), head=False)
    d.dot(883, 828)

    y = 990
    d.text(34, y, 'shape', 'k', 'start')
    d.text(80, y, 'field of reverb', 'd', 'start')
    d.text(200, y, 'decayTime', 'f', 'start')
    d.text(272, y, 'function of the library', 'd', 'start')
    d.arrow((440, y - 4), (476, y - 4))
    d.text(484, y, 'sound', 'd', 'start')
    d.arrow((560, y - 4), (596, y - 4), kind='c')
    d.text(604, y, 'what the design computes', 'd', 'start')
    d.save('roomreverb-model.svg')


def library():
    d = Drawing(560, 'The functions and the files of roomreverb.lib',
                'vibereverb.dsp is the program of the plugin and of the page: it calls reverb, equalizer, lowChannel and foldDown. The surround, binaural and '
                'Ambisonic programs are vibereverb.dsp with another format. reverb calls the functions of acoustics, the solver of the filters and the matrices of the network.')
    d.band(10, 168, 1, 'Programs')
    d.box(34, 42, 940, 48, 'Plugin and web page', 'f:plugin/ (every format), web/ (all but Ambisonics)')
    d.box(34, 116, 270, 48, 'vibereverb_surround.dsp', 'FORMAT = 1')
    d.box(369, 116, 270, 48, 'vibereverb.dsp', 'the controls and the whole chain', key=True)
    d.box(704, 116, 270, 48, 'vibereverb_binaural, _ambisonics', 'FORMAT = 2, FORMAT = 3')
    for x in (169, 504, 839):
        d.arrow((x, 90), (x, 116))
    d.arrow((304, 140), (369, 140))
    d.arrow((704, 140), (639, 140))
    d.band(204, 98, 2, 'Entry points')
    d.box(34, 236, 270, 54, 'reverb', 'an environment: one field per parameter', key=True)
    d.box(369, 236, 270, 54, 'equalizer', 'equalizerBand, one after the other')
    d.box(704, 236, 125, 54, 'lowChannel')
    d.box(849, 236, 125, 54, 'Fold-down', 'f:foldDown, …')
    d.arrow((440, 164), (440, 192), (169, 192), (169, 236))
    d.arrow((504, 164), (504, 236))
    d.arrow((570, 164), (570, 192), (911, 192), (911, 236))
    d.arrow((766, 192), (766, 236))
    d.dot(766, 192)
    d.band(328, 98, 3, 'Blocks')
    d.box(34, 360, 270, 54, 'Acoustics', 'f:soundSpeed, airAbsorption, decayTime')
    d.box(369, 360, 270, 54, 'Filter design, Ambisonics', 'f:linearSystem, ambisonicGains')
    d.box(704, 360, 270, 54, 'Network', 'f:householder, hadamardMatrix …')
    d.arrow((169, 290), (169, 360))
    d.arrow((169, 316), (839, 316), (839, 360))
    d.arrow((504, 316), (504, 360))
    d.dot(169, 316)
    d.dot(504, 316)
    d.band(442, 78, 4, 'Data')
    d.box(130, 460, 330, 48, 'Materials', 'f:materialAbsorption')
    d.box(500, 460, 330, 48, 'Lengths of the lines, times of the echoes', 'f:roomtables.lib')
    d.arrow((34, 545), (70, 545))
    d.text(78, 549, 'calls', 'd', 'start')
    d.save('roomreverb-library.svg')


model()
library()
