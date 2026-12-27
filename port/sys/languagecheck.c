// languagecheck.c -- --check-language[=FILE]: how well the texts of a European disc fit beside the American ones, in counts (language.c)
//
// Of the five European releases only the English one has been here. Whoever has another can run this and send what it prints: for that there is nothing in it but
// counts, codes, numbers of maps and names that we have given to tables. No word of either disc may ever be printed here, and no path either.
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "port.h"
#include "language.h"
#include "modimage.h"
#include "mods.h"
#include "../include/state.h"

#define MAPS            128
#define FIRST_LETTER    0x20

static char otherPath[PATH_MAX];                // "": it is looked for
static int  isOn;
STATE_OUT( "of the command line", otherPath, isOn );

int LanguageCheck_Choose( const char *path )
{
    if ( strlen( path ) >= sizeof( otherPath ) ) {
        return 0;
    }
    strcpy( otherPath, path );
    isOn = 1;
    return 1;
}

int LanguageCheck_On( void )
{
    return isOn;
}

/* ===== Which disc ===== */

static int FindIn( const char *folder, char *to )
{
    int i, found = 0;

    for ( i = 0; i < LANGUAGE_RELEASES && !found; i++ ) {
        found = ModImage_FindIn( folder, languageReleases[i].boot, to );
    }
    return found;
}

// Beside the American one, where the port looks for that one, and in the folder of the mods. By what a disc says itself, whatever its name.
static int FindOther( const char *american, char *to )
{
    char    folder[PATH_MAX];
    int     i, end = 0;

    for ( i = 0; american[i]; i++ ) {
        end = american[i] == '/' || american[i] == '\\' ? i : end;
    }
    snprintf( folder, sizeof( folder ), "%.*s", end ? end : 1, end ? american : *american == '/' ? "/" : "." );
    if ( FindIn( folder, to ) ) {
        return 1;
    }
    for ( i = 0; Package_DiscFolder( i, folder ); i++ ) {
        if ( FindIn( folder, to ) ) {
            return 1;
        }
    }
    return *Mods_Folder() && FindIn( Mods_Folder(), to );
}

/* ===== Damage ===== */

#define AT_ONCE         32                      // sectors
#define FORM_AT         18                      // in a raw sector, a byte...
#define FORM_2          0x20                    // ...with this for sound and films, which have no sum
#define SUMMED_FROM     16
#define SUM_AT          2072

static unsigned CheckSum( const unsigned char *data, int size )
{
    static unsigned table[256];
    STATE_OUT( "always the same", table );
    unsigned        sum = 0;
    int             i, k;

    for ( i = table[255] ? 256 : 0; i < 256; i++ ) {
        unsigned value = i;

        for ( k = 0; k < 8; k++ ) {
            value = value >> 1 ^ ( value & 1 ? 0xD8018001 : 0 );
        }
        table[i] = value;
    }
    while ( size-- ) {
        sum = sum >> 8 ^ table[( sum ^ *data++ ) & 255];
    }
    return sum;
}

// How many sectors of a file do not have the sum that is written in them. An .iso has no sums: none.
static int CountDamaged( otherDisc_t *disc, const char *name )
{
    unsigned char   *raw = malloc( AT_ONCE * RAW_SECTOR_BYTES );
    int             file, size, sector, count, bad = 0, i;

    if ( raw && disc->find( disc, name, &file, &size ) && disc->readRaw( disc, file, 0, raw, 1 ) ) {
        size = ( size + SECTOR_BYTES - 1u ) / SECTOR_BYTES;
        for ( sector = 0; sector < size; sector += count ) {
            count = size - sector < AT_ONCE ? size - sector : AT_ONCE;
            if ( !disc->readRaw( disc, file, sector, raw, count ) ) {
                bad += size - sector;
                break;
            }
            for ( i = 0; i < count; i++ ) {
                const unsigned char *at = raw + i * RAW_SECTOR_BYTES, *sum = at + SUM_AT;

                bad += !( at[FORM_AT] & FORM_2 ) && CheckSum( at + SUMMED_FROM, SUM_AT - SUMMED_FROM ) != ( sum[0] | sum[1] << 8 | sum[2] << 16 | (unsigned)sum[3] << 24 );
            }
        }
    }
    free( raw );
    return bad;
}

