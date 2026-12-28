// translation.c -- the texts of a European disc in the place of the American ones, while the game is played
//
// The game stays the American one to the byte. When it is about to draw a text, port/game/words.c asks here for the one that the player's other disc has in
// that place (language.c), and gives the game that one for the moment of drawing. So neither a save nor a save state has anything of the other
// language in it, and both go with either.
//
// A text is known by its address in the console's memory. What is there has to be what the American disc has there, byte for byte. If it is not, the player
// has given a name, a mod has another text, or something else lies there by now: then there is no translation, and the text is shown as it is.
//
// While a text box types, the game knows its place in the text. To each letter of the other text belongs a place in the American one, which the game's memory holds
// instead (Translation_Of): the commands of the two are laid beside each other, and what is between two commands goes along evenly.
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "accents.h"
#include "disc.h"
#include "languagedisc.h"
#include "menudraw.h"
#include "portwords.h"
#include "translation.h"
#include "../include/state.h"

#define PROGRAM_FILE    "EXE/WILDARMS.EXE"
#define OVERLAY_FILE    "SYS/UT0.OVR"
#define OVERLAY_AT      0x801B0000u
#define MAPS_FILE       "BIN/CDSTG.BIN"
#define MAP_AT          0x8014F000u
#define MAP_DATA        0x15000                 // of a map: what has its texts
#define MAP_BYTES       0x91000

int                 language, translationOn;
static char         american[PATH_MAX];
static otherDisc_t  *discs[2];                  // ours, the other
static language_t   *of;
static int          widest[LANGUAGE_TABLES];
static signed char  isWhole[128];               // of each map, once it was asked for: 1, or -1: damaged
STATE_OUT( "of the player's discs", language, translationOn, american, discs, of, widest, isWhole );

/* ===== Which discs there are ===== */

static signed char  found[LANGUAGE_RELEASES];   // 1, or -1: it was looked for
STATE_OUT( "of the player's discs", found );

int Translation_Has( int value )
{
    char path[PATH_MAX];

    if ( Disc_Release() >= 0 ) {
        return value == Disc_Release() + 1;                 // the disc that is played has one language, whatever the setting is
    }
    if ( value == 0 ) {
        return 1;
    }
    if ( !*american ) {
        return 0;
    }
    if ( !found[value - 1] ) {
        found[value - 1] = LanguageDisc_Find( american, value - 1, path ) ? 1 : -1;
    }
    return found[value - 1] > 0;
}

void Translation_IsCut( const char *text )
{
    Log_Print( LOG_SYS, "a text of %d letters does not fit", (int)strlen( text ) );
}

/* ===== Letters ===== */

#define ART_FILE        "SYS/SY0.BIN"
#define ART_PLAYED      "\\SYS\\SY0.BIN;1"
#define ART_FONT        1                       // its picture of the letters
#define ART_MOST        0x80000
#define FONT_X          960                     // where that is in the video memory
#define FONT_Y          256
#define FONT_ACROSS     64                      // 16 bits each, four dots
#define FIRST_ROW       64                      // of the letters from 0x80 on...
#define ROWS            64                      // ...to 0xFF

static unsigned short   rows[2][ROWS][FONT_ACROSS];     // ours, the other's
static int              hasRows;                // and they stay when the disc is given up, for what may still be in the video memory
static languageFont_t   letters;
STATE_OUT( "of the player's discs", rows, hasRows, letters );

// Those of the texts in tables that the disc's other font has no picture of. The menus' picture may have some sign there, which no text means.
static const unsigned char *WantedLetters( void )
{
    static unsigned char    wanted[32];
    STATE_OUT( "used at once", wanted );
    const languageList_t    *all = Language_Program( of );
    int                     i, k;

    memset( wanted, 0, sizeof( wanted ) );
    for ( i = 0; i < all->count; i++ ) {
        const languageText_t *one = &all->texts[i];

        for ( k = one->lead; one->text && k < one->textSize; k++ ) {
            if ( one->text[k] >= 0x80 && Accents_IsIn( letters.made, one->text[k] ) ) {
                wanted[one->text[k] / 8] |= 1 << one->text[k] % 8;
            }
        }
    }
    return wanted;
}

