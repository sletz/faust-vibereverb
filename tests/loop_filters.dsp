// The filters in the loop of the late field, as they are designed: a line per sample, its number, then its 12 sections of 5
// coefficients and its gain. The number is -1 while no line is designed.
process = ba.if(from(linesAt, 32), position - linesAt, -1), (theLines : par(f, 61, _), par(f, 3, !)) with {
  ba = library("basics.lib");
  from = theReverb.from; linesAt = theReverb.linesAt; position = theReverb.position; theLines = theReverb.theLines;
  theReverb = library("vibereverb.dsp").theReverb;
};
