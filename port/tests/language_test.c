// language_test.c -- pairs the texts of two discs with nothing of the port around it, and with discs that are damaged on purpose (port/tests/language.py)
//
//     language_test OURS OTHER ask                       every way to ask for a text gives the same one
//     language_test OURS MADE made                      what is found of each map of a disc of language_make.c, and whether the right texts are pairs
//     language_test OURS OTHER letters                   what the port makes of a font's boxes: each has the accent of the disc's own letter, over the plain one
//     language_test OURS OTHER hostile SEED COUNT        so many times with other bytes in the files, the American ones too; under the compiler's guards
//
// OURS and OTHER are images. It prints counts only.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../sys/accents.h"
#include "../sys/language.h"

#define FILES       4
#define MAP_BYTES   0x91000
#define MAP_DATA    0x15000

static const char *const names[FILES] = { "SYSTEM.CNF", "EXE/WILDARMS.EXE", "SYS/UT0.OVR", "BIN/CDSTG.BIN" };

typedef struct {
    otherDisc_t     disc;                       // first
    unsigned char   *bytes[FILES], *right[FILES];
    int             size[FILES], said[FILES];   // said: what the directory has
} memory_t;

static int Find( otherDisc_t *disc, const char *name, int *file, int *size )
{
    memory_t    *of = (memory_t *)disc;
    int         i;

    for ( i = 0; i < FILES; i++ ) {
        if ( !strcmp( name, names[i] ) ) {
            *file = i;
            *size = of->said[i];
            return 1;
        }
    }
    return 0;
}

static int Read( otherDisc_t *disc, int file, unsigned at, void *to, unsigned size )
{
    memory_t *of = (memory_t *)disc;

    if ( file < 0 || file >= FILES || at > (unsigned)of->size[file] || size > of->size[file] - at ) {
        return 0;
    }
    memcpy( to, of->bytes[file] + at, size );
    return 1;
}

static void Fill( memory_t *to, const char *path )
{
    char        why[200];
    otherDisc_t *from = OtherImage_Open( path, why, sizeof( why ) );
    int         i, file;

    if ( !from ) {
        printf( "%s\n", why );
        exit( 2 );
    }
    to->disc = (otherDisc_t){ Find, Read };
    for ( i = 0; i < FILES; i++ ) {
        if ( !from->find( from, names[i], &file, &to->size[i] ) ) {
            exit( 2 );
        }
        to->said[i] = to->size[i];
        to->right[i] = malloc( to->size[i] );
        to->bytes[i] = malloc( to->size[i] );
        if ( !from->read( from, file, 0, to->right[i], to->size[i] ) ) {
            exit( 2 );
        }
        memcpy( to->bytes[i], to->right[i], to->size[i] );
    }
    OtherImage_Close( from );
}

static unsigned state = 1;

static unsigned Random( unsigned below )
{
    state = state * 1103515245u + 12345;
    return below ? ( state >> 8 ) % below : 0;
}

/* ===== ask ===== */

static void Fail( const char *what, int table, int number )
{
    printf( "%s: %d, %d\n", what, table, number );
    exit( 1 );
}

static int Ask( language_t *of )
{
    const languageList_t    *all = Language_Program( of );
    int                     i, k, asked = 0;

    for ( i = 0; i < all->count; i++ ) {
        const languageText_t *text = &all->texts[i], *found = Language_At( all, text->at ), *behind = Language_At( all, text->at + text->lead );

        if ( Language_OfTable( of, text->table, text->number ) != text || !found || found->at != text->at || !behind || behind->at != text->at ) {
            Fail( "a text of the program is not found again", text->table, text->number );
        }
        if ( text->text && ( text->text[text->textSize] || text->ours[text->size] ) ) {
            Fail( "a text has no end", text->table, text->number );
        }
        asked++;
    }
    if ( Language_OfTable( of, -1, 0 ) || Language_OfTable( of, LANGUAGE_TABLES, 0 ) || Language_OfTable( of, 0, -1 ) || Language_OfTable( of, 0, 4 ) || Language_At( all, 0 )
         || Language_At( all, 0xFFFFFFFF ) ) {
        Fail( "a text that is not there was found", 0, 0 );
    }
    for ( k = -1; k <= 128; k++ ) {
        const languageMap_t *map = Language_Map( of, k );

        for ( i = 0; i < map->list.count; i++ ) {
            if ( Language_At( &map->list, map->list.texts[i].at ) != &map->list.texts[i] || map->list.texts[i].number != i ) {
                Fail( "a text of a map is not found again", k, i );
            }
            asked++;
        }
        if ( map->isThere != ( k >= 0 && k < 127 + 1 && k != 25 ) || Language_Map( of, k ) != map ) {
            Fail( "a map is there or not, and should not be so", k, map->isThere );
        }
    }
    return asked;
}