/* ===== The texts ===== */

typedef struct {
    int texts, others, paired, same, longer, most;
} counts_t;

static unsigned letters[256], ourCodes[FIRST_LETTER], theirCodes[FIRST_LETTER];
STATE_OUT( "used by a run that then ends", letters, ourCodes, theirCodes );

static void CountText( const languageText_t *of, counts_t *to )
{
    int i, more;

    to->texts++;
    if ( !of->text ) {
        return;
    }
    more = of->textSize - of->size;
    to->paired++;
    to->same += !more && !memcmp( of->ours, of->text, of->size );
    to->longer += more > 0;
    to->most = more > to->most ? more : to->most;
    for ( i = of->lead; i < of->textSize; i++ ) {
        letters[of->text[i]]++;
    }
    for ( i = of->lead; i < of->size; i++ ) {
        ourCodes[of->ours[i] % FIRST_LETTER] += of->ours[i] < FIRST_LETTER;
    }
}

static void AddCounts( counts_t *to, const counts_t *of )
{
    to->texts += of->texts;
    to->others += of->others;
    to->paired += of->paired;
    to->same += of->same;
    to->longer += of->longer;
    to->most = of->most > to->most ? of->most : to->most;
}

static void PrintTables( const language_t *of )
{
    const languageList_t    *all = Language_Program( of );
    counts_t                sum = { 0 };
    int                     i, k, several = 0, missing = 0;

    printf( "\nTexts in the tables of WILDARMS.EXE, and in two of UT0.OVR (defaultSpellNames, defaultCharNames). \"longer\": than the American one,\n"
            "\"most\": by so many letters.\n\n"
            "  %-20s %6s %6s %6s %6s %6s %6s\n", "table", "here", "there", "paired", "same", "longer", "most" );
    for ( i = 0; i < LANGUAGE_TABLES; i++ ) {
        counts_t    counts = { 0 };
        const char  *note = "";
        int         leads = 0;

        for ( k = 0; k < all->count; k++ ) {
            if ( all->texts[k].table == i ) {
                CountText( &all->texts[k], &counts );
                leads += all->texts[k].text && memcmp( all->texts[k].ours, all->texts[k].text, all->texts[k].lead );
            }
        }
        counts.others = counts.paired;
        if ( !Language_HasTable( of, i ) ) {
            note = "  NOT FOUND on the other disc";
            missing++;
        }
        printf( "  %-20s %6d %6d %6d %6d %6d %6d%s", languageTables[i].name, counts.texts, counts.others, counts.paired, counts.same, counts.longer, counts.most, note );
        if ( leads ) {
            printf( "  (%d have other numbers before the letters: is it the same table?)", leads );
        }
        printf( "\n" );
        AddCounts( &sum, &counts );
    }
    printf( "  %-20s %6d %6d %6d %6d %6d %6d\n", "all", sum.texts, sum.others, sum.paired, sum.same, sum.longer, sum.most );
    for ( k = 1; k < all->count; k++ ) {
        const languageText_t *one = &all->texts[k - 1], *other = &all->texts[k];

        several += one->at == other->at && one->text && other->text && ( one->textSize != other->textSize || memcmp( one->text, other->text, one->textSize ) );
    }
    if ( several ) {
        printf( "  %d times two places of a table lead to one text here, and to two there.\n", several );
    }
    if ( missing ) {
        printf( "  %d tables were not found: their texts would stay English.\n", missing );
    }
}

static int IsHalf( int letter )                 // what the American program takes for the first of two bytes of one letter
{
    return ( letter >= 0x81 && letter <= 0x9F ) || ( letter >= 0xE0 && letter <= 0xFC );
}

