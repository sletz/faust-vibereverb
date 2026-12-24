declare name "Faust VibeReverb";
declare author "Grame, after VibeReverb by Pemace Electro";
declare copyright "Copyright (C) 2026 Pemace Electro (VibeReverb), Grame (Faust port)";
declare license "GPL-3.0-only";
declare version "0.5.0";

import("stdfaust.lib");
rr = library("roomreverb.lib");

room(x) = hgroup("VibeReverb", vgroup("[1]Room", x));
place(x) = hgroup("VibeReverb", vgroup("[2]Positions", x));
mics(x) = hgroup("VibeReverb", vgroup("[3]Microphones", x));
bands(x) = hgroup("VibeReverb", vgroup("[4]Decay bands", x));
walls(x) = hgroup("VibeReverb", vgroup("[5]Materials", x));
mix(x) = hgroup("VibeReverb", vgroup("[0]Mix", x));
net(x) = hgroup("VibeReverb", vgroup("[6]Network", x));
plan(x) = hgroup("VibeReverb", vgroup("[7]Shape", x));

FREQS = (63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000);
CORNERS = (0, 0, 100, 0, 100, 75, 70, 100, 30, 100, 0, 75, 50);
TIMES = (3.4, 3.2, 3.0, 2.7, 2.4, 2.2, 2.0, 1.8, 1.6, 1.3, 1.0, 0.7);

// 0: stereo, 1: surround (5.1 or 7.1), 2: binaural, 3: Ambisonics (AmbiX, of the order ORDER). The programs vibereverb_surround.dsp,
// vibereverb_binaural.dsp and vibereverb_ambisonics.dsp change it.
FORMAT = 0; ORDER = 4;

