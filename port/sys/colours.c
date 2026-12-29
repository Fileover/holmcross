// colours.c -- other colours for the picture: styles that are ready, and rows to adjust them (the page "Filters")
//
// It is done with the finished picture, 0xRRGGBB, right before the graphics card gets it (window.c), and to a copy. So nothing else knows of it: not the game, a save
// state, --shot, --record or the second screen. When nothing is set there is no copy either.
//
// TWO STEPS. The first is with light, not with the numbers of the colours: half of a number is about a fifth of the light. Only there grey has the brightness of the colour
// that it stands for, and a warmer picture that of a warmer lamp. It is one matrix for all of what a style and the rows want of it. Where a colour would become
// stronger than the screen has it, it is made as much greyer as it needs to fit, at the same brightness: so nothing turns into another colour, and no two
// shades into one. The second step is a curve for each of the three numbers: brightness, contrast, gamma. Every curve goes up all the way and ends within
// what there is, so no shades fall together at either end, and white never comes near black: whatever is set, the menu can be read.
//
// WHAT IT COSTS. The console has 32768 colours, and nearly every dot has one of them: those are worked out once, when something is set, and looked up. The others are of
// films, of pictures that fade into each other, and of what the port draws with softer edges; they are worked out one by one, and kept: a fade has some thousands of them,
// and at a high resolution each of them many times.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "colours.h"

int colourStyle = COLOURS_ORIGINAL;
int colourBrightness = COLOUR_MIDDLE, colourContrast = COLOUR_MIDDLE, colourSaturation = COLOUR_MIDDLE, colourGamma = COLOUR_MIDDLE, colourTemperature = COLOUR_MIDDLE;

#define GAMMA           2.2             // the light of a colour is its number, of 0 to 1, to the power of this
#define MIDDLE_GREY     0.42            // what contrast leaves where it is: the game is darker than half
#define CURVE           4096            // places of the curve

/* ===== What a style and a step of each row are ===== */

typedef struct {
    double  saturation;                 // 1: as it is, 0: grey
    double  warmth;                     // in mired, see Lamp
    double  contrast;                   // 1: as it is
    double  black, white;               // between which numbers the picture lies
    double  tint[3];                    // the colour that grey becomes; white stays white
} style_t;

static const style_t styles[COLOUR_STYLES] = {
    [COLOURS_ORIGINAL]   = { 1.00,   0, 1.00, 0.00, 1.00, { 1.00, 1.00, 1.00 } },
    [COLOURS_VIVID]      = { 1.28,   0, 1.12, 0.00, 1.00, { 1.00, 1.00, 1.00 } },
    [COLOURS_WARM]       = { 1.00,  45, 1.00, 0.00, 1.00, { 1.00, 1.00, 1.00 } },
    [COLOURS_COOL]       = { 1.00, -40, 1.00, 0.00, 1.00, { 1.00, 1.00, 1.00 } },
    [COLOURS_SOFT]       = { 0.80,   0, 0.84, 0.00, 1.00, { 1.00, 1.00, 1.00 } },
    [COLOURS_TELEVISION] = { 0.62,  20, 1.28, 0.06, 0.92, { 0.86, 1.06, 0.72 } },       // worn: pale, a little green, and dark is never quite dark
    [COLOURS_SEPIA]      = { 0.00,   0, 1.00, 0.00, 1.00, { 1.38, 0.95, 0.38 } },
    [COLOURS_GREY]       = { 0.00,   0, 1.00, 0.00, 1.00, { 1.00, 1.00, 1.00 } },
};

#define BRIGHTNESS_STEP 1.08            // times as much
#define CONTRAST_STEP   1.07
#define GAMMA_STEP      1.06
#define MORE_COLOUR     0.12            // of 1; to the left it goes down to no colour at all
#define WARMTH_STEP     14

/* ===== The first step: light ===== */

typedef double matrix_t[3][3];

static const double eye[3] = { 0.2126, 0.7152, 0.0722 };        // how bright red, green and blue of the same light look