static void PrintMaps( language_t *of )
{
    counts_t    sum = { 0 };
    int         i, k, maps = 0, byOrder = 0, lined = 0, none = 0, left = 0, plain = 0, commands[2] = { 0 }, added = 0, removed = 0, changed = 0, lost[2] = { 0 }, halves = 0;
    unsigned    from = Clock_Microseconds(), most = 0;
    int         mostMap = 0;

    printf( "\nTexts in the scripts of the maps. \"order\": paired as the first with the first and so on; \"lined\": only by lining up the commands around them;\n"
            "\"none\": without a partner, so they would stay English; \"left\": texts of the other disc that stand for none. Then the commands of the scripts but for\n"
            "the texts: how many here and there, how many are more, are gone or have other numbers.\n\n"
            "  %-5s%6s%6s%6s%6s%6s%6s%6s%7s%6s  %7s%7s%6s%6s%6s\n", "map", "here", "there", "order", "lined", "none", "left", "same", "longer", "most", "here", "there", "more",
            "gone", "other" );
    for ( i = 0; i < MAPS; i++ ) {
        unsigned            began = Clock_Microseconds();
        const languageMap_t *map = Language_Map( of, i );
        counts_t            counts = { 0 };

        if ( Clock_Microseconds() - began > most ) {
            most = Clock_Microseconds() - began;
            mostMap = i;
        }
        if ( !map->isThere ) {
            if ( i != 25 ) {                    // the one number that no disc has a map of
                printf( "  %03d  NOT FOUND on one of the discs\n", i );
            }
            continue;
        }
        for ( k = 0; k < map->list.count; k++ ) {
            const languageText_t *text = &map->list.texts[k];

            CountText( text, &counts );
            halves += text->text && text->textSize && IsHalf( text->text[text->textSize - 1] );
        }
        counts.others = map->others;
        printf( "  %03d  %6d%6d%6d%6d%6d%6d%6d%7d%6d  %7d%7d%6d%6d%6d", i, counts.texts, map->others, map->isByOrder ? map->paired : 0, map->isByOrder ? 0 : map->paired,
                counts.texts - map->paired, map->othersLeft, counts.same, counts.longer, counts.most, map->commands[0], map->commands[1], map->added, map->removed, map->changed );
        if ( map->isTooFar ) {
            printf( "  too different to be lined up" );
        }
        if ( map->lost[0] || map->lost[1] ) {
            printf( "  %d and %d places that a script goes to have no command", map->lost[0], map->lost[1] );
        }
        printf( "\n" );
        maps++;
        plain += map->isByOrder && !map->added && !map->removed && !map->changed;
        byOrder += map->isByOrder ? map->paired : 0;
        lined += map->isByOrder ? 0 : map->paired;
        none += counts.texts - map->paired;
        left += map->othersLeft;
        added += map->added;
        removed += map->removed;
        changed += map->changed;
        for ( k = 0; k < 2; k++ ) {
            commands[k] += map->commands[k];
            lost[k] += map->lost[k];
        }
        AddCounts( &sum, &counts );
    }
    printf( "  all  %6d%6d%6d%6d%6d%6d%6d%7d%6d  %7d%7d%6d%6d%6d\n\n", sum.texts, sum.others, byOrder, lined, none, left, sum.same, sum.longer, sum.most, commands[0], commands[1], added,
            removed, changed );
    printf( "  %d maps. In %d all texts are paired by their order and no command differs.\n", maps, plain );
    if ( lost[0] || lost[1] ) {
        printf( "  Scripts lead to %d places here and %d there where no command is: what follows there was not read.\n", lost[0], lost[1] );
    }
    printf( "  %d texts of the other disc end with a letter that the American program would take for half of one.\n", halves );
    printf( "  All maps took %u ms, reading them included; map %03d took longest, %.1f ms.\n", ( Clock_Microseconds() - from ) / 1000, mostMap, most / 1000.0 );
}

/* ===== The letters ===== */

