// colours.h -- other colours for the finished picture, on its way to the window (colours.c)
#ifndef SYS_COLOURS_H
#define SYS_COLOURS_H

// Settings. The rows go from 0 to twice COLOUR_MIDDLE, and the middle leaves everything as it is.
#define COLOUR_MIDDLE   5

enum { COLOURS_ORIGINAL, COLOURS_VIVID, COLOURS_WARM, COLOURS_COOL, COLOURS_SOFT, COLOURS_TELEVISION, COLOURS_SEPIA, COLOURS_GREY, COLOUR_STYLES };

extern int  colourStyle, colourBrightness, colourContrast, colourSaturation, colourGamma, colourTemperature;

const unsigned *Colours_Of( const unsigned *dots, int count );      // the same ones when nothing is set; else others, until the next call

#endif