static void Then( matrix_t all, const matrix_t next )
{
    matrix_t    was;
    int         i, j;

    memcpy( was, all, sizeof( was ) );
    for ( i = 0; i < 3; i++ ) {
        for ( j = 0; j < 3; j++ ) {
            all[i][j] = next[i][0] * was[0][j] + next[i][1] * was[1][j] + next[i][2] * was[2][j];
        }
    }
}

// So much of the colour, and grey as bright as it for the rest.
static void Saturate( matrix_t all, double much )
{
    matrix_t    next;
    int         i, j;

    for ( i = 0; i < 3; i++ ) {
        for ( j = 0; j < 3; j++ ) {
            next[i][j] = ( i == j ) * much + ( 1 - much ) * eye[j];
        }
    }
    Then( all, next );
}

static void Tint( matrix_t all, const double tint[3] )
{
    double      bright = eye[0] * tint[0] + eye[1] * tint[1] + eye[2] * tint[2];
    matrix_t    next = { { tint[0] / bright, 0, 0 }, { 0, tint[1] / bright, 0 }, { 0, 0, tint[2] / bright } };

    Then( all, next );
}

// White as the light of something that glows, by Planck's law. A screen's white is that of 6500 degrees Kelvin. The eye sees equal steps not in the degrees but in a
// million divided by them, the mired; more of it is warmer. The strongest of the three colours stays, so nothing becomes more than white.
static void Lamp( matrix_t all, double warmth )
{
    static const double wave[3] = { 610, 550, 465 };            // of red, green and blue, in nanometres
    matrix_t            next = { { 0 } };
    double              usual = 1e6 / 6500, light[3], most = 0;
    int                 i;

    for ( i = 0; i < 3; i++ ) {
        light[i] = ( exp( 14.388 / wave[i] * usual ) - 1 ) / ( exp( 14.388 / wave[i] * ( usual + warmth ) ) - 1 );
        most = light[i] > most ? light[i] : most;
    }
    for ( i = 0; i < 3; i++ ) {
        next[i][i] = light[i] / most;
    }
    Then( all, next );
}

/* ===== The second step: the numbers ===== */

// More than 1: an S through black, the middle and white. Less: a straight line, black a little lighter and white a little darker.
static double Contrast( double x, double much )
{
    if ( much <= 1 ) {
        return MIDDLE_GREY + ( x - MIDDLE_GREY ) * much;
    }
    return x < MIDDLE_GREY ? MIDDLE_GREY * pow( x / MIDDLE_GREY, much ) : 1 - ( 1 - MIDDLE_GREY ) * pow( ( 1 - x ) / ( 1 - MIDDLE_GREY ), much );
}

// So many times as much; more than that bends down towards white, so that light shades do not all become white.
static double Brighten( double x, double much )
{
    return much <= 1 ? x * much : x * much / ( 1 + ( much - 1 ) * x * x );
}

/* ===== Both together ===== */

typedef struct {
    int     style, brightness, contrast, saturation, gamma, temperature;
} look_t;

static look_t           made;                   // what these are for
static float            light[256];             // of a number
static float            mix[3][3];
static unsigned char    curve[CURVE];           // by the root of the light: so dark places have as many steps as they need
static unsigned         table[1 << 15];         // of the console's colours
static struct {
    unsigned    dot, is;
}                       kept[1 << 15];          // of others: each has one place, where the last one that came is

#define PLACE( dot )    ( ( dot ) * 2654435761u >> 17 )
#define NO_DOT          0xFFFFFFFF

static unsigned Number( float is )
{
    return curve[is <= 0 ? 0 : is >= 1 ? CURVE - 1 : (int)( sqrtf( is ) * ( CURVE - 1 ) + 0.5f )];
}