static void PrintLetters( const language_t *of )
{
    languageFont_t  ours = Language_Font( of, 0 ), theirs = Language_Font( of, 1 );
    int             i, column = 0, differ = 0, kinds = 0;
    unsigned        all = 0;

    for ( i = 0; i < FIRST_LETTER; i++ ) {
        theirCodes[i] = letters[i];
    }
    printf( "\nThe letters of the paired texts above 7F, each with how often it is there:\n\n" );
    for ( i = 0x80; i < 0x100; i++ ) {
        if ( letters[i] ) {
            printf( "%s %02X:%-6u", column % 10 ? "" : column ? "\n " : " ", i, letters[i] );
            column++;
            all += letters[i];
        }
    }
    if ( column ) {
        printf( "\n\n  Different ones: %d. Times in all: %u.\n", column, all );
    } else {
        printf( "  none.\n" );
    }
    printf( "\nCodes below 20, here and there:\n\n " );
    for ( i = 1, column = 0; i < FIRST_LETTER; i++ ) {
        if ( ourCodes[i] || theirCodes[i] ) {
            printf( "%s %02X:%u/%u%s", column && column % 8 == 0 ? "\n " : "", i, ourCodes[i], theirCodes[i], ourCodes[i] ? " " : "(new) " );
            column++;
        }
    }
    printf( "\n\nThe font: " );
    if ( !ours.letters || !theirs.letters ) {
        printf( "NOT FOUND on %s.\n", ours.letters ? "the other disc" : "the American disc" );
        return;
    }
    for ( i = 1; i < 95; i++ ) {
        differ += memcmp( ours.letters + i * LANGUAGE_LETTER_BYTES, theirs.letters + i * LANGUAGE_LETTER_BYTES, LANGUAGE_LETTER_BYTES ) != 0;
    }
    printf( "at %08X, with letters from 20 to %02X; the American one at %08X, from 20 to %02X. Of the 94 letters from 21 to 7E %d look different.\n", theirs.at,
            FIRST_LETTER + theirs.count - 1, ours.at, FIRST_LETTER + ours.count - 1, differ );
    for ( i = FIRST_LETTER + 1; i < 0x100; i++ ) {
        static const unsigned char  empty[LANGUAGE_LETTER_BYTES];
        STATE_OUT( "always the same", empty );
        const unsigned char         *letter = theirs.letters + ( i - FIRST_LETTER ) * LANGUAGE_LETTER_BYTES;

        if ( letters[i] && ( i - FIRST_LETTER >= theirs.count || !memcmp( letter, empty, sizeof( empty ) ) ) ) {
            printf( kinds++ ? " %02X:%u" : "Letters that the texts have and the font has not: %02X:%u", i, letters[i] );
        }
    }
    printf( kinds ? "\n" : "It has every letter that the texts have.\n" );
}

/* ===== The files with pictures ===== */

static const struct {
    const char  *name;
    unsigned    address;                        // where it stands on the console: then it begins with the addresses of its parts
    int         block, from;                    // or it has blocks of so many bytes, of which those from here on count
} pictures[] = {
    { "SYS/SY0.BIN", 0x80164000 }, { "SYS/SY1.BIN", 0x80164000 }, { "SYS/PC0.BIN", 0x8013F000 }, { "SYS/PC1.BIN", 0x8013F000 },
    { "SYS/UT0.BIN", 0x801A8000 }, { "SYS/UT1.BIN", 0x801A8000 }, { "SYS/UT2.BIN", 0x801A8000 }, { "SYS/OP0.BIN" },
    { "SYS/CH_R.BIN" }, { "SYS/CH_T.BIN" }, { "SYS/CH_Z.BIN" }, { "SYS/CH_S.BIN" }, { "SYS/CH_H.BIN" },
    { "BIN/CDPL00.BIN", 0x801A3000 }, { "BIN/CDPL01.BIN", 0x801A3000 }, { "BIN/CDFLR.BIN" }, { "BIN/CDEN.BIN", 0, 0x47800 }, { "BIN/CDSTG.BIN", 0, 0x91000, 0x15100 },
};      // of a map: behind its texts, and behind the table of its pictures, whose end is what the makers' memory held

