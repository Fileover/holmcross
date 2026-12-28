// ownwords_test.c -- asks port/sys/portwords.c for its words, without the game (port/tests/ownwords.py)
//
//     test LANGUAGE        each line that comes in, as the game would show it in that language; "\n" in it is a new line, both ways
//     test box             the same as in a box of the system before a disc is read: in the language of the variable LANG
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sys/portwords.h"

int translationOn = 1;                          // the font of a European disc is in use

void Window_Language( char *to, int size )
{
    const char *is = getenv( "LANG" );

    snprintf( to, size, "%s", is ? is : "" );
}

int main( int argc, char **argv )
{
    static char line[4096], text[4096], to[8192];
    int         isBox = argc == 2 && !strcmp( argv[1], "box" );
    const char  *from;
    char        *at;

    if ( argc != 2 || ( !isBox && !PortWords_Force( argv[1] ) ) ) {
        return 2;
    }
    if ( !isBox ) {
        PortWords_Choose( WORDS_ENGLISH );
    }
    while ( fgets( line, sizeof( line ), stdin ) ) {
        line[strcspn( line, "\n" )] = 0;
        for ( from = line, at = text; *from; from++ ) {
            if ( from[0] == '\\' && from[1] == 'n' ) {
                *at++ = '\n';
                from++;
            } else {
                *at++ = *from;
            }
        }
        *at = 0;
        if ( isBox ) {
            PortWords_ForBox( text, to, sizeof( to ) );
        } else {
            snprintf( to, sizeof( to ), "%s", PortWords_Of( text ) );
        }
        for ( from = to; *from; from++ ) {
            if ( *from == '\n' ) {
                printf( "\\n" );
            } else {
                putchar( *from );
            }
        }
        putchar( '\n' );
    }
    return 0;
}