/* ===== made ===== */

// The four letters that language_make.c puts in front: the number of the text that it was.
static int NumberIn( const languageText_t *of )
{
    int i, number = 0;

    for ( i = 0; i < 4; i++ ) {
        if ( i >= of->textSize || of->text[i] < 'A' || of->text[i] > 'P' ) {
            return -1;
        }
        number = number * 16 + of->text[i] - 'A';
    }
    return number;
}

static void PrintMade( language_t *of )
{
    int map, i;

    for ( map = 0; map < 128; map++ ) {
        const languageMap_t *is = Language_Map( of, map );
        int                 wrong = 0;

        for ( i = 0; i < is->list.count; i++ ) {
            wrong += is->list.texts[i].text && NumberIn( &is->list.texts[i] ) != i;
        }
        printf( "%d %d %d %d %d %d %d wrong %d\n", map, is->list.count, is->others, is->paired, is->isByOrder, is->added, is->removed, wrong );
    }
}

/* ===== hostile ===== */

// A few bytes, a few words that may be addresses of that place, or a stretch of nothing or anything; in one of the parts that are read.
static void Damage( unsigned char *bytes, int from, int size, unsigned address )
{
    int     times = 1 + Random( 40 ), kind = Random( 5 ), i, at;

    while ( times-- ) {
        at = from + Random( size - 256 );
        switch ( kind ) {
        case 0:
            bytes[at] = Random( 256 );
            break;
        case 1: {
            unsigned word = address + Random( size + 64 );

            at &= ~3;
            for ( i = 0; i < 4; i++ ) {
                bytes[at + i] = word >> i * 8;
            }
            break;
        }
        case 2:
            memset( bytes + at, Random( 3 ) ? 0 : 255, 1 + Random( 255 ) );
            break;
        case 3:
            for ( i = Random( 255 ); i >= 0; i-- ) {
                bytes[at + i] = Random( 256 );
            }
            break;
        case 4:
            memmove( bytes + at, bytes + from + Random( size - 256 ), 1 + Random( 255 ) );
            break;
        }
    }
}

static void Hostile( memory_t *disc, int count )
{
    int     opened = 0, i, k, n, texts = 0, paired = 0;
    double  longest = 0;

    for ( n = 0; n < count; n++ ) {
        int         side = Random( 4 ) != 0, map = Random( 128 ), what = Random( 3 );
        char        why[200];
        memory_t    *of = &disc[side];
        clock_t     began = clock();
        language_t  *language;

        if ( what == 0 ) {
            Damage( of->bytes[1], 0x800, 0x10000, 0x80011420 );
        } else if ( what == 1 ) {
            Damage( of->bytes[2], 0, of->size[2], 0x801B0000 );
        }
        if ( Random( 8 ) == 0 ) {
            i = 1 + Random( 3 );
            of->said[i] = Random( 2 ) ? Random( of->size[i] ) : Random( 2 ) ? 0x7FFFFFFF : -5;
        }
        language = Language_Open( &disc[0].disc, &disc[1].disc, why, sizeof( why ) );
        if ( language ) {
            opened++;
            for ( k = 0; k < 6; k++ ) {
                const languageMap_t *is;

                Damage( of->bytes[3], map * MAP_BYTES, Random( 3 ) ? MAP_DATA : 0x100, 0x8014F000 );
                is = Language_Map( language, map );
                for ( i = 0; i < is->list.count; i++ ) {        // every byte is looked at
                    const languageText_t *text = &is->list.texts[i];

                    texts += text->size + text->ours[text->size] >= 0;
                    paired += text->text && text->textSize + text->text[text->textSize] >= 0;
                }
                memcpy( of->bytes[3] + map * MAP_BYTES, of->right[3] + map * MAP_BYTES, MAP_DATA );
                map = Random( 128 );
            }
            Language_Font( language, 0 );
            Language_Font( language, 1 );
        }
        Language_Close( language );
        for ( i = 0; i < FILES; i++ ) {
            of->said[i] = of->size[i];
            if ( i < 3 ) {
                memcpy( of->bytes[i], of->right[i], of->size[i] );
            }
        }
        if ( (double)( clock() - began ) / CLOCKS_PER_SEC > longest ) {
            longest = (double)( clock() - began ) / CLOCKS_PER_SEC;
        }
    }
    printf( "%d damaged pairs, %d of them opened; %d texts, %d with a partner; the slowest took %.1f s\n", count, opened, texts, paired, longest );
}