typedef struct { unsigned char *bytes; int size; } whole_t;

static whole_t ReadWhole( otherDisc_t *disc, const char *name )
{
    whole_t to = { NULL, 0 };
    int     file;

    if ( disc->find( disc, name, &file, &to.size ) && to.size > 0 && to.size < 0x1000000 && ( to.bytes = malloc( to.size ) )
         && !disc->read( disc, file, 0, to.bytes, to.size ) ) {
        free( to.bytes );
        to.bytes = NULL;
    }
    return to;
}

static unsigned Address( const whole_t *of, int number )
{
    const unsigned char *at = of->bytes + number * 4;

    return number * 4 + 4 <= of->size ? at[0] | at[1] << 8 | at[2] << 16 | (unsigned)at[3] << 24 : 0;
}

// One part: from its address up to the next higher one.
static whole_t Part( const whole_t *of, unsigned address, int number )
{
    unsigned    from = Address( of, number ) - address, end = of->size, first = Address( of, 0 ) - address;
    int         i;

    if ( from >= (unsigned)of->size ) {
        return (whole_t){ NULL, 0 };
    }
    for ( i = 0; i < (int)( first / 4 ) && i * 4 < of->size; i++ ) {
        unsigned other = Address( of, i ) - address;

        end = other > from && other < end ? other : end;
    }
    return (whole_t){ of->bytes + from, end - from };
}

static void PrintParts( const whole_t *ours, const whole_t *theirs, unsigned address )
{
    int count = Address( ours, 0 ) - address < 0x400 ? ( Address( ours, 0 ) - address ) / 4 : 0, i, parts = 0;

    printf( " parts" );
    for ( i = 0; i < count; i++ ) {
        whole_t one = Part( ours, address, i ), other = Part( theirs, address, i );

        parts += one.bytes != NULL;
        if ( one.size != other.size || ( one.bytes && memcmp( one.bytes, other.bytes, one.size ) ) ) {
            printf( " %d", i );
        }
    }
    printf( " differ, of %d\n", parts );
}

static void PrintBlocks( otherDisc_t *disc[2], const char *name, int block, int from )
{
    unsigned char   *bytes = malloc( block * 2 );
    int             file[2], size[2], i, differ = 0;

    if ( !bytes || !disc[0]->find( disc[0], name, &file[0], &size[0] ) || !disc[1]->find( disc[1], name, &file[1], &size[1] ) ) {
        printf( " NOT FOUND\n" );
    } else {
        size[0] = ( size[0] < size[1] ? size[0] : size[1] ) / block;
        for ( i = 0; i < size[0]; i++ ) {
            differ += !disc[0]->read( disc[0], file[0], i * block + from, bytes, block - from ) || !disc[1]->read( disc[1], file[1], i * block + from, bytes + block, block - from )
                      || memcmp( bytes, bytes + block, block - from );
        }
        if ( differ ) {
            printf( " %d of its %d blocks differ\n", differ, size[0] );
        } else {
            printf( " the same\n" );
        }
    }
    free( bytes );
}

static void PrintPictures( otherDisc_t *disc[2] )
{
    int i, bad;

    printf( "\nThe files with pictures (films, and pictures within programs, were not compared; a block of CDSTG.BIN is a map):\n\n" );
    for ( i = 0; i < (int)( sizeof( pictures ) / sizeof( *pictures ) ); i++ ) {
        printf( "  %-15s", pictures[i].name );
        bad = CountDamaged( disc[1], pictures[i].name );
        if ( bad ) {
            printf( " %d damaged sectors;", bad );
        }
        if ( pictures[i].block ) {
            PrintBlocks( disc, pictures[i].name, pictures[i].block, pictures[i].from );
        } else {
            whole_t ours = ReadWhole( disc[0], pictures[i].name ), theirs = ReadWhole( disc[1], pictures[i].name );

            if ( !ours.bytes || !theirs.bytes ) {
                printf( " NOT FOUND\n" );
            } else if ( ours.size == theirs.size && !memcmp( ours.bytes, theirs.bytes, ours.size ) ) {
                printf( " the same\n" );
            } else if ( pictures[i].address ) {
                PrintParts( &ours, &theirs, pictures[i].address );
            } else {
                printf( " differs\n" );
            }
            free( ours.bytes );
            free( theirs.bytes );
        }
    }
}

