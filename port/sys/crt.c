// crt.c -- the picture as on an old television: how light each dot of the screen is, and where a bulging glass shows it
//
// Only calculation; window.c draws. All of it is done once for a size of the window and then lies ready in a texture, so a picture costs the processor nothing.
//
// LIGHT, NOT COLOURS. A television draws a line of light, and the eye mixes the light of the line with the dark beside it. The numbers of a colour are not
// light: half of one is about a fifth of the light. So lines and mask are worked out as light, with a mean of exactly 1, and only then turned into what
// a colour has to be multiplied with. That way the picture is as bright as without them, whatever the size.
//
// A LINE IS A WAVE. Across a line the light goes up and down as a cosine. A row of the screen gets the mean of the piece of the wave that it covers.
// A screen of 800 rows has 3 1/3 for each of the console's 240 lines, so no two lines next to each other look alike; but as the wave has no finer part than its own length,
// and the mean is right, no broad bands come of it. (A dark row for each line, the simple way, gives 3, 3 and 4 rows by turns, which is seen as bands.)
// With less than three rows for a line the wave gets weaker, and with two it is gone: finer ones cannot be shown.
#include <math.h>
#include "crt.h"

#define GAMMA           2.2             // the light of a colour is its number, of 0 to 1, to the power of this
#define PI              3.14159265358979

#define LINES_DEPTH     0.62            // how far the wave goes from its mean: with 1 the dark between two lines would be black
#define TELEVISION_DEPTH    0.62
#define MASK_DEPTH      0.16            // how much of a colour a stripe of another one loses
#define USUAL_COLOUR    0.20            // of 1: a colour like this keeps its light exactly with the glow; brighter ones gain a little, darker ones lose some
#define FINE_SCREEN     1800            // rows: from there on a stripe of the mask is two dots wide

#define BULGE_ACROSS    0.022           // how far in the corners are, of half the picture's width
#define BULGE_DOWN      0.034
#define CORNER          0.035           // the round corners, of the glass's height
#define EDGE            1.5             // dots over which its edge goes to black

#define PHASES          1024            // steps of one line
#define MOST_COLUMNS    6               // after so many the mask begins again

/* ===== The light ===== */

static double ForColour( double light )
{
    return light > 0 ? pow( light, 1 / GAMMA ) : 0;
}

// of a row of the screen whose middle is so far through a line, 0 to 1; rows: how many there are for one line
static double LineLight( double phase, double rows, double depth )
{
    double  piece = PI / rows, weaker = rows - 2;

    weaker = weaker < 0 ? 0 : weaker > 1 ? 1 : weaker;
    return 1 - depth * weaker * cos( 2 * PI * phase ) * sin( piece ) / piece;       // a line is brightest in its middle; sin( x ) / x: the mean over the row
}

// Upright stripes in red, green and blue, as in a tube with a grille. In a stripe of its own a colour has what it loses in the other two.
static double MaskLight( int column, int colour, int wide )
{
    return column / wide % 3 == colour ? 1 + 2 * MASK_DEPTH : 1 - MASK_DEPTH;
}

// SDL_BLENDMODE_MUL gives picture x colour + picture x ( 1 - alpha ): so a picture can become up to twice as light too.
static Uint32 Factor( const double by[3], double on )
{
    double  least = by[0] < by[1] ? by[0] : by[1];
    Uint32  dot;
    int     i, base, more;

    least = on * ( least < by[2] ? least : by[2] );
    base = least > 1 ? 255 : (int)( least * 255 );
    dot = (Uint32)( 255 - base ) << 24;
    for ( i = 0; i < 3; i++ ) {
        more = (int)( on * by[i] * 255 + 0.5 ) - base;
        dot |= (Uint32)( more > 255 ? 255 : more ) << ( 16 - 8 * i );
    }
    return dot;
}

static double   by[MOST_COLUMNS][PHASES][3];        // for a dot in the middle of a line, and so on
static Uint32   dots[MOST_COLUMNS][PHASES];         // the same as a dot of the texture

// The colours of the glass for a whole line and all columns of the mask, in by[], at the brightness of the picture without it. The glow lies over everything and fills the
// dark up a little; what the glass has to lose for that is looked for.
static void MakeColours( const crtGlass_t *glass, int stripe, int columns )
{
    double  rows = (double)glass->picture.h / glass->lines, glow = glass->kind == CRT_TELEVISION ? CRT_GLOW + CRT_GLOW_WHITE * USUAL_COLOUR : 0, low = 0, high = 2, factor, light;
    int     column, phase, i;

    for ( column = 0; column < columns; column++ ) {
        for ( phase = 0; phase < PHASES; phase++ ) {
            light = LineLight( ( phase + 0.5 ) / PHASES, rows, glass->kind == CRT_TELEVISION ? TELEVISION_DEPTH : LINES_DEPTH );
            for ( i = 0; i < 3; i++ ) {
                by[column][phase][i] = ForColour( light * ( glass->kind == CRT_TELEVISION ? MaskLight( column, i, stripe ) : 1 ) );
            }
        }
    }
    while ( high - low > 0.0005 ) {
        factor = ( low + high ) / 2;
        light = 0;
        for ( column = 0; column < columns; column++ ) {
            for ( phase = 0; phase < PHASES; phase += PHASES / 64 ) {
                light += pow( by[column][phase][0] * factor + glow, GAMMA );
            }
        }
        if ( light < 64 * columns ) {
            low = factor;
        } else {
            high = factor;
        }
    }
    for ( column = 0; column < columns; column++ ) {
        for ( phase = 0; phase < PHASES; phase++ ) {
            for ( i = 0; i < 3; i++ ) {
                by[column][phase][i] *= low;
            }
            dots[column][phase] = Factor( by[column][phase], 1 );
        }
    }
}

