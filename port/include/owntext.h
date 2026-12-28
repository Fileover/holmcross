// owntext.h -- the texts of a European disc that is played alone, where they are longer than the American program has room for (owntext.c)
#ifndef PORT_OWNTEXT_H
#define PORT_OWNTEXT_H

#include "moretexts.h"

// for words.c: a line that the game draws ahead into the video memory, for `most` letters. How many dots it is wide, or 0: it is short enough, and the game draws it.
// isDrawn: into the video memory at x, y; else it is only measured. shown: the text at its place in the game's memory, text: the same with a mod's words.
s32 OwnText_DrawAhead( const u8 *text, const u8 *shown, s32 x, s32 y, s32 most, s32 flags, s32 isDrawn );

const char *OwnText_More( s32 which );          // MORE_*; NULL: this disc has none, or it is the American one

void OwnText_Fill( char *to, s32 size, const char *text, s32 value );       // its codes for a number, and a %d, are that number

// for src/ut0: what the American program draws there itself. 0: it is to do that
s32 OwnText_DrawStartChars( u_long *ot, s32 buf );
s32 OwnText_DrawSaveAsk( u_long *ot, s32 buf );
s32 OwnText_DrawSaveInfo( void );
s32 OwnText_DrawFileAsk( u_long *ot, s32 buf );
void OwnText_BreakLines( char *text, menuPanel_t *panel, const RECT *rect );      // a message in a text box; rect: the window as it is on the disc. text NULL: only the window

#endif