/* ===== Letters that the font lacks ===== */

// The capital A, I, O and U with the accent of the font's own E, and what has to stay.
static int TestLetters( language_t *of )
{
    static const unsigned char  capitals[4][2] = { { 0xB5, 'A' }, { 0xD6, 'I' }, { 0xE0, 'O' }, { 0xE9, 'U' } };
    languageFont_t              font = Language_Font( of, 1 ), again = Language_Font( of, 1 );
    const unsigned char         *own = font.letters + ( 0x90 - 0x20 ) * LANGUAGE_LETTER_BYTES;
    int                         i, y, made = 0;

    if ( !font.letters ) {
        Fail( "there is no font", 0, 0 );
    }
    for ( i = 0; i < 0x100; i++ ) {
        made += Accents_IsIn( font.made, i );
        if ( Accents_IsIn( font.made, i ) != Accents_IsIn( again.made, i ) || ( i < 0xB0 && Accents_IsIn( font.made, i ) ) ) {
            Fail( "a letter that the disc has was made", i, 0 );
        }
    }
    for ( i = 0; i < 4 && made; i++ ) {
        const unsigned char *is = font.letters + ( capitals[i][0] - 0x20 ) * LANGUAGE_LETTER_BYTES, *plain = font.letters + ( capitals[i][1] - 0x20 ) * LANGUAGE_LETTER_BYTES;

        for ( y = 15; y > 0 && !plain[y]; y-- ) {
        }
        if ( !Accents_IsIn( font.made, capitals[i][0] ) || is[0] != own[0] || is[1] != own[1] || is[2] == 0 || is[2] == 0xFF || is[y] != plain[y] || is[y + 1] ) {
            Fail( "a letter is not made right", capitals[i][0], y );
        }
    }
    return made;
}

// Which of these letters, two hexadecimal digits each, the font has only an empty place or a box for: a picture that many have. port/tests/ownwords.py
static void TestHas( language_t *of, const char *codes )
{
    languageFont_t  font = Language_Font( of, 1 );
    unsigned        code;

    for ( ; sscanf( codes, "%2x", &code ) == 1; codes += 2 ) {
        const unsigned char *letter = font.letters + ( code - 0x20 ) * LANGUAGE_LETTER_BYTES;
        int                 i, alike = 0, dots = 0;

        for ( i = 0; i < LANGUAGE_LETTER_BYTES; i++ ) {
            dots += letter[i] != 0;
        }
        for ( i = 0x80; i < 0x100; i++ ) {
            alike += !memcmp( letter, font.letters + ( i - 0x20 ) * LANGUAGE_LETTER_BYTES, LANGUAGE_LETTER_BYTES );
        }
        if ( !dots || alike >= 8 ) {
            printf( "%02X ", code );
        }
    }
    printf( "end\n" );
}

int main( int argc, char **argv )
{
    static memory_t discs[2];
    char            why[200];
    language_t      *language;

    if ( argc < 4 ) {
        return 2;
    }
    Fill( &discs[0], argv[1] );
    Fill( &discs[1], argv[2] );
    if ( !strcmp( argv[3], "ask" ) || !strcmp( argv[3], "made" ) || !strcmp( argv[3], "letters" ) || !strcmp( argv[3], "has" ) ) {
        language = Language_Open( &discs[0].disc, &discs[1].disc, why, sizeof( why ) );
        if ( !language ) {
            printf( "%s\n", why );
            return 1;
        }
        if ( argv[3][0] == 'm' ) {
            PrintMade( language );
        } else if ( argv[3][0] == 'l' ) {
            printf( "%d letters made\n", TestLetters( language ) );
        } else if ( argv[3][0] == 'h' && argc == 5 ) {
            TestHas( language, argv[4] );
        } else {
            printf( "%d texts found again by every way\n", Ask( language ) );
        }
        Language_Close( language );
    } else if ( argc == 6 && !strcmp( argv[3], "hostile" ) ) {
        state = atoi( argv[4] );
        Hostile( discs, atoi( argv[5] ) );
    }
    return 0;
}
