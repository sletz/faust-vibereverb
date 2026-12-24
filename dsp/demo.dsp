declare name "Dry sounds";
declare author "Grame";
declare license "GPL-3.0-only";
declare version "0.5.0";

// Sounds without any room, for the page to reverberate: a drum, a marimba, a voice, and a click that shows the response itself.
import("stdfaust.lib");

sound = nentry("Sound[style:menu{'Drum':0;'Marimba':1;'Voice':2;'Click':3}]", 0, 0, 3, 1);
play = checkbox("Play") : si.smoo;

// Bars of 16 steps, repeated after a silence as long as they are: the room is heard alone.
step = 0.14 * ma.SR : int;
time = ba.time % (32 * step);
at(n) = time == n * step;
pattern(steps) = sum(i, outputs(steps), at(ba.take(i + 1, steps)));

drum = pm.djembe(ba.selectn(3, number, 60, 90, 75), ba.selectn(3, number, 0.3, 0.7, 0.5), 0.6, 0.8, pattern((0, 3, 6, 8, 10, 11, 12, 14)))
with { number = pattern((0, 3, 6, 8, 10, 11, 12, 14)) : + ~ _ : %(3); };

marimba = pm.marimba(ba.midikey2hz(key), 1, 7000, 0.25, 0.8, pattern((0, 2, 4, 6, 8, 12)) > 0) * 0.5
with { key = 60, 64, 67, 72, 76, 72 : ba.selectn(6, (pattern((0, 2, 4, 6, 8, 12)) : + ~ _ : -(1) : max(0) : %(6))); };

voice = pm.SFFormantModelFofSmooth(1, vowel, freq * (1 + 0.008 * os.osc(5.3)), 0.7) * envelope
with {
  freq = (293.66, 349.23, 440) : ba.selectn(3, int(time / (5.34 * step))) : si.smooth(ba.tau2pole(0.03)) : max(100);
  vowel = (0, 1, 3) : ba.selectn(3, int(time / (5.34 * step))) : si.smooth(ba.tau2pole(0.05));
  envelope = en.asr(0.12, 1, 0.12, time < 16 * step);
};

click = at(0) + at(16);

process = (drum, marimba * 5, voice * 12, click * 0.7) : par(i, 4, *(sound == i)) :> *(play) <: _, _;
