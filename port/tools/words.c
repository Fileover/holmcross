// words.c -- makes C of the port's own words in other languages (port/words/), for modtool.c and wasmtool.c: "words OUT.c FILE..."
//
// The files come in the order of WORDS_FRENCH and so on (port/sys/portwords.h). Each is lines of UTF-8 (port/words/README.md):
//
//     # what is for people        == where the words are        room 19
//     en: the English, as it is in the source
//     fr: the same in the file's language; nothing behind it: it is still missing
//
// In a line \n is a new line and {3} the game's code for its colour 3. What a line is filled in with (%d, %s) and '#', a button's picture, have to be the same and in the same order in
// both, and every letter has to be one of the game's font: else the build stops here and says where. A line that one language lacks is English there, and is counted.
//
// "setupwords OUT.c FILE..." does the same with Setup's words (port/setup/words.c): its window has letters of its own, so every letter is good and there is no table for the font.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symbols.h"
#include "words.h"

#define MOST_WORDS      2000
#define MOST_LANGUAGES  8
#define ROOM            2048

typedef struct { char *key, *is[MOST_LANGUAGES]; } word_t;

static word_t       words[MOST_WORDS];
static int          wordCount;
static const char   *file;
static int          line;
static int          hasFont;

// Which letter of UTF-8 has which code in the font of the European discs: that of the IBM set 850, of those that port/sys/accents.c knows to be there or can make.
static const struct { const char *letter; unsigned char code; } letters[] = {
    { "Ç", 0x80 }, { "ü", 0x81 }, { "é", 0x82 }, { "â", 0x83 }, { "ä", 0x84 }, { "à", 0x85 }, { "ç", 0x87 }, { "ê", 0x88 }, { "ë", 0x89 }, { "è", 0x8A }, { "ï", 0x8B },
    { "î", 0x8C }, { "ì", 0x8D }, { "Ä", 0x8E }, { "É", 0x90 }, { "ô", 0x93 }, { "ö", 0x94 }, { "ò", 0x95 }, { "û", 0x96 }, { "ù", 0x97 }, { "Ö", 0x99 }, { "Ü", 0x9A },
    { "á", 0xA0 }, { "í", 0xA1 }, { "ó", 0xA2 }, { "ú", 0xA3 }, { "ñ", 0xA4 }, { "Ñ", 0xA5 }, { "¿", 0xA8 }, { "¡", 0xAD }, { "«", 0xAE }, { "»", 0xAF },
    { "Á", 0xB5 }, { "Â", 0xB6 }, { "À", 0xB7 }, { "Ê", 0xD2 }, { "Ë", 0xD3 }, { "È", 0xD4 }, { "Í", 0xD6 }, { "Î", 0xD7 }, { "Ï", 0xD8 }, { "Ì", 0xDE },
    { "Ó", 0xE0 }, { "ß", 0xE1 }, { "Ô", 0xE2 }, { "Ò", 0xE3 }, { "Ú", 0xE9 }, { "Û", 0xEA }, { "Ù", 0xEB }
};

#define Wrong( ... )    ( fprintf( stderr, "%s, line %d: ", file, line ), Die( __VA_ARGS__ ) )

// \n and {3}
static char *Plain( const char *from )
{
    char *to = malloc( strlen( from ) + 1 ), *at = to;

    for ( ; *from; from++ ) {
        if ( from[0] == '\\' && from[1] == 'n' ) {
            *at++ = '\n';
            from++;
        } else if ( from[0] == '{' && from[1] >= '0' && from[1] <= '9' && from[2] == '}' ) {
            *at++ = 021;
            *at++ = from[1];
            from += 2;
        } else if ( from[0] == '\\' || from[0] == '{' ) {
            Wrong( "\"%.3s\" is neither a new line nor a colour", from );
        } else {
            *at++ = *from;
        }
    }
    *at = 0;
    return to;
}

// What has to be the same in both: %d and its like, '#' and the codes, one behind the other.
static void SignsOf( const char *text, char *to )
{
    for ( ; *text; text++ ) {
        if ( *text == '%' ) {
            int size = strcspn( text + 1, "dsuxXcf%" ) + 2;

            memcpy( to, text, size );
            to += size;
            text += size - 1;
        } else if ( *text == '#' ) {
            *to++ = *text;
        } else if ( *text == 021 ) {
            *to++ = *text++;
            *to++ = *text;
        }
    }
    *to = 0;
}

static int CodeOf( const char **at )
{
    unsigned i;

    if ( (unsigned char)**at < 0x80 ) {
        return (unsigned char)*( *at )++;
    }
    for ( i = 0; i < sizeof( letters ) / sizeof( *letters ); i++ ) {
        int size = strlen( letters[i].letter );

        if ( !strncmp( *at, letters[i].letter, size ) ) {
            *at += size;
            return letters[i].code;
        }
    }
    Wrong( "the game's font has no letter for \"%.4s\"; port/tools/words.c has those that there are", *at );
}