theReverb = rr.reverb[
  format = FORMAT; ambisonicOrder = ORDER;
  shape = plan(nentry("[0]Room shape[style:menu{'Shoebox':0;'Polygon':1;'Basilica':2;'Latin cross':3;'Rotunda':4}]", 0, 0, 4, 1));
  naveWidth = plan(hslider("[1]Nave width[unit:m]", 10, 2, 40, 0.01));
  transeptDepth = plan(hslider("[2]Transept depth[unit:m]", 10, 2, 60, 0.01));
  rotundaSides = plan(nentry("[3]Rotunda sides", 12, 6, 16, 1));
  vaultRise = plan(hslider("[4]Vault rise[unit:m]", 5, 0, 30, 0.01));
  corners = plan(nentry("[5]Polygon corners", 6, 3, 16, 1));
  corner(m, 0) = plan(vgroup("[6]X", hslider("Corner %2n X[unit:%]", ba.take(min(2 * m, 12) + 1, CORNERS), 0, 100, 0.1))) with { n = m + 1; };
  corner(m, 1) = plan(vgroup("[7]Y", hslider("Corner %2n Y[unit:%]", ba.take(min(2 * m + 1, 12) + 1, CORNERS), 0, 100, 0.1))) with { n = m + 1; };

  roomWidth = room(hslider("[2]Room width[unit:m][scale:log]", 20, 1, 60, 0.01));
  roomLength = room(hslider("[3]Room length[unit:m][scale:log]", 30, 1, 150, 0.01));
  roomHeight = room(hslider("[4]Room height[unit:m][scale:log]", 12, 2, 50, 0.01));
  size = room(hslider("[1]Size[unit:x][scale:log]", 1, 0.25, 4, 0.01));
  temperature = room(hslider("[5]Temperature[unit:C]", 20, -10, 40, 0.1));
  humidity = room(hslider("[6]Humidity[unit:%]", 50, 10, 100, 1));
  decay = room(hslider("[0]Decay[unit:x][scale:log]", 1, 0.25, 4, 0.01));
  decayMode = room(nentry("[7]Decay mode[style:menu{'Physical':0;'Manual':1;'Hybrid':2}]", 0, 0, 2, 1));
  sabine = room(nentry("[8]RT60 formula[style:menu{'Eyring':0;'Sabine':1}]", 0, 0, 1, 1));

  sourceX = place(hslider("[0]Source X[unit:m]", 10, 0, 60, 0.01));
  sourceY = place(hslider("[1]Source Y[unit:m]", 6, 0, 150, 0.01));
  sourceZ = place(hslider("[2]Source height[unit:m]", 1.6, 0, 50, 0.01));
  sourceWidth = place(hslider("[3]Source width[unit:m]", 2, 0, 20, 0.01));
  sourceAngle = place(hslider("[4]Source angle[unit:deg]", 0, -180, 180, 1));
  directivity = place(hslider("[5]Source directivity[unit:%]", 0, 0, 100, 1));
  monoSource = place(checkbox("[6]Mono source"));
  listenerX = place(hslider("[7]Listener X[unit:m]", 10, 0, 60, 0.01));
  listenerY = place(hslider("[8]Listener Y[unit:m]", 18, 0, 150, 0.01));
  listenerZ = place(hslider("[9]Listener height[unit:m]", 1.2, 0, 50, 0.01));
  listenerAngle = place(hslider("[A]Listener angle[unit:deg]", 0, -180, 180, 1));

  micArray = mics(nentry("[0]Mic array[style:menu{'A/B':0;'XY':1;'ORTF':2;'NOS':3;'Blumlein':4;'Decca tree':5;'Mid-Side':6}]", 2, 0, 6, 1));
  micSpacing = mics(hslider("[1]Mic spacing[unit:cm]", 17, 0, 300, 0.1));
  micAngle = mics(hslider("[2]Mic angle[unit:deg]", 110, 0, 180, 1));
  micPattern = mics(hslider("[3]Mic pattern", 0.5, 0, 1, 0.01));
  centreForward = mics(hslider("[4]Centre mic forward[unit:cm]", 150, 0, 300, 1));
  centreLevel = mics(hslider("[5]Centre mic level[unit:dB]", -3, -24, 6, 0.1));

  sevenOne = mics(checkbox("[0]7.1"));
  frontSpacing = mics(hslider("[1]Front spacing[unit:cm]", 200, 0, 400, 1));
  frontForward = mics(hslider("[2]Front centre forward[unit:cm]", 150, 0, 300, 1));
  sideSpacing = mics(hslider("[3]Side spacing[unit:cm]", 320, 0, 800, 1));
  rearSpacing = mics(hslider("[4]Rear spacing[unit:cm]", 240, 0, 800, 1));
  rearDistance = mics(hslider("[5]Rear distance[unit:cm]", 300, 0, 1500, 1));
  rearPattern = mics(hslider("[6]Rear pattern", 0.5, 0, 1, 0.01));
  rearAngle = mics(hslider("[7]Rear angle[unit:deg]", 150, 90, 180, 1));

  headRadius = mics(hslider("[0]Head radius[unit:cm]", 8.75, 6, 12, 0.01));
  torso = mics(1 - checkbox("[1]No torso echo"));
  pinna = mics(checkbox("[2]Pinna echoes"));
  pinnaSize = mics(hslider("[3]Pinna size[unit:%]", 100, 50, 150, 0.1));
  pinnaAmount = mics(hslider("[4]Pinna amount[unit:%]", 50, 0, 100, 0.1));

  bandFreq(b) = bands(vgroup("[0]Frequency", hslider("Band %2n freq[unit:Hz][scale:log]", ba.take(n, FREQS), 20, 20000, 1))) with { n = b + 1; };
  bandDecay(b) = bands(vgroup("[1]RT60", hslider("Band %2n RT60[unit:s][scale:log]", ba.take(n, TIMES), 0.1, 30, 0.01))) with { n = b + 1; };
  bandTrim(b) = bands(vgroup("[2]Trim", hslider("Band %2n trim[unit:x][scale:log]", 1, 0.25, 4, 0.01))) with { n = b + 1; };
  absorption(0, b) = walls(vgroup("[0]Walls", hslider("Walls absorption %2n", rr.materialAbsorption(3, ba.take(n, FREQS)), 0, 1, 0.001))) with { n = b + 1; };
  absorption(1, b) = walls(vgroup("[1]Ceiling", hslider("Ceiling absorption %2n", rr.materialAbsorption(7, ba.take(n, FREQS)), 0, 1, 0.001))) with { n = b + 1; };
  absorption(2, b) = walls(vgroup("[2]Floor", hslider("Floor absorption %2n", rr.materialAbsorption(14, ba.take(n, FREQS)), 0, 1, 0.001))) with { n = b + 1; };

  preDelay = mix(hslider("[2]Pre-delay[unit:ms]", 0, 0, 500, 0.1));
  earlyLevel = mix(hslider("[3]Early[unit:dB]", 0, -70, 6, 0.1));
  lateLevel = mix(hslider("[4]Late[unit:dB]", 0, -70, 6, 0.1));
  diffuseLevel = mix(hslider("[5]Diffuse[unit:dB]", 0, -70, 6, 0.1));
  scattering = mix(hslider("[6]Scattering[unit:%]", 20, 0, 100, 1));
  width = mix(hslider("[7]Width[unit:%]", 100, 0, 200, 0.1));
  spatialization = mix(hslider("[8]Spatialization[unit:%]", 0, 0, 100, 0.1));

  order = net(nentry("[0]FDN order[style:menu{'4 lines':0;'8 lines':1;'12 lines':2;'16 lines':3;'24 lines':4;'32 lines':5}]", 3, 0, 5, 1));
  matrix = net(nentry("[1]Matrix[style:menu{'Householder':0;'Nested Householder':1;'Hadamard':2}]", 1, 0, 2, 1));
  diffusion = net(hslider("[2]Diffusion[unit:%]", 60, 0, 100, 0.1));
  modRate = net(hslider("[3]Mod rate[unit:Hz][scale:log]", 0.4, 0.05, 2, 0.01));
  modDepth = net(hslider("[4]Mod depth[unit:ms]", 0.25, 0, 2, 0.01));
  matrixModulation = net(hslider("[5]Matrix mod[unit:%]", 80, 0, 100, 0.1));
  matrixRate = net(hslider("[6]Matrix rate[unit:Hz][scale:log]", 2, 0.1, 5, 0.01));
  lineDiffusion = net(hslider("[7]Line diffusion[unit:%]", 50, 0, 100, 0.1));
];