/* ===== All of it ===== */

static int Refuse( const char *why )
{
    printf( "This disc cannot be used for its language: %s.\n", why );
    return 1;
}

static otherDisc_t *OpenDisc( const char *path, char *why, int size )
{
    otherDisc_t *disc = OtherImage_Open( path, why, size );
    size_t      length = strlen( path );
    int         isZip = length > 4 && !strcasecmp( path + length - 4, ".zip" );
    unsigned    there, wanted;

    if ( disc ? OtherImage_IsPacked( disc ) : isZip ) {
        snprintf( why, size, "the image is packed in a .zip: unpack it first" );
    } else if ( disc && !OtherImage_IsWhole( disc, &there, &wanted ) ) {
        snprintf( why, size, "the image is not complete: %u of %u MB. Is it still being copied?", there, wanted );
    } else {
        return disc;                            // or NULL, with the reason
    }
    if ( disc ) {
        OtherImage_Close( disc );
    }
    return NULL;
}

int LanguageCheck_Run( const char *american )
{
    static const char *const    files[] = { "EXE/WILDARMS.EXE", "SYS/UT0.OVR", "BIN/CDSTG.BIN" };
    otherDisc_t                 *disc[2] = { NULL, NULL };
    language_t                  *language = NULL;
    const languageRelease_t     *release;
    char                        why[300];
    int                         i, k, bad, isRight = 1;
    unsigned                    began;

    Clock_Init();
    printf( "This report has only counts, codes, numbers of maps and our own names of tables in it, and no word of the game: it can be sent to anybody.\n\n" );
    if ( !*otherPath && !FindOther( american, otherPath ) ) {
        printf( "No European disc of Wild Arms was found beside the American one or in the folder of the mods. Name its .bin: --check-language=FILE\n" );
        return 1;
    }
    disc[0] = OpenDisc( american, why, sizeof( why ) );
    disc[1] = disc[0] ? OpenDisc( otherPath, why, sizeof( why ) ) : NULL;
    if ( !disc[1] ) {
        isRight = 0;
    }
    for ( i = 0; isRight && i < 2; i++ ) {
        for ( k = 0; isRight && k < 3; k++ ) {
            bad = CountDamaged( disc[i], files[k] );
            if ( bad ) {
                snprintf( why, sizeof( why ), "%s is damaged%s: %d of its sectors do not have the sum that is written in them. Read the disc anew", files[k],
                          i ? "" : " on the American disc", bad );
                isRight = 0;
            }
        }
    }
    began = Clock_Microseconds();
    language = isRight ? Language_Open( disc[0], disc[1], why, sizeof( why ) ) : NULL;
    began = Clock_Microseconds() - began;
    if ( !language ) {
        OtherImage_Close( disc[0] );
        OtherImage_Close( disc[1] );
        return Refuse( why );
    }
    release = Language_Release( language );
    printf( "The other disc is the %s release, %s (it starts %s).\n", release->name, release->serial, release->boot );
    if ( !release->isTried ) {
        printf( "Nobody has had this one here: only the English release has been tried. So these counts are news, and wanted: please send them to who makes the port.\n" );
    }
    PrintTables( language );
    printf( "  Finding and pairing them took %.1f ms, reading included.\n", began / 1000.0 );
    PrintMaps( language );
    PrintLetters( language );
    fflush( stdout );
    PrintPictures( disc );
    printf( "\nNot counted: words that are in no table and no script. The programs of the maps 005, 036, 051 and 057 have some, and so has the code of the game itself.\n"
            "Nothing in the game has changed: this only looks.\n" );
    Language_Close( language );
    OtherImage_Close( disc[0] );
    OtherImage_Close( disc[1] );
    return 0;
}