static void Check( const char *key, const char *is )
{
    char        one[ROOM], other[ROOM];
    const char  *at;

    if ( strlen( key ) >= ROOM || strlen( is ) >= ROOM ) {
        Wrong( "too long" );
    }
    SignsOf( key, one );
    SignsOf( is, other );
    if ( strcmp( one, other ) ) {
        Wrong( "the English is filled in with \"%s\" and this with \"%s\": it has to be the same, in the same order", one, other );
    }
    for ( at = is; hasFont && *at; ) {
        CodeOf( &at );
    }
}

static word_t *WordOf( const char *key )
{
    int i;

    for ( i = 0; i < wordCount && strcmp( words[i].key, key ); i++ ) {
    }
    if ( i == MOST_WORDS ) {
        Wrong( "more than %d words", MOST_WORDS );
    }
    if ( i == wordCount ) {
        words[wordCount++].key = strdup( key );
    }
    return &words[i];
}

static void Read( const char *path, int language )
{
    char    *text = ReadFile( path, NULL ), *at, *next, *key = NULL;

    file = path;
    line = 0;
    if ( !strncmp( text, "\xEF\xBB\xBF", 3 ) ) {        // some editors put it there
        text += 3;
    }
    for ( at = text; *at; at = next ) {
        size_t size = strcspn( at, "\n" );

        next = at + size + ( at[size] != 0 );
        for ( at[size] = 0; size && ( at[size - 1] == '\r' || at[size - 1] == ' ' ); at[--size] = 0 ) {
        }
        line++;
        if ( !*at || *at == '#' || !strncmp( at, "== ", 3 ) || !strncmp( at, "room ", 5 ) ) {
            continue;
        }
        if ( size < 3 || at[2] != ':' ) {
            Wrong( "a line begins with \"en: \", with the two letters of this language, with \"== \", \"room \" or \"#\"" );
        }
        if ( !strncmp( at, "en: ", 4 ) ) {
            if ( key ) {
                Wrong( "the English before it has no translation" );
            }
            key = Plain( at + 4 );
        } else {
            word_t *word;

            if ( !key ) {
                Wrong( "the English has to stand before it" );
            }
            word = WordOf( key );
            if ( word->is[language] ) {
                Wrong( "the same English a second time: \"%s\"", key );
            }
            word->is[language] = Plain( size > 3 ? at + 4 : "" );
            Check( key, word->is[language] );
            key = NULL;
        }
    }
}

static int CompareWords( const void *a, const void *b )
{
    return strcmp( ( (const word_t *)a )->key, ( (const word_t *)b )->key );
}

// inFont: with the font's codes, else as it is in the file.
static void Write( FILE *to, const char *text, int inFont )
{
    fputc( '"', to );
    while ( *text ) {
        int c = inFont ? CodeOf( &text ) : (unsigned char)*text++;

        if ( c < 32 || c >= 0x7F || c == '"' || c == '\\' || c == '?' ) {      // "??=" would be another letter to an old compiler
            fprintf( to, "\\%03o", c );
        } else {
            fputc( c, to );
        }
    }
    fputc( '"', to );
}

void WriteWords( const char *path, int count, char **files, int isForGame )
{
    FILE    *to;
    int     i, k, inFont;

    hasFont = isForGame;
    if ( count > MOST_LANGUAGES ) {
        Die( "more than %d languages", MOST_LANGUAGES );
    }
    for ( i = 0; i < count; i++ ) {
        Read( files[i], i );
    }
    qsort( words, wordCount, sizeof( *words ), CompareWords );
    to = fopen( path, "w" );
    if ( !to ) {
        Die( "%s cannot be written", path );
    }
    fprintf( to, "// Written by port/tools/words.c from port/words/: the port's own words, for port/%swords.c\n#include <stddef.h>\n\n"
             "const int portWordCount = %d;\nconst char *const portWordKeys[] = {\n", hasFont ? "sys/port" : "setup/", wordCount );
    for ( i = 0; i < wordCount; i++ ) {
        Write( to, words[i].key, 0 );
        fprintf( to, ",\n" );
    }
    fprintf( to, "NULL };\n" );
    for ( inFont = 0; inFont <= hasFont; inFont++ ) {
        for ( k = 0; k < count; k++ ) {
            int missing = 0;

            fprintf( to, "static const char *const %s%d[] = {\n", inFont ? "letters" : "texts", k );
            for ( i = 0; i < wordCount; i++ ) {
                if ( words[i].is[k] && *words[i].is[k] ) {
                    Write( to, words[i].is[k], inFont );
                } else {
                    fprintf( to, "NULL" );
                    missing++;
                }
                fprintf( to, ",\n" );
            }
            fprintf( to, "NULL };\n" );
            if ( missing && !inFont ) {
                printf( "%s: %d of %d words are missing and stay English\n", files[k], missing, wordCount );
            }
        }
        fprintf( to, "const char *const *const %s[] = {", inFont ? "portWordLetters" : "portWordTexts" );
        for ( k = 0; k < count; k++ ) {
            fprintf( to, " %s%d,", inFont ? "letters" : "texts", k );
        }
        fprintf( to, " NULL };\n" );
    }
    if ( fclose( to ) ) {
        Die( "%s cannot be written", path );
    }
}