/* ===== The bulge ===== */

// From a place on the screen to the one in the picture that is seen there, both -1 to 1 from the middle. The middles of the four edges stay where they are, so all of the picture is seen.
static void Flat( float x, float y, float *u, float *v )
{
    *u = x * ( 1 + (float)BULGE_ACROSS * y * y );
    *v = y * ( 1 + (float)BULGE_DOWN * x * x );
}

static void Curved( double u, double v, double *x, double *y )
{
    int i;

    *x = u;
    *y = v;
    for ( i = 0; i < 8; i++ ) {                 // each step is some fifteen times as near
        double nextX = u / ( 1 + BULGE_ACROSS * *y * *y );

        *y = v / ( 1 + BULGE_DOWN * *x * *x );
        *x = nextX;
    }
}

// How much of a dot is on the glass, whose corners are round: 0 to 1.
static double OnGlass( double u, double v, int w, int h )
{
    double  corner = CORNER * h, right = ( fabs( u ) - 1 ) * w / 2 + corner, down = ( fabs( v ) - 1 ) * h / 2 + corner, beyond;

    if ( right > 0 && down > 0 ) {
        beyond = sqrt( right * right + down * down ) - corner;
    } else {
        beyond = ( right > down ? right : down ) - corner;
    }
    beyond = -beyond / EDGE;
    return beyond < 0 ? 0 : beyond > 1 ? 1 : beyond;
}

/* ===== What window.c needs ===== */

// At 4K the glass has 6 million dots, and it is made while the game waits for the window: so nearly all of them come out of a table.
void Crt_Glass( const crtGlass_t *glass, int first, int rows, Uint32 *to )
{
    int     w = glass->at.w, h = glass->at.h, wide = CRT_DOTS_WIDE( glass ), x, y, column, phase;
    int     stripe = h >= FINE_SCREEN ? 2 : 1, columns = glass->kind == CRT_TELEVISION ? 3 * stripe : 1;
    float   forLine = (float)glass->picture.h / glass->lines, begin = ( glass->at.y - glass->picture.y ) / forLine;
    float   inside = 1 - 2 * ( CORNER * h + EDGE + 1 ) / ( h < w ? h : w );        // nearer to the middle than that a dot is on the glass in any case

    if ( first == 0 ) {
        MakeColours( glass, stripe, columns );
    }
    for ( y = first; y < first + rows; y++ ) {
        float down = ( y + 0.5f ) / h * 2 - 1;

        for ( x = 0, column = 0; x < wide; x++, column = column + 1 < columns ? column + 1 : 0 ) {
            float   across = ( x + 0.5f ) / w * 2 - 1, u = across, v = down, line;

            if ( glass->curved ) {
                Flat( across, down, &u, &v );
            }
            line = begin + ( v + 1 ) / 2 * h / forLine;
            phase = (int)( ( line + 64 ) * PHASES ) % PHASES;       // at the corners of a bulging glass it is less than 0
            if ( !glass->curved || ( u < inside && u > -inside && v < inside && v > -inside ) ) {
                *to++ = dots[column][phase];
            } else {
                *to++ = Factor( by[column][phase], OnGlass( u, v, w, h ) );
            }
        }
    }
}

void Crt_Net( const crtGlass_t *glass, SDL_Vertex corners[CRT_CORNERS], int indices[CRT_INDICES] )
{
    int i, j;

    for ( j = 0; j <= CRT_DOWN; j++ ) {
        for ( i = 0; i <= CRT_ACROSS; i++, corners++ ) {
            double  s = (double)i / CRT_ACROSS, t = (double)j / CRT_DOWN, x, y;

            Curved( ( glass->picture.x + s * glass->picture.w - glass->at.x ) / glass->at.w * 2 - 1,
                    ( glass->picture.y + t * glass->picture.h - glass->at.y ) / glass->at.h * 2 - 1, &x, &y );
            corners->position.x = glass->at.x + ( x + 1 ) / 2 * glass->at.w;
            corners->position.y = glass->at.y + ( y + 1 ) / 2 * glass->at.h;
            corners->color = (SDL_Color){ 255, 255, 255, 255 };
            corners->tex_coord.x = s;
            corners->tex_coord.y = t;
        }
    }
    for ( j = 0; j < CRT_DOWN; j++ ) {
        for ( i = 0; i < CRT_ACROSS; i++ ) {
            int at = j * ( CRT_ACROSS + 1 ) + i;

            *indices++ = at;
            *indices++ = at + 1;
            *indices++ = at + CRT_ACROSS + 1;
            *indices++ = at + 1;
            *indices++ = at + CRT_ACROSS + 2;
            *indices++ = at + CRT_ACROSS + 1;
        }
    }
}
