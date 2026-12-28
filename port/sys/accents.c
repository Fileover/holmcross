// accents.c -- letters that a European disc's font lacks, made from others that it has
//
// The fonts of the European releases go up to the code 0xFF, in the order of the old IBM sets, but behind 0xAF nearly all of them are one and the same white box.
// The texts use some of those all the same: the Spanish game shows a box for the capital A, I and U with an accent. So the port makes such a letter: the plain letter from
// the disc's own font, and over it the accent of one that has it there. Nothing of a font is in here, only which letter is made of which.
//
// Two others are only a letter's number in another set, or a sign that looks like the one meant: the Italian maps have an o with an accent by its number in Latin 1, and one
// German text has a lone accent for an apostrophe. Those get the picture of that letter.
//
// An accent takes the two highest rows. A capital has no room for that, so it loses a row, as those do that the disc has: the first of two that are alike.
#include <string.h>
#include "accents.h"

#define ROWS        16
#define COLUMNS     8
#define LEAST_BOXES 8                           // so many letters that look the same are no letters

typedef unsigned char letter_t[ROWS][COLUMNS];  // a colour for each dot; 0: none

static const struct {
    unsigned char   code, base;                 // code page 850
    unsigned char   with, without;              // a letter that has the accent, and the same one plain
} composed[] = {
    { 0xB5, 'A', 0x90, 'E' }, { 0xD6, 'I', 0x90, 'E' }, { 0xE0, 'O', 0x90, 'E' }, { 0xE9, 'U', 0x90, 'E' }, { 0xEC, 'y', 0x82, 'e' }, { 0xED, 'Y', 0x90, 'E' },
    { 0xB7, 'A', 0x8A, 'e' }, { 0xD4, 'E', 0x8A, 'e' }, { 0xDE, 'I', 0x8A, 'e' }, { 0xE3, 'O', 0x8A, 'e' }, { 0xEB, 'U', 0x8A, 'e' },
    { 0xB6, 'A', 0x88, 'e' }, { 0xD2, 'E', 0x88, 'e' }, { 0xD7, 'I', 0x88, 'e' }, { 0xE2, 'O', 0x88, 'e' }, { 0xEA, 'U', 0x88, 'e' },
    { 0xD3, 'E', 0x8E, 'A' }, { 0xD8, 'I', 0x8E, 'A' },
    { 0xC6, 'a', 0xA4, 'n' }, { 0xE4, 'o', 0xA4, 'n' }, { 0xC7, 'A', 0xA5, 'N' }, { 0xE5, 'O', 0xA5, 'N' },
    { 0xF2, 0x95, 0x95, 0x95 }, { 0xEF, '\'', '\'', '\'' },              // the same letter
};

#define COMPOSED    (int)( sizeof( composed ) / sizeof( *composed ) )

int Accents_IsIn( const unsigned char *set, int code )
{
    return set[code / 8] >> code % 8 & 1;
}

static int IsSame( const letter_t one, const letter_t other )
{
    return !memcmp( one, other, sizeof( letter_t ) );
}

static int IsEmptyRow( const unsigned char *row )
{
    static const unsigned char none[COLUMNS];

    return !memcmp( row, none, COLUMNS );
}

static int Difference( const unsigned char *one, const unsigned char *other )
{
    int x, count = 0;

    for ( x = 0; x < COLUMNS; x++ ) {
        count += one[x] != other[x];
    }
    return count;
}

// The picture that stands for every letter the font has not: the one that most codes from 0x80 on share. NULL: it has none.
static const letter_t *FindBox( const letter_t *all )
{
    const letter_t  *box = NULL;
    int             i, k, most = LEAST_BOXES - 1;

    for ( i = 0x80; i < 0x100; i++ ) {
        int count = 0;

        for ( k = 0x80; k < 0x100; k++ ) {
            count += IsSame( all[i], all[k] );
        }
        if ( count > most ) {
            most = count;
            box = &all[i];
        }
    }
    return box;
}

static int FirstRow( const letter_t of )
{
    int y;

    for ( y = 0; y < ROWS && IsEmptyRow( of[y] ); y++ ) {
    }
    return y;
}