static unsigned char    dots[256][256];
STATE_OUT( "used at once", dots );

static void TakeRows( int side )
{
    int x, y;

    for ( y = 0; y < ROWS; y++ ) {
        for ( x = 0; x < FONT_ACROSS; x++ ) {
            const unsigned char *four = &dots[FIRST_ROW + y][x * 4];

            rows[side][y][x] = four[0] | four[1] << 4 | four[2] << 8 | four[3] << 12;
        }
    }
}

static int ReadRows( int side )
{
    otherDisc_t             *disc = discs[side];
    unsigned char           *file = NULL;
    int                     number, size, isRead;

    isRead = disc->find( disc, ART_FILE, &number, &size ) && size >= 64 && size <= ART_MOST && ( file = malloc( size ) )
             && disc->read( disc, number, 0, file, size ) && MenuDraw_Unpack( file, size, ART_FONT, dots, 256, 256 );
    if ( isRead && side ) {
        Accents_MendPicture( dots, WantedLetters() );
    }
    if ( isRead ) {
        TakeRows( side );
    }
    free( file );
    return isRead;
}

// Of the disc that is played, as it has them itself, and then with those that it lacks.
static int ReadOwnRows( void )
{
    unsigned char   *file = NULL;
    int             sector, size, isRead;

    isRead = Disc_FindFile( ART_PLAYED, &sector, &size ) && size >= 64 && size <= ART_MOST && ( file = malloc( size ) )
             && Disc_ReadPart( ART_PLAYED, 0, file, size ) && MenuDraw_Unpack( file, size, ART_FONT, dots, 256, 256 );
    if ( isRead ) {
        TakeRows( 0 );
        Accents_MendPicture( dots, Disc_LettersMade() );
        TakeRows( 1 );
    }
    free( file );
    return isRead;
}

// Whose rows these are in a video memory: 0 ours, 1 the other's, -1 neither's.
static int WhoseRows( const unsigned short *video )
{
    int side, y;

    for ( side = 1; side >= 0; side-- ) {
        for ( y = 0; y < ROWS && !memcmp( video + ( FONT_Y + FIRST_ROW + y ) * VRAM_W + FONT_X, rows[side][y], sizeof( rows[side][y] ) ); y++ ) {
        }
        if ( y == ROWS ) {
            return side;
        }
    }
    return -1;
}

int Translation_WhoseLetters( void )
{
    return hasRows ? WhoseRows( &vram[0][0] ) : -1;
}

unsigned short *Translation_Letters( int *x, int *y, int *w, int *h )
{
    *x = FONT_X;
    *y = FONT_Y + FIRST_ROW;
    *w = FONT_ACROSS;
    *h = ROWS;
    return &rows[1][0][0];
}

int Translation_Dot( int code, int x, int y )
{
    int across = code % 32 * 8 + x, down = ( code - 0x80 ) / 32 * 16 + y;

    return hasRows && down >= 0 && down < ROWS ? rows[1][down][across / 4] >> across % 4 * 4 & 15 : 0;
}

void Translation_TakeLetters( unsigned short *video )
{
    int y;

    for ( y = 0; hasRows && WhoseRows( video ) == 1 && y < ROWS; y++ ) {
        memcpy( video + ( FONT_Y + FIRST_ROW + y ) * VRAM_W + FONT_X, rows[0][y], sizeof( rows[0][y] ) );
    }
}

const unsigned char *Translation_Letter( int code )
{
    static const unsigned char none[LANGUAGE_LETTER_BYTES];

    return code >= 0x20 && code - 0x20 < letters.count ? letters.letters + ( code - 0x20 ) * LANGUAGE_LETTER_BYTES : none;
}

/* ===== Opening and closing ===== */

static void Close( void )
{
    int i;

    translationOn = 0;
    Language_Close( of );
    of = NULL;
    letters.letters = NULL;
    for ( i = 0; i < 2; i++ ) {
        if ( discs[i] ) {
            OtherImage_Close( discs[i] );
        }
        discs[i] = NULL;
    }
}