//---- Around the reverb ----
N = theReverb.O;
soft = si.smooth(ba.tau2pole(0.02));
inputGain = mix(hslider("[0]Input[unit:dB]", 0, -24, 24, 0.1)) : ba.db2linear : soft;
outputGain = mix(hslider("[D]Output[unit:dB]", 0, -24, 24, 0.1)) : ba.db2linear : soft;
dryGain = mix(hslider("[1]Dry[unit:dB]", 0, -70, 6, 0.1)) : theReverb.level : soft;
wetGain = mix(hslider("[1]Wet[unit:dB]", -8, -70, 6, 0.1)) : theReverb.level : soft;
rawDry = mix(nentry("[9]Dry signal[style:menu{'Spatialized':0;'Raw input':1}]", 0, 0, 1, 1)) : soft;
directInWet = mix(checkbox("[A]Direct in wet")) : soft;
bypass = mix(checkbox("[E]Bypass")) : soft;

// The equalizers: 12 bands on the dry sound, 12 on the reverb.
dry(x) = hgroup("VibeReverb", hgroup("[8]Dry EQ", x));
dryBand(n, 0) = dry(vgroup("%2n", checkbox("[0]Dry EQ %2n On")));
dryBand(n, 1) = dry(vgroup("%2n", nentry("[1]Dry EQ %2n Type[style:menu{'Bell':0;'Low shelf':1;'High shelf':2;'High-pass':3;'Low-pass':4;'Notch':5;'Band-pass':6;'Tilt':7}]", 0, 0, 7, 1)));
dryBand(n, 2) = dry(vgroup("%2n", hslider("[2]Dry EQ %2n Freq[unit:Hz][scale:log]", 40 * 350 ^ ((n - 1) / 11.0), 20, 20000, 1)));
dryBand(n, 3) = dry(vgroup("%2n", hslider("[3]Dry EQ %2n Gain[unit:dB]", 0, -24, 24, 0.1)));
dryBand(n, 4) = dry(vgroup("%2n", hslider("[4]Dry EQ %2n Q[scale:log]", 0.71, 0.1, 18, 0.01)));
dryBand(n, 5) = dry(vgroup("%2n", nentry("[5]Dry EQ %2n Slope[style:menu{'12 dB/oct':0;'24 dB/oct':1;'36 dB/oct':2;'48 dB/oct':3}]", 0, 0, 3, 1)));
dryEqualizer = rr.equalizer(12, N, field(0), field(1), field(2), field(3), field(4), field(5)) with { field(k, b) = dryBand(b + 1, k); };
wet(x) = hgroup("VibeReverb", hgroup("[9]Wet EQ", x));
wetBand(n, 0) = wet(vgroup("%2n", checkbox("[0]Wet EQ %2n On")));
wetBand(n, 1) = wet(vgroup("%2n", nentry("[1]Wet EQ %2n Type[style:menu{'Bell':0;'Low shelf':1;'High shelf':2;'High-pass':3;'Low-pass':4;'Notch':5;'Band-pass':6;'Tilt':7}]", 0, 0, 7, 1)));
wetBand(n, 2) = wet(vgroup("%2n", hslider("[2]Wet EQ %2n Freq[unit:Hz][scale:log]", 40 * 350 ^ ((n - 1) / 11.0), 20, 20000, 1)));
wetBand(n, 3) = wet(vgroup("%2n", hslider("[3]Wet EQ %2n Gain[unit:dB]", 0, -24, 24, 0.1)));
wetBand(n, 4) = wet(vgroup("%2n", hslider("[4]Wet EQ %2n Q[scale:log]", 0.71, 0.1, 18, 0.01)));
wetBand(n, 5) = wet(vgroup("%2n", nentry("[5]Wet EQ %2n Slope[style:menu{'12 dB/oct':0;'24 dB/oct':1;'36 dB/oct':2;'48 dB/oct':3}]", 0, 0, 3, 1)));
wetEqualizer = rr.equalizer(12, N, field(0), field(1), field(2), field(3), field(4), field(5)) with { field(k, b) = wetBand(b + 1, k); };