static unsigned Dot( unsigned dot )
{
    float   from[3] = { light[dot >> 16 & 255], light[dot >> 8 & 255], light[dot & 255] }, to[3], bright, most = 1, least = 0, keep = 1;
    int     i;

    for ( i = 0; i < 3; i++ ) {
        to[i] = mix[i][0] * from[0] + mix[i][1] * from[1] + mix[i][2] * from[2];
        most = to[i] > most ? to[i] : most;
        least = to[i] < least ? to[i] : least;
    }
    if ( most > 1 || least < 0 ) {              // the screen has no such colour: a greyer one that is as bright
        bright = (float)eye[0] * to[0] + (float)eye[1] * to[1] + (float)eye[2] * to[2];
        bright = bright > 1 ? 1 : bright;
        if ( most > 1 ) {
            keep = ( 1 - bright ) / ( most - bright );
        }
        if ( least < 0 && bright < keep * ( bright - least ) ) {
            keep = bright / ( bright - least );
        }
        for ( i = 0; i < 3; i++ ) {
            to[i] = bright + ( to[i] - bright ) * keep;
        }
    }
    return Number( to[0] ) << 16 | Number( to[1] ) << 8 | Number( to[2] );
}

static unsigned Other( unsigned dot )
{
    unsigned place = PLACE( dot );

    if ( kept[place].dot != dot ) {
        kept[place].dot = dot;
        kept[place].is = Dot( dot );
    }
    return kept[place].is;
}

static void Make( const look_t *look )
{
    const style_t   *s = &styles[look->style];
    matrix_t        all = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    unsigned        start = Clock_Microseconds();
    int             i, j;

    Saturate( all, s->saturation );
    Tint( all, s->tint );
    Saturate( all, look->saturation < 0 ? 1 + (double)look->saturation / COLOUR_MIDDLE : 1 + look->saturation * MORE_COLOUR );
    Lamp( all, s->warmth + look->temperature * WARMTH_STEP );
    for ( i = 0; i < 3; i++ ) {
        for ( j = 0; j < 3; j++ ) {
            mix[i][j] = all[i][j];
        }
    }
    for ( i = 0; i < 256; i++ ) {
        light[i] = pow( i / 255.0, GAMMA );
    }
    for ( i = 0; i < CURVE; i++ ) {
        double x = pow( (double)i / ( CURVE - 1 ), 2 / GAMMA );

        x = s->black + Contrast( x, s->contrast ) * ( s->white - s->black );
        x = Contrast( Brighten( x, pow( BRIGHTNESS_STEP, look->brightness ) ), pow( CONTRAST_STEP, look->contrast ) );
        curve[i] = pow( x, pow( GAMMA_STEP, -look->gamma ) ) * 255 + 0.5;
    }
    for ( i = 0; i < 1 << 15; i++ ) {
        unsigned five = ( i & 0x7C00 ) << 9 | ( i & 0x3E0 ) << 6 | ( i & 0x1F ) << 3;

        table[i] = Dot( five | ( five >> 5 & 0x070707 ) );
        kept[i].dot = NO_DOT;
    }
    Log_Print( LOG_SYS, "colours: made in %u us", Clock_Microseconds() - start );
}

const unsigned *Colours_Of( const unsigned *dots, int count )
{
    static unsigned *to;
    look_t          look = { colourStyle, colourBrightness - COLOUR_MIDDLE, colourContrast - COLOUR_MIDDLE, colourSaturation - COLOUR_MIDDLE, colourGamma - COLOUR_MIDDLE,
                             colourTemperature - COLOUR_MIDDLE };
    static const look_t original;
    int             i;

    if ( !memcmp( &look, &original, sizeof( look ) ) || ( !to && !( to = malloc( PICTURE_DOTS * sizeof( *to ) ) ) ) ) {
        return dots;
    }
    if ( memcmp( &look, &made, sizeof( look ) ) ) {
        Make( &look );
        made = look;
    }
    for ( i = 0; i < count; i++ ) {
        unsigned dot = dots[i];

        // the console's five bits of a colour are eight here, with its upper three once more below: whatever is not so is none of its colours
        to[i] = ( dot >> 5 ^ dot ) & 0x070707 ? Other( dot ) : table[( dot >> 9 & 0x7C00 ) | ( dot >> 6 & 0x3E0 ) | ( dot >> 3 & 0x1F )];
    }
    return to;
}
