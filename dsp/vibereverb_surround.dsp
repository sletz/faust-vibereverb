declare name "Faust VibeReverb surround";
declare author "Grame, after VibeReverb by Pemace Electro";
declare copyright "Copyright (C) 2026 Pemace Electro (VibeReverb), Grame (Faust port)";
declare license "GPL-3.0-only";
declare version "0.1.0";

process = library("vibereverb.dsp")[FORMAT = 1;].process;