static int CountDamaged( char *why, int size )
{
    static const char *const    files[] = { PROGRAM_FILE, OVERLAY_FILE, ART_FILE };     // the maps when they are asked for
    int                         i, bad;

    for ( i = 0; i < 3; i++ ) {
        bad = LanguageDisc_CountDamaged( discs[1], files[i], 0, 0 );
        if ( bad ) {
            snprintf( why, size, "%s is damaged: %d of its sectors do not have the sum that is written in them. Read the disc anew", files[i], bad );
            return bad;
        }
    }
    return 0;
}

static void MeasureTables( void )
{
    const languageList_t    *all = Language_Program( of );
    int                     i;

    memset( widest, 0, sizeof( widest ) );
    for ( i = 0; i < all->count; i++ ) {
        const languageText_t *one = &all->texts[i];

        if ( one->size - one->lead > widest[one->table] ) {
            widest[one->table] = one->size - one->lead;
        }
    }
}

static void Open( void )
{
    const languageRelease_t *release = &languageReleases[language - 1];
    char                    path[PATH_MAX], why[300];

    if ( !LanguageDisc_Find( american, language - 1, path ) ) {
        Log_Always( "language: the %s disc (%s) is not there any more, neither beside the American one nor among the mods: the texts are the American ones", release->name,
                    release->serial );
        found[language - 1] = -1;
        return;
    }
    found[language - 1] = 1;
    discs[0] = LanguageDisc_Open( american, why, sizeof( why ) );
    discs[1] = discs[0] ? LanguageDisc_Open( path, why, sizeof( why ) ) : NULL;
    if ( !discs[1] || CountDamaged( why, sizeof( why ) ) || !( of = Language_Open( discs[0], discs[1], why, sizeof( why ) ) ) ) {
        Log_Always( "language: %s cannot be used: %s. The texts are the American ones", path, why );
        Close();
        return;
    }
    letters = Language_Font( of, 1 );
    if ( !letters.letters ) {
        Log_Always( "language: %s has no letters where the game has them. The texts are the American ones", path );
        Close();
        return;
    }
    hasRows = ReadRows( 0 ) && ReadRows( 1 );
    memset( isWhole, 0, sizeof( isWhole ) );
    MeasureTables();
    translationOn = 1;
    Log_Always( "language: the texts are those of the %s release, %s: %s", release->name, release->serial, path );
}

void Translation_Changed( void )
{
    if ( *american ) {
        Close();
        if ( language ) {
            Open();
        }
        PortWords_Choose( translationOn ? language - 1 : WORDS_ENGLISH );
    }
}

void Translation_Start( const char *path )
{
    if ( Disc_Release() >= 0 ) {
        hasRows = ReadOwnRows();
        translationOn = TRANSLATION_OWN;
        PortWords_Choose( Disc_Release() );
        return;
    }
    snprintf( american, sizeof( american ), "%s", path );
    Translation_Changed();
}

/* ===== Asking ===== */

#define WITHIN          4                       // a text may begin within another one: so many are looked at

