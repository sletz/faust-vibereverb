declare name "Faust VibeReverb binaural";
declare author "Grame, after VibeReverb by Pemace Electro";
declare copyright "Copyright (C) 2026 Pemace Electro (VibeReverb), Grame (Faust port)";
declare license "GPL-3.0-only";
declare version "0.6.0";

process = library("vibereverb.dsp")[FORMAT = 2;].process;
