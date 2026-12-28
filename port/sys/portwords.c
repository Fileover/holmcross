// portwords.c -- the port's own words in the player's language: its menus, its maps, its messages (port/include/portwords.h)
//
// They follow the disc. With a European one that is played alone they are in its language, with one beside the American disc in that of the setting "Language", and with
// the American disc alone they are English, as they are in the source: then this gives back what it gets. Before the disc is known, when a box has to say why the game cannot
// start, it is the system's language, if we have that one.
//
// What there is comes from port/words/ by way of port/tools/words.c: the English words in order, and for each language two tables beside them, one with the letters of the game's
// font and one in UTF-8, for the boxes of the system.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "port.h"
#include "portwords.h"
#include "translation.h"

#define MOST_PARTS      6                       // that an English text is filled in with
#define KEPT            6
#define ROOM            1024

// build/port/portwords.c
extern const int                portWordCount;
extern const char *const        portWordKeys[];
extern const char *const *const portWordLetters[], *const *const portWordTexts[];   // of each language but English, beside the keys; NULL: that language lacks it

static const char *const names[WORDS_LANGUAGES] = { "english", "french", "german", "italian", "spanish" };
static const char *const codes[WORDS_LANGUAGES] = { "en", "fr", "de", "it", "es" };

static int  chosen = -1, forced = -1;           // of the languages above; -1: not known yet
static char kept[KEPT][ROOM];
static int  nextKept;

void PortWords_Choose( int language )
{
    chosen = forced >= 0 ? forced : language;
}

int PortWords_Force( const char *name )
{
    int i;

    for ( i = 0; i < WORDS_LANGUAGES; i++ ) {
        if ( !strcmp( name, names[i] ) ) {
            chosen = forced = i;
            return 1;
        }
    }
    return 0;
}

