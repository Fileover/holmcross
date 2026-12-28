// words.c -- Setup's words in other languages (words.h). port/tools/words.c has made the tables of port/words/setup-*.txt: the English ones in order, and one beside it for each language
#include <stdlib.h>
#include <string.h>
#include "system.h"
#include "words.h"

extern const int                portWordCount;
extern const char *const        portWordKeys[];
extern const char *const *const portWordTexts[];                // for each language but English; NULL in it: that language lacks it

static const char *const names[] = { "french", "german", "italian", "spanish" };       // in the order of the files in make-setup.sh
static const char *const codes[] = { "fr", "de", "it", "es" };

static const char *const *texts;                                // NULL: English

int Words_Choose( const char *name )
{
    char        code[3] = "";
    unsigned    i;

    texts = NULL;
    if ( name && !strcmp( name, "english" ) ) {
        return 1;
    }
    if ( !name ) {
        System_Language( code );
    }
    for ( i = 0; i < sizeof( names ) / sizeof( names[0] ); i++ ) {
        if ( name ? !strcmp( name, names[i] ) : !strcmp( code, codes[i] ) ) {
            texts = portWordTexts[i];
            return 1;
        }
    }
    return !name;
}

static int Compare( const void *key, const void *of )
{
    return strcmp( key, *(const char *const *)of );
}

const char *Word( const char *english )
{
    const char *const *found = texts && english ? bsearch( english, portWordKeys, portWordCount, sizeof( portWordKeys[0] ), Compare ) : NULL;

    return found && texts[found - portWordKeys] ? texts[found - portWordKeys] : english;
}