// The rows of the accent: down to where the letter begins as the plain one does.
static int AccentRows( const letter_t with, const letter_t without )
{
    int first = FirstRow( without ), y;

    for ( y = 1; y < 4 && ( first == ROWS || memcmp( with[y], without[first], COLUMNS ) ); y++ ) {
    }
    for ( y = y == 4 ? 2 : y; y > 1 && IsEmptyRow( with[y - 1] ); y-- ) {
    }
    return y;
}

static void Compose( const letter_t *all, int number, letter_t to )
{
    int accent, first, last, y;

    memcpy( to, all[composed[number].base], sizeof( letter_t ) );
    if ( composed[number].with == composed[number].base ) {
        return;
    }
    accent = AccentRows( all[composed[number].with], all[composed[number].without] );
    for ( first = FirstRow( to ); first < accent; first++ ) {
        int best = first, least = COLUMNS + 1;

        for ( last = ROWS; last > first && IsEmptyRow( to[last - 1] ); last-- ) {
        }
        for ( y = first; y + 1 < last; y++ ) {
            if ( Difference( to[y], to[y + 1] ) < least ) {
                least = Difference( to[y], to[y + 1] );
                best = y;
            }
        }
        memmove( to[first + 1], to[first], ( best - first ) * COLUMNS );    // the row "best" goes, and those over it come down
        memset( to[first], 0, COLUMNS );
    }
    memcpy( to, all[composed[number].with], accent * COLUMNS );
}

// all: of 0x100 codes. Which of those above can be made, and are to be.
static int Mend( letter_t *all, const unsigned char *wanted, unsigned char *made )
{
    const letter_t  *found = FindBox( (const letter_t *)all );
    letter_t        box;
    int             i, count = 0;

    if ( !found ) {
        return 0;
    }
    memcpy( box, *found, sizeof( box ) );
    for ( i = 0; i < COMPOSED; i++ ) {
        int code = composed[i].code;

        if ( ( IsSame( all[code], box ) || ( wanted && Accents_IsIn( wanted, code ) ) ) && !IsSame( all[composed[i].with], box ) && FirstRow( all[composed[i].base] ) < ROWS ) {
            Compose( (const letter_t *)all, i, all[code] );
            if ( made ) {
                made[code / 8] |= 1 << code % 8;
            }
            count++;
        }
    }
    return count;
}

int Accents_MendFont( unsigned char *letters, int count, unsigned char *made )
{
    letter_t    all[0x100] = { 0 };
    int         i, y, x, done;

    for ( i = 0; i < count && i < 0xE0; i++ ) {
        for ( y = 0; y < ROWS; y++ ) {
            for ( x = 0; x < COLUMNS; x++ ) {
                all[0x20 + i][y][x] = letters[i * ROWS + y] >> ( 7 - x ) & 1;
            }
        }
    }
    done = Mend( all, NULL, made );
    for ( i = 0; done && i < count && i < 0xE0; i++ ) {
        for ( y = 0; y < ROWS; y++ ) {
            letters[i * ROWS + y] = 0;
            for ( x = 0; x < COLUMNS; x++ ) {
                letters[i * ROWS + y] |= all[0x20 + i][y][x] << ( 7 - x );
            }
        }
    }
    return done;
}

int Accents_MendPicture( unsigned char (*dots)[256], const unsigned char *wanted )
{
    letter_t    all[0x100];
    int         i, y, done;

    for ( i = 0; i < 0x100; i++ ) {
        for ( y = 0; y < ROWS; y++ ) {
            memcpy( all[i][y], &dots[i / 32 * ROWS + y][i % 32 * COLUMNS], COLUMNS );
        }
    }
    done = Mend( all, wanted, NULL );
    for ( i = 0; done && i < 0x100; i++ ) {
        for ( y = 0; y < ROWS; y++ ) {
            memcpy( &dots[i / 32 * ROWS + y][i % 32 * COLUMNS], all[i][y], COLUMNS );
        }
    }
    return done;
}
