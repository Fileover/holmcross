// filmedges.c -- where the picture of a film begins: --film-edges=FILE
//
// Decodes every picture of a film and counts, for each of its rows and columns, in how many of them there is anything in it. A film's black
// bars are rows and columns with nothing in any picture; the setting "Opening film" may cut away those, and nothing else.
#include <sys/types.h>
#include <libcd.h>
#include <libpress.h>
#include "port.h"
#include "film.h"

void *realloc( void *, unsigned long );     // the SDK's headers have the place of the usual ones here

#define SQUARE          16                  // dots, which the decoder makes at a time: from the top to the bottom, then from the left to the right
#define COLOURS         3
#define MOST_SIDE       512
#define MOST_CODES      0x30000             // bytes, of a picture
#define LIGHT           40                  // of 255: what the packing leaves of a black dot beside others is darker

enum { ROWS, COLUMNS };

static const char       *filmPath;
static int              lit[2][MOST_SIDE];  // in how many pictures

int FilmEdges_Choose( const char *path )
{
    filmPath = path;
    return *path != 0;
}

int FilmEdges_On( void )
{
    return filmPath != 0;
}

static void CountPicture( u_long *codes, int w, int h )
{
    static u_char   square[SQUARE * SQUARE * COLOURS];
    u_char          isLit[2][MOST_SIDE] = { { 0 } };
    int             x, y, i;

    DecDCTin( codes, 1 );
    for ( x = 0; x < w; x += SQUARE ) {
        for ( y = 0; y < h; y += SQUARE ) {
            DecDCTout( (u_long *)square, sizeof( square ) / 4 );
            for ( i = 0; i < SQUARE * SQUARE * COLOURS; i++ ) {
                if ( square[i] > LIGHT ) {
                    isLit[ROWS][y + i / ( SQUARE * COLOURS )] = 1;
                    isLit[COLUMNS][x + i / COLOURS % SQUARE] = 1;
                }
            }
        }
    }
    for ( i = 0; i < MOST_SIDE; i++ ) {
        lit[ROWS][i] += isLit[ROWS][i];
        lit[COLUMNS][i] += isLit[COLUMNS][i];
    }
}

static void Tell( int what, int count )
{
    int first = 0, last = count - 1;

    while ( first < last && !lit[what][first] ) {
        first++;
    }
    while ( last > first && !lit[what][last] ) {
        last--;
    }
    Log_Always( "film edges: %s %d to %d of %d have a picture, the first in %d of them and the last in %d", what == ROWS ? "rows" : "columns",
                first, last, count, lit[what][first], lit[what][last] );
}

void FilmEdges_Run( void )
{
    u_char          *data = realloc( 0, FILM_FRAME_SECTORS * FILM_SECTOR_BYTES );
    u_long          *codes = realloc( 0, MOST_CODES );
    unsigned        header[FILM_HEADER_BYTES / 4];
    const StHEADER  *head = (const StHEADER *)header;
    int             first, size, at, end, pictures = 0, w = 0, h = 0;

    if ( !data || !codes || !Disc_FindFile( filmPath, &at, &size ) ) {
        Port_Stop( "film edges: there is no film %s", filmPath );
    }
    end = at + size / SECTOR_BYTES;
    for ( ; Film_ReadFrame( &at, end, header, data, &first ); pictures++ ) {
        if ( pictures == 0 ) {
            w = head->width;
            h = head->height;
        }
        if ( head->width != w || head->height != h || w > MOST_SIDE || h > MOST_SIDE || ( *(u_short *)data + 1 ) * 4 > MOST_CODES ) {
            Port_Stop( "film edges: a picture of %d x %d after those of %d x %d", head->width, head->height, w, h );
        }
        DecDCTvlc( (u_long *)data, codes );
        CountPicture( codes, w, h );
    }
    Log_Always( "film edges: %s: %d pictures of %d x %d", filmPath, pictures, w, h );
    if ( pictures ) {
        Tell( ROWS, h );
        Tell( COLUMNS, w );
    }
    Port_Exit( pictures ? 0 : 4 );
}