// The last text that begins at the address or before it, and reaches it.
static const languageText_t *Around( const languageList_t *in, unsigned address )
{
    int low = 0, high = in->count;

    while ( low < high ) {
        int middle = ( low + high ) / 2;

        if ( in->texts[middle].at <= address ) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    for ( high = low - WITHIN; low > 0 && low > high && in->texts[low - 1].at + in->texts[low - 1].size < address; low-- ) {
    }
    if ( low <= 0 || low <= high ) {
        return NULL;
    }
    for ( low--; low && in->texts[low - 1].at == in->texts[low].at; low-- ) {
    }
    return &in->texts[low];
}

static const languageList_t *ListOfMap( int map )
{
    const languageMap_t *is;

    if ( map < 0 || map >= (int)sizeof( isWhole ) ) {
        return NULL;
    }
    if ( !isWhole[map] ) {
        int bad = LanguageDisc_CountDamaged( discs[1], MAPS_FILE, map * MAP_BYTES, MAP_DATA );

        isWhole[map] = bad ? -1 : 1;
        if ( bad ) {
            Log_Always( "language: map %d is damaged on the other disc: its texts are the American ones", map );
        }
    }
    is = isWhole[map] > 0 ? Language_Map( of, map ) : NULL;
    return is && is->isThere ? &is->list : NULL;
}

const languageText_t *Translation_At( unsigned address, int map )
{
    const languageList_t    *in;
    const languageText_t    *is;

    if ( translationOn != 1 || address < 0x80010000 || address >= OVERLAY_AT ) {    // the screens of the memory card, UT0.OVR, stay as they are for now
        return NULL;
    }
    in = address >= MAP_AT && address < MAP_AT + MAP_DATA ? ListOfMap( map ) : address < MAP_AT ? Language_Program( of ) : NULL;
    is = in ? Around( in, address ) : NULL;
    if ( !is || !is->text || is->textSize < is->lead || memcmp( (const void *)is->at, is->ours, is->size ) || ( (const unsigned char *)is->at )[is->size] != is->ours[is->size] ) {
        return NULL;
    }
    return is;
}

const languageText_t *Translation_OfTable( int table, int number )
{
    const languageText_t *one = translationOn == 1 ? Language_OfTable( of, table, number ) : NULL;

    return one && one->text && one->textSize > one->lead ? one : NULL;
}

const languageText_t *Translation_Find( int table, const char *is )
{
    const languageText_t    *one = NULL;
    int                     i;

    for ( i = 0; !one && i < languageTables[table].count; i++ ) {
        one = Translation_Name( table, i, is );
    }
    return one;
}

const languageText_t *Translation_Name( int table, int number, const char *is )
{
    const languageText_t *one = Translation_OfTable( table, number );

    return one && (int)strlen( is ) == one->size - one->lead && !memcmp( is, one->ours + one->lead, one->size - one->lead ) ? one : NULL;
}

int Translation_Widest( int table )
{
    return table >= 0 && table < LANGUAGE_TABLES ? widest[table] : 0;
}

/* ===== One beside the other ===== */

#define CODE_LINE       13
#define CODE_CLEAR      12
#define CODE_WAIT       16
#define MOST_BYTES      6000
#define MOST_CODES      300
#define KEPT            4

typedef struct { short at, length; } step_t;

static struct {
    const languageText_t    *of;
    unsigned                sum;                // of both: a list of another map may lie where this one was
    translation_t           is;
    unsigned char           text[MOST_BYTES + 1];
    short                   back[MOST_BYTES + 1];
} kept[KEPT];
static int      nextKept;
static step_t   steps[2][MOST_BYTES + 1];       // ours, the other's: letters, and codes with what they are about
static short    codes[2][MOST_CODES];           // which of them are codes, but for new lines
static short    best[MOST_CODES + 1][MOST_CODES + 1];
STATE_OUT( "made again from the discs", kept, nextKept, steps, codes, best );

static int IsPair( int c )
{
    return ( c >= 0x81 && c < 0xA0 ) || ( c >= 0xE0 && c < 0xFD );
}

static int StepsOf( const unsigned char *text, int size, int isOther, step_t *to, short *codesTo, int *codeCount )
{
    static const char   about[32] = { [1] = 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, [17] = 1, 3, [21] = 2, 2, [26] = 1 };
    int                 at, count = 0;

    *codeCount = 0;
    for ( at = 0; at < size; at += to[count++].length ) {
        int length = 1 + ( text[at] < 32 ? about[text[at]] : !isOther && IsPair( text[at] ) );

        to[count] = (step_t){ at, at + length > size ? size - at : length };
        if ( text[at] < 32 && text[at] != CODE_LINE && *codeCount < MOST_CODES ) {
            codesTo[( *codeCount )++] = count;
        }
    }
    return count;
}

// Two codes beside each other: better with the same thing behind them, such as whose name.
static int Score( const unsigned char *one, const step_t *a, const unsigned char *other, const step_t *b )
{
    return one[a->at] != other[b->at] ? 0 : a->length == b->length && !memcmp( one + a->at, other + b->at, a->length ) ? 3 : 1;
}

// The steps of the other text from "from" to "to" go along with ours from ourFrom to ourTo.
static void GoAlong( const step_t *others, int from, int to, const step_t *ours, int ourFrom, int ourTo, int ourEnd, short *back )
{
    int i, k;

    for ( i = from; i < to; i++ ) {
        int place = ourFrom + ( i - from ) * ( ourTo - ourFrom ) / ( to - from );
        int at = place < ourTo ? ours[place].at : ourEnd;

        for ( k = 0; k < others[i].length; k++ ) {
            back[others[i].at + k] = at;
        }
    }
}

static void LayBeside( const unsigned char *ours, int ourSize, const unsigned char *text, int size, short *back )
{
    int codeCount[2], count[2], i, k, a, b, from[2] = { 0, 0 };

    count[0] = StepsOf( ours, ourSize, 0, steps[0], codes[0], &codeCount[0] );
    count[1] = StepsOf( text, size, 1, steps[1], codes[1], &codeCount[1] );
    for ( i = codeCount[0]; i >= 0; i-- ) {
        for ( k = codeCount[1]; k >= 0; k-- ) {
            int score = 0, both;

            if ( i < codeCount[0] && k < codeCount[1] ) {
                score = best[i + 1][k] > best[i][k + 1] ? best[i + 1][k] : best[i][k + 1];
                both = Score( ours, &steps[0][codes[0][i]], text, &steps[1][codes[1][k]] );
                score = both && best[i + 1][k + 1] + both > score ? best[i + 1][k + 1] + both : score;
            }
            best[i][k] = score;
        }
    }
    for ( i = k = 0; i < codeCount[0] && k < codeCount[1]; ) {
        int both = Score( ours, &steps[0][codes[0][i]], text, &steps[1][codes[1][k]] );

        if ( both && best[i][k] == best[i + 1][k + 1] + both ) {
            const step_t *one = &steps[0][codes[0][i]], *other = &steps[1][codes[1][k]];

            GoAlong( steps[1], from[1], codes[1][k], steps[0], from[0], codes[0][i], one->at, back );
            for ( a = 0; a < other->length; a++ ) {
                b = a < one->length ? a : one->length - 1;
                back[other->at + a] = one->at + b;
            }
            from[0] = codes[0][i++] + 1;
            from[1] = codes[1][k++] + 1;
        } else if ( best[i][k] == best[i + 1][k] ) {
            i++;
        } else {
            k++;
        }
    }
    GoAlong( steps[1], from[1], count[1], steps[0], from[0], count[0], ourSize, back );
    back[size] = ourSize;
}

static void Measure( const unsigned char *ours, int size, translation_t *to )
{
    static const char   about[32] = { [1] = 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, [17] = 1, 3, [21] = 2, 2, [26] = 1 };
    int                 at, width = 0, lines = 1;

    to->widest = to->lines = 0;
    for ( at = 0; at <= size; at++ ) {
        int c = at < size ? ours[at] : CODE_CLEAR;

        if ( c >= 32 ) {
            width++;
            at += IsPair( c );
        }
        if ( c == CODE_LINE || c == CODE_CLEAR ) {
            to->widest = width > to->widest ? width : to->widest;
            width = 0;
            lines += c == CODE_LINE;
        }
        to->lines = lines > to->lines ? lines : to->lines;
        if ( c == CODE_CLEAR || c == CODE_WAIT ) {
            lines = 1;
        }
        at += c < 32 ? about[c] : 0;
    }
}

const translation_t *Translation_Of( const languageText_t *one )
{
    int         size = one->textSize - one->lead, oldSize = one->size - one->lead, i;
    unsigned    sum = Port_Sum( Port_Sum( one->at, one->ours, one->size ), one->text, one->textSize );

    for ( i = 0; i < KEPT; i++ ) {
        if ( kept[i].of == one && kept[i].sum == sum ) {
            return &kept[i].is;
        }
    }
    if ( size > MOST_BYTES || oldSize > MOST_BYTES ) {
        return NULL;
    }
    nextKept = ( nextKept + 1 ) % KEPT;
    i = nextKept;
    kept[i].of = one;
    kept[i].sum = sum;
    memcpy( kept[i].text, one->text + one->lead, size );
    kept[i].text[size] = 0;
    kept[i].is = (translation_t){ .text = kept[i].text, .size = size, .back = kept[i].back, .oldSize = oldSize };
    LayBeside( one->ours + one->lead, oldSize, kept[i].text, size, kept[i].back );
    Measure( one->ours + one->lead, oldSize, &kept[i].is );
    return &kept[i].is;
}