// The dry sound is what the microphones hear of the source, or the input itself; it can also enter the reverb's path.
routed(a, b) = (theReverb.dryAndWet(a, b), asItIs(FORMAT, a, b)) : ro.interleave(N, 3) : par(o, N, paths) : ro.interleave(2, N) with {
  paths(dry, wet, raw) = dry + rawDry * (raw - dry), wet + directInWet * dry;
};
// The input, without the room. In Ambisonics, two sounds at 30 degrees on each side of the front.
asItIs(3, l, r) = (rr.ambisonicGains(ORDER, cos(ma.PI / 6), 0.5, 0) : par(c, N, *(l))), (rr.ambisonicGains(ORDER, cos(ma.PI / 6), -0.5, 0) : par(c, N, *(r))) :> par(c, N, _);
asItIs(format, l, r) = l, r, par(o, N - 2, 0);
levels = (par(o, N, *(dryGain)), par(o, N, *(wetGain))) :> par(o, N, *(outputGain));

heardChannels = mics(nentry("[B]Output channels", 25, 1, 25, 1)); // in Ambisonics

// The low frequencies channel, then fewer channels if the host asks.
loudspeakers(1) = (si.bus(8) <: (par(o, 8, *((o != 3) & ((o < 6) | theReverb.sevenOne))) :> rr.lowChannel(5 + 2 * theReverb.sevenOne, cutoff, gain)), si.bus(8))
  : (\(low, l, r, c, none, bl, br, sl, sr).(l, r, c, low, bl, br, sl, sr)) : rr.foldDown(theReverb.sevenOne, channels) with {
  cutoff = mics(hslider("[9]LFE low-pass[unit:Hz]", 120, 40, 250, 1));
  gain = mics(checkbox("[8]LFE")) * ba.db2linear(mics(hslider("[A]LFE level[unit:dB]", 0, -24, 12, 0.1))) : soft;
  channels = mics(nentry("[B]Output channels", 8, 1, 8, 1));
};
loudspeakers(3) = rr.ambisonicFold(ORDER, heardChannels);
loudspeakers(format) = si.bus(N);

// The input when bypassed: on as many channels as the rest.
ending(3) = rr.ambisonicFold(ORDER, heardChannels);
ending(format) = si.bus(N);

// The reverberation time of each band, shown.
shown = par(b, 12, theReverb.decayTimeOf(b) : bands(vgroup("[3]Decay time", hbargraph("Decay time %2n[unit:s]", 0, 30))) with { n = b + 1; }) :> _;

process(l, r) = (routed(l * inputGain, r * inputGain) : dryEqualizer, wetEqualizer : levels : loudspeakers(FORMAT)), (asItIs(FORMAT, l, r) : ending(FORMAT))
  : ro.interleave(N, 2) : par(o, N, si.interpolate(bypass)) : attach(_, shown), par(o, N - 1, _);