static int KeyOf( const char *english )
{
    int low = 0, high = portWordCount;

    while ( low < high ) {
        int middle = ( low + high ) / 2, is = strcmp( english, portWordKeys[middle] );

        if ( !is ) {
            return middle;
        }
        if ( is < 0 ) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return -1;
}

/* ===== Letters ===== */

// The American font has no accents. It is asked for them only by --own-language, for who corrects a translation and has no other disc: then the letters go without.
static const char *Plain( const char *text )
{
    static const char   without[] = "CueaaaaceeeiiiAAEaAooouuyOUo$OxfaiounNao?R-__!<>" "_____AAA________" "______aA________" "dDEEEiIII_____I_"
                                    "OsOOoOu__UUUyY-'" "-+_____,o\"______";
    char                *to = kept[nextKept], *at;
    int                 length = strlen( text );

    if ( translationOn ) {
        return text;
    }
    nextKept = ( nextKept + 1 ) % KEPT;
    length = length < ROOM - 1 ? length : ROOM - 1;
    memcpy( to, text, length );
    to[length] = 0;
    for ( at = to; *at; at++ ) {
        *at = (unsigned char)*at < 0x80 ? *at : without[(unsigned char)*at - 0x80];
    }
    return to;
}

const char *PortWord( const char *english )
{
    int         key = chosen > 0 && *english ? KeyOf( english ) : -1;
    const char  *other = key >= 0 ? portWordLetters[chosen - 1][key] : NULL;

    return other ? forced >= 0 ? Plain( other ) : other : english;
}

const char *PortWord_As( const char *english, const char *key )
{
    const char *is = PortWord( key );

    return is == key ? english : is;
}

int PortWords_LineOf( const char *text, int letters )
{
    int length = strlen( text );

    if ( length > letters ) {
        for ( length = letters; length > 0 && ( text[length] != ' ' || ( chosen > 0 && ( strchr( "?!:;\xAF", text[length + 1] ) || (unsigned char)text[length - 1] == 0xAE ) ) ); length-- ) {
        }
        length = length ? length : letters;
    }
    return length;
}

void PortWords_Help( const char *const help[2], char to[2][64] )
{
    char        english[160];
    const char  *is;
    int         length;

    snprintf( english, sizeof( english ), "%s%s%s", help[0], *help[1] ? " " : "", help[1] );
    is = PortWord( english );
    if ( is == english ) {
        snprintf( to[0], sizeof( to[0] ), "%s", help[0] );
        snprintf( to[1], sizeof( to[1] ), "%s", help[1] );
        return;
    }
    length = PortWords_LineOf( is, WORDS_HELP_LETTERS );
    if ( memchr( is, '#', length ) ) {          // a button's picture, which is as wide as a few letters
        length = PortWords_LineOf( is, WORDS_HELP_LETTERS - WORDS_SYMBOL_LETTERS + 1 );
    }
    snprintf( to[0], sizeof( to[0] ), "%.*s", length, is );
    is += length;
    snprintf( to[1], sizeof( to[1] ), "%s", is + ( *is == ' ' ) );
}

void PortWords_Date( char *to, int size, long long at, dateWay_t way )
{
    static const char *const    ways[WORDS_LANGUAGES][2] = {
        { "%d %b %H:%M", "%d %b %Y" }, { "%d/%m %H:%M", "%d/%m/%Y" }, { "%d.%m. %H:%M", "%d.%m.%Y" }, { "%d/%m %H:%M", "%d/%m/%Y" }, { "%d/%m %H:%M", "%d/%m/%Y" }
    };
    time_t                      seconds = at;

    strftime( to, size, ways[chosen < 0 ? 0 : chosen][way], localtime( &seconds ) );
}

/* ===== Texts that are filled in already ===== */

typedef struct { const char *at; int size; } part_t;

// The end of what stands for a value in a printf's format, from the '%' on.
static const char *AfterValue( const char *format )
{
    for ( format++; *format && !strchr( "dsuxXc%", *format ); format++ ) {
    }
    return *format ? format + 1 : format;
}

// Whether a text is this format, filled in: how many letters of the format itself are in it, 0 when it is not. parts: what it was filled with.
static int Fits( const char *format, const char *text, part_t *parts )
{
    int count = 0, score = 0;

    while ( *format ) {
        const char  *end = strchr( format, '%' );
        int         size = end ? end - format : (int)strlen( format );

        if ( strncmp( text, format, size ) ) {
            return 0;
        }
        score += size;
        text += size;
        format += size;
        if ( *format ) {
            const char *next = AfterValue( format ), *stop = strchr( next, '%' ), *found = text;

            if ( count == MOST_PARTS ) {
                return 0;
            }
            if ( next[-1] == 'd' ) {            // a number
                found += *found == '-';
                found += strspn( found, "0123456789" );
            } else if ( !*next ) {
                found += strlen( found );
            } else {                            // up to where the format goes on
                int more = stop ? stop - next : (int)strlen( next );

                for ( ; *found && strncmp( found, next, more ); found++ ) {
                }
            }
            if ( found == text && next[-1] == 'd' ) {
                return 0;
            }
            parts[count++] = (part_t){ text, found - text };
            text = found;
            format = next;
        }
    }
    return *text ? 0 : score;
}

// english: a text of ours, maybe filled in, or somebody else's. Whether there was a translation; without one it goes over as it is.
static int Translate( const char *english, const char *const *in, char *to, int size, int depth )
{
    int         key = KeyOf( english ), best = 0, bestKey = 0, count = 0, i;
    part_t      parts[MOST_PARTS], now[MOST_PARTS];
    const char  *format;
    char        part[ROOM / 2];

    if ( key >= 0 && in[key] ) {
        snprintf( to, size, "%s", in[key] );
        return 1;
    }
    for ( i = 0; key < 0 && i < portWordCount; i++ ) {
        int score = in[i] && strchr( portWordKeys[i], '%' ) ? Fits( portWordKeys[i], english, now ) : 0;

        if ( score > best ) {
            best = score;
            memcpy( parts, now, sizeof( parts ) );
            bestKey = i;
        }
    }
    if ( best < 4 || depth > 1 ) {
        snprintf( to, size, "%s", english );
        return 0;
    }
    for ( format = in[bestKey]; *format && size > 1; ) {
        if ( *format != '%' ) {
            *to++ = *format++;
            size--;
            continue;
        }
        format = AfterValue( format );
        snprintf( part, sizeof( part ), "%.*s", parts[count].size, parts[count].at );
        Translate( part, in, to, size, depth + 1 );
        count++;
        size -= strlen( to );
        to += strlen( to );
    }
    *to = 0;
    return 1;
}

const char *PortWords_Of( const char *text )
{
    char *to = kept[nextKept];

    if ( chosen <= 0 || !*text ) {
        return text;
    }
    nextKept = ( nextKept + 1 ) % KEPT;
    Translate( text, portWordLetters[chosen - 1], to, ROOM, 0 );
    return forced >= 0 ? Plain( to ) : to;
}

/* ===== Boxes of the system ===== */

static int OfSystem( void )
{
    char    is[32] = "";
    int     i;

    Window_Language( is, sizeof( is ) );
    for ( i = 0; i < WORDS_LANGUAGES; i++ ) {
        if ( !strncmp( is, codes[i], 2 ) && ( !is[2] || strchr( "_-.@", is[2] ) ) ) {
            return i;
        }
    }
    return WORDS_ENGLISH;
}

// One paragraph: a text of its own, or else each of its lines is one (a sentence of ours, and below it a file's name or a reason).
static void Paragraph( char *text, const char *const *in, char *to, int size )
{
    char *line, *next;

    if ( Translate( text, in, to, size, 0 ) ) {
        return;
    }
    for ( line = text; line && size > 1; line = next ) {
        next = strchr( line, '\n' );
        if ( next ) {
            *next++ = 0;
        }
        Translate( line, in, to, size, 0 );
        size -= strlen( to );
        to += strlen( to );
        if ( next && size > 1 ) {
            *to++ = '\n';
            *to = 0;
            size--;
        }
    }
}

void PortWords_ForBox( const char *text, char *to, int size )
{
    static char part[ROOM * 4];
    int         in = chosen >= 0 ? chosen : OfSystem();

    while ( *text && size > 1 ) {
        const char  *end = strstr( text, "\n\n" );
        int         length = end ? end - text : (int)strlen( text );

        snprintf( part, sizeof( part ), "%.*s", length, text );
        if ( in == WORDS_ENGLISH ) {
            snprintf( to, size, "%s", part );
        } else {
            Paragraph( part, portWordTexts[in - 1], to, size );
        }
        size -= strlen( to );
        to += strlen( to );
        text += length;
        if ( end ) {
            snprintf( to, size, "\n\n" );
            size -= strlen( to );
            to += strlen( to );
            text += 2;
        }
    }
    *to = 0;
}
