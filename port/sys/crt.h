// crt.h -- the picture as on an old television: the dark lines, the colour mask and the bulge of its glass (crt.c)
#ifndef CRT_H
#define CRT_H

#include <SDL2/SDL.h>

// The glow of a "Television": so much of a blurred copy of the picture is added to it, and so much more where that is white.
#define CRT_GLOW        0.08
#define CRT_GLOW_WHITE  0.18

enum { CRT_OFF, CRT_LINES, CRT_TELEVISION };    // the setting "CRT filter"

// The glass that lies over the picture, in dots of the window. Curved it is that of the whole television, with the strips above and below the picture.
typedef struct {
    int         kind, curved;
    SDL_Rect    at, picture;            // where the glass is, and the picture under it
    int         lines;                  // that the picture has, of the console's
} crtGlass_t;

#define CRT_DOTS_WIDE( glass )  ( (glass)->kind == CRT_TELEVISION || (glass)->curved ? (glass)->at.w : 1 )     // 1: all columns are the same

// Rows of the glass from first on (0 has to be the first call), as wide as that, for a texture of ARGB8888 with SDL_BLENDMODE_MUL: each dot says how much lighter or darker the picture is there.
void Crt_Glass( const crtGlass_t *glass, int first, int rows, Uint32 *to );

// A curved picture is drawn as a net of triangles.
#define CRT_ACROSS      32
#define CRT_DOWN        24
#define CRT_CORNERS     ( ( CRT_ACROSS + 1 ) * ( CRT_DOWN + 1 ) )
#define CRT_INDICES     ( CRT_ACROSS * CRT_DOWN * 6 )

void Crt_Net( const crtGlass_t *glass, SDL_Vertex corners[CRT_CORNERS], int indices[CRT_INDICES] );

#endif
