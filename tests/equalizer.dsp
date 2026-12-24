// One band of the equalizer, on two channels.
rr = library("roomreverb.lib");
process = rr.equalizerBand(2, checkbox("On"), nentry("Type", 0, 0, 7, 1), hslider("Freq", 1000, 20, 20000, 1), hslider("Gain", 0, -24, 24, 0.1), hslider("Q", 0.71, 0.1, 18, 0.01), nentry("Slope", 0, 0, 3, 1));
