// colours_test.c -- port/sys/colours.c alone, without the game (port/tests/colours.py)
//
//     test pictures        for each line "FROM TO STYLE BRIGHTNESS CONTRAST SATURATION GAMMA TEMPERATURE" (the rows -5 to 5) the picture FROM in other colours, both PPM
//     test cost W H        microseconds for a picture of that size: of the console's colours, of 4000 others, as in a fade, and of any; and for making the tables
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../sys/port.h"
#include "../sys/colours.h"

unsigned Clock_Microseconds( void )
{
    struct timespec now;

    clock_gettime( CLOCK_MONOTONIC, &now );
    return now.tv_sec * 1000000u + now.tv_nsec / 1000;
}

void Log_Print( logKind_t kind, const char *format, ... )
{
    (void)kind;
    (void)format;
}

static unsigned *dots;

static int Change( const char *from, const char *to )
{
    FILE            *file = fopen( from, "rb" );
    int             w, h, i;
    const unsigned  *made;

    if ( !file || fscanf( file, "P6 %d %d 255", &w, &h ) != 2 || fgetc( file ) != '\n' || w * h > PICTURE_DOTS ) {
        return 0;
    }
    for ( i = 0; i < w * h; i++ ) {
        dots[i] = fgetc( file ) << 16;
        dots[i] |= fgetc( file ) << 8;
        dots[i] |= fgetc( file );
    }
    fclose( file );
    made = Colours_Of( dots, w * h );
    file = fopen( to, "wb" );
    fprintf( file, "P6\n%d %d\n255\n", w, h );
    for ( i = 0; i < w * h; i++ ) {
        fputc( made[i] >> 16, file );
        fputc( made[i] >> 8, file );
        fputc( made[i], file );
    }
    return !fclose( file );
}

static unsigned Took( int count )
{
    unsigned    least = ~0u;
    int         i;

    for ( i = 0; i < 20; i++ ) {
        unsigned start = Clock_Microseconds();

        Colours_Of( dots, count );
        start = Clock_Microseconds() - start;
        least = start < least ? start : least;
    }
    return least;
}

static void Cost( int count )
{
    static unsigned some[4000];
    unsigned        at = 1, start, own, fade, others;
    int             i;

    for ( i = 0; i < count; i++ ) {
        unsigned five = ( at = at * 69069 + 1 ) >> 8 & 0xF8F8F8;

        dots[i] = five | ( five >> 5 & 0x070707 );
    }
    colourStyle = COLOURS_VIVID;
    own = Took( count );
    for ( i = 0; i < 4000; i++ ) {
        some[i] = ( at = at * 69069 + 1 ) >> 8;
    }
    for ( i = 0; i < count; i++ ) {
        dots[i] = some[( at = at * 69069 + 1 ) / 256 % 4000];
    }
    fade = Took( count );
    for ( i = 0; i < count; i++ ) {
        dots[i] = ( at = at * 69069 + 1 ) >> 8;
    }
    others = Took( count );
    colourGamma++;
    start = Clock_Microseconds();
    Colours_Of( dots, 0 );
    printf( "%u us, %u us, %u us; the tables %u us\n", own, fade, others, Clock_Microseconds() - start );
}

int main( int argc, char **argv )
{
    static char from[600], to[600];
    int         row[6];

    dots = malloc( PICTURE_DOTS * sizeof( *dots ) );
    if ( argc == 4 ) {
        Cost( atoi( argv[2] ) * atoi( argv[3] ) );
        return 0;
    }
    while ( scanf( "%599s %599s %d %d %d %d %d %d", from, to, &row[0], &row[1], &row[2], &row[3], &row[4], &row[5] ) == 8 ) {
        colourStyle = row[0];
        colourBrightness = COLOUR_MIDDLE + row[1];
        colourContrast = COLOUR_MIDDLE + row[2];
        colourSaturation = COLOUR_MIDDLE + row[3];
        colourGamma = COLOUR_MIDDLE + row[4];
        colourTemperature = COLOUR_MIDDLE + row[5];
        if ( !Change( from, to ) ) {
            return 1;
        }
    }
    return 0;
}
