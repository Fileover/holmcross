// language.c -- the texts of a European release, each beside the American one that it stands for (language.h)
//
// The tables. In the data of WILDARMS.EXE every table begins behind a word that holds its own address: the mark that the makers' tools left before each object.
// How many addresses stand behind each mark, and how far it is to the next, is the same on every disc, but where one has something more; so the two rows
// of marks are laid beside each other, and a place of ours is found from the mark before it. No address of another disc is written down here.
//
// The maps. Their texts stand within their scripts, so on another disc every place behind a longer one is another. Both maps are read as the game would:
// from each place where a script begins, along every way that it can take. What is found are two rows of commands and texts, in the order in which they lie there.
// They are laid beside each other so that as much as possible agrees, and the texts that come to lie beside each other are a pair. Mostly that is
// the first beside the first, and so on.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "accents.h"
#include "language.h"
#include "../include/mapcommands.h"

const languageRelease_t languageReleases[LANGUAGE_RELEASES] = {
    { "SCES_003.21", "SCES-00321", "English", 1 },
    { "SCES_011.71", "SCES-01171", "French", 0 },
    { "SCES_011.72", "SCES-01172", "German", 0 },
    { "SCES_011.73", "SCES-01173", "Italian", 0 },
    { "SCES_011.74", "SCES-01174", "Spanish", 0 },
};

#define AMERICAN        "SCUS_946.08"

#define PROGRAM_FILE    "EXE/WILDARMS.EXE"
#define PROGRAM_HEAD    0x800
#define PROGRAM_AT      0x80011420u
#define PROGRAM_BYTES   0x10000                 // its first part has every table and the font
#define PROGRAM_MOST    0x18000                 // of the other disc, whose texts may be longer: then all that is behind them stands further on
#define FONT_AT         0x8001F110u
#define COMMON_AT       0x80019B08u

#define OVERLAY_FILE    "SYS/UT0.OVR"
#define OVERLAY_AT      0x801B0000u
#define OVERLAY_BYTES   0x10000                 // at most
#define FIRST_SPELLS    64
#define FIRST_CHARS     4
#define FIRST_LONGEST   24                      // letters: only to know such a name from anything else

#define MAPS_FILE       "BIN/CDSTG.BIN"
#define MAPS            128
#define MAP_BYTES       0x91000
#define MAP_DATA        0x15000                 // of them the program, the tables and the scripts, which stand
#define MAP_AT          0x8014F000u             // here in memory
#define MAP_TABLES      0x40
#define MAP_TABLE_COUNT 18
#define KIND_SCRIPTS    6                       // of these the three with the places where scripts begin
#define RECT_SCRIPTS    7
#define SCRIPTS         8

const languageTable_t languageTables[LANGUAGE_TABLES] = {
    [LANGUAGE_CHARS]            = { "charNames", 0x80011ABC, 4, 0, 17 },
    [LANGUAGE_CLASSES]          = { "classNames", 0x80011B00, 4, 0, 19 },
    [LANGUAGE_CONDITIONS]       = { "conditionNames", 0x80011B4C, 5, 0, 7 },
    [LANGUAGE_MENU_CAPTIONS]    = { "menuCaptions", 0x80011B74, 6 },
    [LANGUAGE_ITEMS]            = { "itemNames", 0x80011C3C, 256, 1 },
    [LANGUAGE_ITEM_HELP]        = { "itemHelp", 0x80012B18, 256 },
    [LANGUAGE_ARMS]             = { "armNames", 0x80015DD0, 8, 1 },
    [LANGUAGE_ARM_HELP]         = { "armHelp", 0x80015E4C, 8 },
    [LANGUAGE_FAST_DRAWS]       = { "fastDrawNames", 0x80015F90, 33, 1 },
    [LANGUAGE_FAST_DRAW_HELP]   = { "help of Fast Draws", 0x800160F4, 32 },
    [LANGUAGE_SPELLS]           = { "spellNames from 64", 0x80016624, 46, 1 },      // the ones before are the player's: LANGUAGE_FIRST_SPELLS
    [LANGUAGE_SPELL_HELP]       = { "spellHelp", 0x80016D18, 64 },
    [LANGUAGE_AUTO_BATTLES]     = { "autoBattleNames", 0x800179EC, 18 },
    [LANGUAGE_AUTO_BATTLE_HELP] = { "autoBattleHelp", 0x80017ACC, 18 },
    [LANGUAGE_SKILLS]           = { "skillNames", 0x80017BC4, 3 },
    [LANGUAGE_OPTIONS]          = { "optionEntries", 0x80017BEC, 10, 3 },
    [LANGUAGE_OPTION_HELP]      = { "optionHelp", 0x80017C7C, 10 },
    [LANGUAGE_ITEM_MENU]        = { "itemMenuEntries", 0x80017D70, 2, 3 },
    [LANGUAGE_OPTION_LABELS]    = { "labels of options", 0x80017D78, 29, 1 },
    [LANGUAGE_ITEM_MENU_HELP]   = { "itemMenuHelp", 0x80017EF4, 2 },
    [LANGUAGE_EQUIP_TEXTS]      = { "equipTexts", 0x80017EFC, 10 },
    [LANGUAGE_NONE_TEXTS]       = { "noneTexts", 0x80017FAC, 2 },
    [LANGUAGE_TOOLS]            = { "toolNames", 0x80017FD0, 12 },
    [LANGUAGE_TOOL_HELP]        = { "toolHelp", 0x80018054, 12 },
    [LANGUAGE_PLACES]           = { "placeNames", 0x80018198, 128 },
    [LANGUAGE_CARD_MESSAGES]    = { "cardMessages", 0x80019128, 20, 1 },
    [LANGUAGE_ICON_EDITOR]      = { "iconEditorTexts", 0x8001945C, 21 },
    [LANGUAGE_WINDOW_EDITOR]    = { "windowEditorTexts", 0x80019528, 10 },
    [LANGUAGE_CARD_TEXTS]       = { "cardTexts", 0x800195B0, 22 },
    [LANGUAGE_CONTROLLER]       = { "controllerTexts", 0x80019A08, 13 },
    [LANGUAGE_RUNNERS]          = { "runnerNames", 0x80019A98, 5, 0, 18 },
    [LANGUAGE_RUNNERS_TITLE]    = { "runnersTitle", 0x80019AF2, 1, 0, 18 },
    [LANGUAGE_BATTLE_MESSAGES]  = { "btlMessages", 0x80019DAC, 70 },                // number 21 is elementNames: nine names of the same length in one
    [LANGUAGE_MONSTERS]         = { "monsterNames", 0x8001A434, 256 },
    [LANGUAGE_BATTLE_CAPTIONS]  = { "btlCmdCaptions", 0x8001B000, 11 },
    [LANGUAGE_ENEMY_SKILLS]     = { "enemySkillNames", 0x8001BB48, 214, 1 },
    [LANGUAGE_FORCES]           = { "forceNames", 0x8001D4E4, 13 },
    [LANGUAGE_FORCE_HELP]       = { "forceHelp", 0x8001D5C0, 14 },
    [LANGUAGE_GUARDIANS]        = { "guardianNames", 0x8001D7F8, 21, 1 },
    [LANGUAGE_FIRST_SPELLS]     = { "defaultSpellNames", 0, FIRST_SPELLS },
    [LANGUAGE_FIRST_CHARS]      = { "defaultCharNames", 0, FIRST_CHARS },
    [LANGUAGE_COMMON_SCRIPTS]   = { "commonScripts", COMMON_AT, 10 },
};

/* ===== Bytes of a disc ===== */

typedef struct {
    unsigned char   *bytes;                     // with a 0 behind them
    unsigned        size, address;              // where they stand on the console
    int             isOther;                    // then a letter is always one byte
} block_t;

static unsigned Half( const block_t *of, unsigned at )
{
    return at + 2 <= of->size ? of->bytes[at] | of->bytes[at + 1] << 8 : 0;
}

static unsigned Word( const block_t *of, unsigned at )
{
    return at + 4 <= of->size ? Half( of, at ) | Half( of, at + 2 ) << 16 : 0;
}

// The place of an address in it; its size when it is none of its addresses.
static unsigned PlaceOf( const block_t *of, unsigned address )
{
    return address >= of->address && address - of->address < of->size ? address - of->address : of->size;
}

static int IsMark( const block_t *of, unsigned at )
{
    return at + 4 <= of->size && Word( of, at ) == of->address + at;
}

static int IsLead( int letter )                 // of two bytes: only the American disc has such
{
    return ( letter >= 0x81 && letter <= 0x9F ) || ( letter >= 0xE0 && letter <= 0xFC );
}

/* ===== The marks ===== */

#define MOST_MARKS      400

typedef struct {
    unsigned    at;
    int         count;                          // addresses behind it
    unsigned    apart;                          // from it to the next; the last one: 0
    int         partner;                        // or -1
} mark_t;

typedef struct {
    mark_t      list[MOST_MARKS];
    int         count;
} marks_t;

static void FindMarks( const block_t *in, marks_t *to )
{
    unsigned at, i;

    for ( at = 0; at + 4 <= in->size && to->count < MOST_MARKS; at += 4 ) {
        if ( IsMark( in, at ) ) {
            mark_t *mark = &to->list[to->count++];

            *mark = (mark_t){ .at = at, .partner = -1 };
            for ( i = at + 4; i + 4 <= in->size && !IsMark( in, i ) && PlaceOf( in, Word( in, i ) ) < in->size; i += 4 ) {
                mark->count++;
            }
            if ( to->count > 1 ) {
                mark[-1].apart = at - mark[-1].at;
            }
        }
    }
}

// How much two of them speak for each other; 0: not at all.
static int MarkScore( const mark_t *a, const mark_t *b )
{
    return a->count != b->count ? 0 : a->count ? 10 + a->count : a->apart == b->apart ? 4 : 1;
}

/* ===== Two rows beside each other ===== */

// So that the sum of the scores is the highest, and nothing crosses: partner[i] is the number in the second row, or -1. 0: there is no memory.
typedef int (*score_t)( const void *a, const void *b, int i, int j );

static int LineUp( const void *a, int countA, const void *b, int countB, score_t score, int *partner )
{
    unsigned char   *ways = malloc( (size_t)( countA + 1 ) * ( countB + 1 ) );      // 0: both, 1: one of the first is left out, 2: one of the second
    int             *sums = calloc( countB + 1, sizeof( *sums ) );
    int             i, j;

    if ( !ways || !sums ) {
        free( ways );
        free( sums );
        return 0;
    }
    memset( ways, 2, countB + 1 );
    for ( i = 1; i <= countA; i++ ) {
        unsigned char   *row = ways + (size_t)i * ( countB + 1 );
        int             before = 0;             // the sum to the left in the row above

        row[0] = 1;
        for ( j = 1; j <= countB; j++ ) {
            int worth = score( a, b, i - 1, j - 1 ), best = worth ? before + worth : -1, way = 0;

            before = sums[j];
            if ( sums[j] > best ) {
                best = sums[j];
                way = 1;
            }
            if ( sums[j - 1] > best ) {
                best = sums[j - 1];
                way = 2;
            }
            sums[j] = best;
            row[j] = way;
        }
    }
    for ( i = countA, j = countB; i > 0; ) {
        int way = j > 0 ? ways[(size_t)i * ( countB + 1 ) + j] : 1;

        partner[i - 1] = way == 0 ? j - 1 : -1;
        i -= way != 2;
        j -= way != 1;
    }
    free( ways );
    free( sums );
    return 1;
}

static int ScoreMarks( const void *a, const void *b, int i, int j )
{
    return MarkScore( (const mark_t *)a + i, (const mark_t *)b + j );
}

/* ===== What a script has ===== */

#define POINTED_AT      0x100                   // for a command: a text that an expression or the map's program points at

typedef struct {
    unsigned        at, next;
    unsigned        text;                       // where it begins, for OP_TEXT and POINTED_AT
    int             textSize;
    int             op;
    unsigned        sum;                        // of a command: its numbers, without addresses. Of a text: the codes in it that say what it shows
} item_t;

typedef struct {
    item_t          *list;
    int             count, room;
    unsigned char   *isTaken, *isPointedAt, *isAsked;       // for each byte
    unsigned        *asked;                     // places where a script goes on
    unsigned        askedCount;
    int             lost;
    int             isWrong;                    // no memory
} items_t;

typedef struct {
    const block_t   *in;
    unsigned        at;
    int             isBad;                      // it ran over the end, or into what is none
    unsigned        sum;
    unsigned        to[2];                      // where it can go on besides; the block's size: nowhere
    unsigned        pointsAt[16];
    int             points;
} reader_t;

static unsigned Add( unsigned sum, unsigned byte )
{
    return ( sum ^ byte ) * 0x01000193u;
}

static int Byte( reader_t *of )
{
    if ( of->at >= of->in->size ) {
        of->isBad = 1;
        return 0;
    }
    of->sum = Add( of->sum, of->in->bytes[of->at] );
    return of->in->bytes[of->at++];
}

static int TwoBytes( reader_t *of )
{
    int low = Byte( of );

    return low | Byte( of ) << 8;
}

static void Pass( reader_t *of, int count )
{
    while ( count-- > 0 ) {
        Byte( of );
    }
}

// Two bytes that are an address, which counts for nothing when two scripts are compared.
static unsigned Address( reader_t *of )
{
    unsigned sum = of->sum, half = TwoBytes( of ), place = PlaceOf( of->in, ( half < 0xF000 ? 0x80150000u : 0x80140000u ) + half );

    of->sum = sum;
    return place;
}

// Where a script goes on. A place that is not in it is an error in a map; the scripts of the program itself have none of a map's places.
static unsigned GoesTo( reader_t *of )
{
    unsigned place = Address( of );

    of->isBad |= place == of->in->size && of->in->address == MAP_AT;
    return place;
}

static void Expression( reader_t *of, int depth )
{
    int op = Byte( of );

    if ( depth > 24 || op > 0x2A || op == 0x0F || ( op >= 0x16 && op <= 0x1F ) ) {
        of->isBad = 1;
    }
    if ( of->isBad ) {
        return;
    }
    if ( op == 0x10 ) {                         // a number
        Pass( of, 2 );
    } else if ( op == 0x15 ) {                  // the address of a text
        unsigned place = Address( of );

        if ( of->points < (int)( sizeof( of->pointsAt ) / sizeof( *of->pointsAt ) ) ) {
            of->pointsAt[of->points++] = place;
        }
    } else if ( op != 0x11 && op != 0x12 && op != 0x20 && op != 0x21 ) {
        if ( op < 0x0F && op != 0x09 ) {
            Expression( of, depth + 1 );
        }
        Expression( of, depth + 1 );
    }
}

// What "Let" sets, and the value.
static void Target( reader_t *of )
{
    int op = Byte( of ), number;

    if ( op == 0x11 || op == 0x21 ) {           // the result, the money
        Expression( of, 0 );
        return;
    }
    if ( op != 0x13 && op != 0x14 && op < 0x22 ) {
        of->isBad = 1;
        return;
    }
    number = (short)Half( of->in, of->at + 1 );
    if ( op != 0x22 || ( of->at < of->in->size && of->in->bytes[of->at] == 0x10 && ( number == -1 || number == -2 ) ) ) {
        Expression( of, 0 );
    }
    Expression( of, 0 );
}

static void UpTo( reader_t *of, int last )
{
    while ( !of->isBad && Byte( of ) != last ) {
    }
}

// The operands that depend on the ones before, which begin at "from" (mapscript.c has the same of the map in memory).
static void Tail( reader_t *of, int op, unsigned from )
{
    const unsigned char *p = &of->in->bytes[from];
    int                 first = (signed char)p[0];

    switch ( op ) {
    case OP_TEXT_BOX:
        Pass( of, first == 3 ? 10 : 0 );
        break;
    case OP_GOTO:
        Pass( of, first >= -4 && first <= -2 );
        break;
    case OP_WAIT:
        Pass( of, p[1] == 0xFF && ( first == -4 || first == -7 || first == -13 || first == -14 ) ? 2 : 0 );
        break;
    case OP_SCREEN:
        Pass( of, first == -1 ? 8 : first == -3 || first == -12 ? 6 : first == -5 ? 2 : first == -10 || first == -11 ? 3 : first == -15 ? 5 : 0 );
        break;
    case OP_MENU:
        if ( first == 3 ) {
            UpTo( of, 0xFF );
        } else {
            Pass( of, first == 8 || first == 9 ? 1 : first == 2 ? 2 : 0 );
        }
        break;
    case OP_TINT:
    case OP_TINT_OPAQUE:
        Pass( of, (signed char)p[2] == -1 ? 3 : 0 );
        break;
    case OP_TILES:
        if ( first == -1 || first == -2 ) {
            while ( !of->isBad && TwoBytes( of ) != 0xFFFF ) {
                Pass( of, first == -1 ? 2 : 16 );
            }
        } else {
            UpTo( of, 0xFF );
        }
        break;
    case OP_WINDOW:
        Pass( of, first != 0 ? 10 : 0 );
        break;
    case OP_VEHICLE:
        Pass( of, (signed char)p[1] >= 0 ? 6 : 0 );
        break;
    }
}

// How long the text at a place is, without its end, or -1. The game's own reader takes two bytes for one letter where the American disc has such; on
// the others, whose letters go up to 0xFF, a text shows no more than up to its 0.
static int TextSize( const block_t *in, unsigned from, unsigned end )
{
    unsigned at = from;

    while ( at < end && in->bytes[at] != 0 && in->bytes[at] < 0xFD ) {
        at += !in->isOther && IsLead( in->bytes[at] ) ? 2 : 1;
    }
    return at < end ? (int)( at - from ) : -1;
}

// The codes that put something in: names, numbers, pictures, the question at its end. A translation has to have them too, but may have other lines and pages.
static unsigned TextSum( const unsigned char *text, int size )
{
    unsigned    sum = 0;
    int         i;

    for ( i = 0; i < size; i++ ) {
        if ( ( text[i] >= 1 && text[i] <= 11 ) || text[i] == 18 || text[i] == 26 || text[i] == 27 ) {
            sum = Add( Add( sum, text[i] ), text[i + 1] );
        }
    }
    return sum;
}

static const char *const operands[OP_COUNT] = MAP_OPERANDS;

// The command at a place. 0: there is none.
static int Decode( const block_t *in, unsigned at, item_t *to, reader_t *of )
{
    const char *f;

    *of = (reader_t){ .in = in, .at = at, .to = { in->size, in->size } };
    *to = (item_t){ .at = at, .op = Byte( of ) };
    if ( of->isBad || to->op >= OP_COUNT ) {
        return 0;
    }
    for ( f = operands[to->op]; *f && !of->isBad; f++ ) {
        switch ( *f ) {
        case 'o':
            if ( to->op == OP_CALL && Half( in, of->at ) == 0xFFFE ) {      // whatever script the ground has that the party stands on
                Pass( of, 2 );
            } else {
                of->to[0] = GoesTo( of );
            }
            break;
        case 'e':
            Expression( of, 0 );
            break;
        case 't':
            Target( of );
            break;
        case 's':
            to->text = of->at;
            to->textSize = TextSize( in, of->at, in->size );
            if ( to->textSize < 0 ) {
                return 0;
            }
            of->at += to->textSize + 1;
            of->sum = TextSum( in->bytes + to->text, to->textSize );
            break;
        case 'm':
            while ( !of->isBad && Byte( of ) < 0xFE ) {
            }
            break;
        case 'x':
            Tail( of, to->op, at + 1 );
            break;
        default:
            if ( to->op == OP_CODE ) {          // an address in the map's program, which another compiler has built
                of->at += 4;
                of->isBad |= of->at > in->size;
            } else if ( to->op == OP_TIMER && *f == '2' && Half( in, of->at ) ) {      // 0: nothing happens when the time is up
                of->to[1] = GoesTo( of );
            } else {
                Pass( of, *f - '0' );
            }
            break;
        }
    }
    to->next = of->at;
    to->sum = of->sum;
    return !of->isBad;
}

static void Keep( items_t *of, const item_t *item )
{
    if ( of->count == of->room ) {
        item_t *more = realloc( of->list, ( of->room * 2 + 1024 ) * sizeof( *more ) );

        if ( !more ) {
            of->isWrong = 1;
            return;
        }
        of->list = more;
        of->room = of->room * 2 + 1024;
    }
    of->list[of->count++] = *item;
    memset( of->isTaken + item->at, 1, item->next - item->at );
}

static int StartItems( items_t *of, const block_t *in )
{
    *of = (items_t){ .isTaken = calloc( 1, in->size + 1 ), .isPointedAt = calloc( 1, in->size + 1 ), .isAsked = calloc( 1, in->size + 1 ),
                     .asked = malloc( ( in->size + 1 ) * sizeof( *of->asked ) ) };
    of->isWrong = !of->isTaken || !of->isPointedAt || !of->isAsked || !of->asked;
    return !of->isWrong;
}

static void EndItems( items_t *of )
{
    free( of->list );
    free( of->isTaken );
    free( of->isPointedAt );
    free( of->isAsked );
    free( of->asked );
    *of = (items_t){ 0 };
}

static void Ask( items_t *of, const block_t *in, unsigned at )
{
    if ( at < in->size && !of->isAsked[at] ) {  // each place once: there is room for all
        of->isAsked[at] = 1;
        of->asked[of->askedCount++] = at;
    }
}

static int EndsWay( int op )
{
    return op == OP_RETURN || op == OP_END || op == OP_JUMP || op == OP_BREAK || op == OP_ENDING || op == OP_RESTART;
}

// Every command that the places asked for lead to.
static void Follow( items_t *of, const block_t *in )
{
    while ( of->askedCount && !of->isWrong ) {
        unsigned    at = of->asked[--of->askedCount];
        item_t      item;
        reader_t    reader;
        int         i;

        while ( at < in->size && !of->isWrong ) {
            if ( of->isTaken[at] ) {            // met one that is known, or came into the middle of it: isAsked says 2 at the beginning of each
                of->lost += of->isAsked[at] != 2;
                break;
            }
            if ( !Decode( in, at, &item, &reader ) || memchr( of->isTaken + at, 1, item.next - at ) ) {
                of->lost++;
                break;
            }
            Keep( of, &item );
            of->isAsked[at] = 2;
            Ask( of, in, reader.to[0] );
            Ask( of, in, reader.to[1] );
            for ( i = 0; i < reader.points; i++ ) {
                of->isPointedAt[reader.pointsAt[i]] = 1;        // the block's size, too: there is a byte more
            }
            if ( EndsWay( item.op ) ) {
                break;
            }
            at = item.next;
        }
    }
}

static int CompareItems( const void *a, const void *b )
{
    unsigned one = ( (const item_t *)a )->at, other = ( (const item_t *)b )->at;

    return one < other ? -1 : one > other;
}

static void SortItems( items_t *of )
{
    if ( of->count ) {
        qsort( of->list, of->count, sizeof( *of->list ), CompareItems );
    }
}

/* ===== A map ===== */

// Every address in the map's data that its program makes: an instruction for the upper half and one with the lower, and the words of its own data.
static void AskProgram( items_t *of, const block_t *in, unsigned from )
{
    unsigned    high[32] = { 0 }, at, start = PlaceOf( in, Word( in, 0 ) );
    int         call = 0, i;                    // 2: at a call, 1: at the instruction behind it, which comes before

    for ( at = from & ~3u; at + 4 <= in->size; at += 4 ) {
        unsigned word = Word( in, at ), op = word >> 26, rs = word >> 21 & 31, rt = word >> 16 & 31, rd = word >> 11 & 31, address = 0;

        if ( at >= start + 0x10 ) {             // behind the start-up code
            address = word;
        } else if ( op == 0x0F ) {
            high[rt] = word << 16;
        } else {
            if ( high[rs] ) {
                address = op == 13 ? high[rs] | ( word & 0xFFFF ) : op == 9 || op >= 0x20 ? high[rs] + (short)word : 0;
            }
            if ( op == 0 ) {                    // what an instruction sets holds no upper half any more, but for a sum with one
                high[rd] = ( word & 0x3F ) == 0x21 ? high[rs] ? high[rs] : high[rt] : 0;
            } else if ( ( op >= 8 && op < 0x0F ) || ( op >= 0x20 && op < 0x28 ) || ( op == 0x12 && rs < 4 ) ) {
                high[rt] = 0;
            }
            high[0] = 0;
            if ( op == 3 || ( op == 0 && ( word & 0x3F ) == 9 ) ) {
                call = 2;
            }
        }
        if ( call && --call == 0 ) {
            for ( i = 1; i < 32; i++ ) {
                high[i] = i < 16 || i == 24 || i == 25 || i == 31 ? 0 : high[i];
            }
        }
        of->isPointedAt[PlaceOf( in, address )] = 1;
    }
}

// What nothing reads as a text has to look like one.
static int LooksLikeText( const block_t *in, unsigned at, int size )
{
    int i, letters = 0;

    for ( i = 0; i < size; i++ ) {
        int letter = in->bytes[at + i];

        if ( letter < 0x20 && ( letter > 27 || letter == 19 ) ) {
            return 0;
        }
        if ( !in->isOther && IsLead( letter ) ) {
            i++;
            letters += 2;
        } else {
            letters += letter >= 0x20;
        }
    }
    return size > 0 && in->bytes[at + size] == 0 && letters > 0 && letters * 2 >= size;
}

// The places from "from" to "end" where scripts begin. No table says how many it has: the last one ends where the first script or text begins. So each script is
// followed before the next place is read: when the true ones are over, all that they lead to is known.
static void ReadTable( items_t *of, const block_t *in, unsigned from, unsigned end )
{
    unsigned at, half, place;

    for ( at = from; at + 2 <= end && !of->isTaken[at] && !of->isTaken[at + 1] && !IsMark( in, at ); at += 2 ) {
        half = Half( in, at );
        if ( at > from && of->isPointedAt[at] && LooksLikeText( in, at, TextSize( in, at, in->size ) ) ) {
            break;
        }
        if ( half >= 2 ) {                      // 0: none, 1: one that is not started
            place = PlaceOf( in, ( half < 0xF000 ? 0x80150000u : 0x80140000u ) + half );
            of->lost += place == in->size;
            Ask( of, in, place );
            Follow( of, in );
        }
    }
}

static void ReadScripts( items_t *of, const block_t *in )
{
    unsigned    tables[MAP_TABLE_COUNT], begin, end = in->size, last = MAP_TABLES, at;
    int         i;

    for ( i = 0; i < MAP_TABLE_COUNT; i++ ) {
        tables[i] = PlaceOf( in, Word( in, MAP_TABLES + i * 4 ) );
        if ( tables[i] < in->size && tables[i] > last ) {
            last = tables[i];
        }
    }
    begin = tables[KIND_SCRIPTS];
    for ( i = 0; i < MAP_TABLE_COUNT; i++ ) {
        if ( i != KIND_SCRIPTS && i != RECT_SCRIPTS && i != SCRIPTS && tables[i] > begin && tables[i] < end ) {
            end = tables[i];
        }
    }
    while ( end >= begin + 4 && IsMark( in, end - 4 ) ) {
        end -= 4;
    }
    AskProgram( of, in, last );
    for ( i = KIND_SCRIPTS; i <= SCRIPTS; i++ ) {       // one that begins with a mark is empty
        int k = i + 1;

        while ( k <= SCRIPTS && tables[k] == in->size ) {
            k++;
        }
        if ( tables[i] < in->size && !IsMark( in, tables[i] ) ) {
            ReadTable( of, in, tables[i], k <= SCRIPTS ? tables[k] : end );
        }
    }
    for ( at = begin; at < end && !of->isWrong; at++ ) {
        if ( of->isPointedAt[at] && !of->isTaken[at] ) {
            item_t      item = { .at = at, .text = at, .op = POINTED_AT };
            unsigned    behind;

            for ( behind = at; behind < end && !of->isTaken[behind]; behind++ ) {
            }
            item.textSize = TextSize( in, at, behind );
            if ( item.textSize > 0 && LooksLikeText( in, at, item.textSize ) ) {
                item.next = at + item.textSize + 1;
                item.sum = TextSum( in->bytes + at, item.textSize );
                Keep( of, &item );
            }
        }
    }
    SortItems( of );
}

/* ===== Two maps beside each other ===== */

#define MOST_CELLS      50000000                // of the table that LineUp makes, a byte each: twice the largest map with itself

typedef struct {
    const block_t   *in;
    const item_t    *list;
} row_t;

static int IsText( const item_t *of )
{
    return of->op == OP_TEXT || of->op == POINTED_AT;
}

// A pair of texts counts more than any one command. Among texts one that shows the same names and numbers fits best, and one that is about as long.
static int ScoreItems( const void *a, const void *b, int i, int j )
{
    const row_t     *ours = a, *others = b;
    const item_t    *one = &ours->list[i], *other = &others->list[j];
    int             small, large;

    if ( one->op != other->op ) {
        return 0;
    }
    if ( !IsText( one ) ) {
        return one->sum == other->sum ? 4 : 1;
    }
    small = one->textSize < other->textSize ? one->textSize : other->textSize;
    large = one->textSize + other->textSize - small;
    if ( small == large && !memcmp( ours->in->bytes + one->text, others->in->bytes + other->text, small ) ) {
        return 18;
    }
    return 8 + ( one->sum == other->sum ? 4 : 0 ) + ( small * 4 >= large * 3 ? 2 : small * 2 >= large ? 1 : 0 );
}

static int IsSame( const item_t *one, const item_t *other )
{
    return one->op == other->op && one->sum == other->sum;
}

// partner: for each of ours the other's number or -1. 0: it is too much.
static int PairItems( const block_t *in, const items_t *ours, const block_t *otherIn, const items_t *others, int *partner )
{
    int     first = 0, last = 0, least = ours->count < others->count ? ours->count : others->count, i, isDone;
    row_t   one, other;

    // What both begin with and what both end with needs no thought, as far as it is alike. Only up to a command, for it may be the text before the
    // first difference that is the new one.
    while ( first < least && IsSame( &ours->list[first], &others->list[first] ) ) {
        first++;
    }
    if ( first < ours->count || first < others->count ) {
        while ( first && IsText( &ours->list[first - 1] ) ) {
            first--;
        }
    }
    while ( last < least - first && IsSame( &ours->list[ours->count - 1 - last], &others->list[others->count - 1 - last] ) ) {
        last++;
    }
    while ( last && IsText( &ours->list[ours->count - last] ) ) {
        last--;
    }
    for ( i = 0; i < ours->count; i++ ) {
        partner[i] = i < first ? i : i >= ours->count - last ? i - ours->count + others->count : -1;
    }
    one = (row_t){ in, ours->list + first };
    other = (row_t){ otherIn, others->list + first };
    if ( (long long)( ours->count - first - last + 1 ) * ( others->count - first - last + 1 ) > MOST_CELLS ) {
        return 0;
    }
    isDone = LineUp( &one, ours->count - first - last, &other, others->count - first - last, ScoreItems, partner + first );
    for ( i = first; i < ours->count - last; i++ ) {
        partner[i] = isDone && partner[i] >= 0 ? partner[i] + first : -1;
    }
    return isDone;
}

/* ===== The language ===== */

struct language_s {
    const languageRelease_t *release;
    otherDisc_t             *disc[2];           // ours, the other
    int                     mapsFile[2], maps[2];
    block_t                 program[2], overlay[2], map[2];
    marks_t                 marks[2];
    languageList_t          texts;
    int                     first[LANGUAGE_TABLES], counts[LANGUAGE_TABLES];    // of "places"
    int                     *places;            // by table and number: where in "texts"
    int                     isFound[LANGUAGE_TABLES];
    unsigned char           made[32];           // letters of the other font that are ours: a bit for each code
    int                     mapNumber;
    languageMap_t           mapTexts;
};

static int Load( otherDisc_t *disc, const char *name, unsigned from, unsigned most, unsigned least, unsigned address, int isOther, block_t *to )
{
    int file, size;

    if ( !disc->find( disc, name, &file, &size ) || size < 0 || (unsigned)size < from + least ) {
        return 0;
    }
    to->size = size - from < most ? size - from : most;
    to->address = address;
    to->isOther = isOther;
    to->bytes = calloc( 1, to->size + 4 );
    return to->bytes && disc->read( disc, file, from, to->bytes, to->size );
}

// Where the thing at an American address is in the other program; its size: nowhere.
static unsigned OtherPlace( const language_t *of, unsigned address )
{
    unsigned    at = address - PROGRAM_AT, behind;
    int         i = of->marks[0].count - 1;

    while ( i >= 0 && of->marks[0].list[i].at > at ) {
        i--;
    }
    if ( i >= 0 && of->marks[0].list[i].partner >= 0 ) {
        const mark_t *mark = &of->marks[0].list[i], *other = &of->marks[1].list[mark->partner];

        behind = at - mark->at;
        if ( ( behind >= 4 && behind < 4 + mark->count * 4u ) || mark->apart == other->apart ) {
            return other->at + behind < of->program[1].size ? other->at + behind : of->program[1].size;
        }
    }
    return of->program[1].size;
}

typedef struct { unsigned at; int size; } found_t;

// A text of a table, from its lead on; size -1: there is none.
static found_t TextOf( const block_t *in, unsigned table, const languageTable_t *of, int number )
{
    found_t         to = { of->size ? table + number * of->size : PlaceOf( in, Word( in, table + number * 4 ) ), -1 };
    unsigned        end = of->size && to.at + of->size < in->size ? to.at + of->size : in->size;
    unsigned char   *last = to.at + of->lead < end ? memchr( in->bytes + to.at + of->lead, 0, end - to.at - of->lead ) : NULL;

    if ( last ) {
        to.size = last - ( in->bytes + to.at );
    }
    return to;
}

static int AddText( language_t *of, int table, int number, const block_t *ours, found_t one, const block_t *others, found_t other )
{
    languageText_t *to = realloc( of->texts.texts, ( of->texts.count + 1 ) * sizeof( *to ) );

    if ( !to ) {
        return 0;
    }
    of->texts.texts = to;
    to += of->texts.count++;
    *to = (languageText_t){ .at = ours->address + one.at, .size = one.size, .ours = ours->bytes + one.at, .table = table, .number = number,
                            .lead = languageTables[table].lead };
    if ( other.size >= 0 ) {
        to->text = others->bytes + other.at;
        to->textSize = other.size;
    }
    return 1;
}

static int AddTable( language_t *of, int table, const block_t *ours, unsigned at, const block_t *others, unsigned otherAt )
{
    const languageTable_t   *what = &languageTables[table];
    const found_t           none = { 0, -1 };
    int                     i, isRight = 1;

    of->isFound[table] = otherAt < others->size;
    for ( i = 0; i < what->count && isRight; i++ ) {
        found_t one = TextOf( ours, at, what, i );

        isRight = one.size < 0 || AddText( of, table, i, ours, one, others, of->isFound[table] ? TextOf( others, otherAt, what, i ) : none );
    }
    return isRight;
}

// The two tables of UT0.OVR: so many addresses in a row, each of a short name, which no other place has. Its size: it is not there.
static unsigned FindFirstNames( const block_t *in )
{
    unsigned    at, found = in->size;
    int         count = 0;

    for ( at = 0; at + 4 <= in->size + 4; at += 4 ) {
        unsigned        place = PlaceOf( in, Word( in, at ) );
        const unsigned char *name = in->bytes + place;
        int             i = 0;

        while ( place < in->size && i <= FIRST_LONGEST && place + i < in->size && name[i] >= 0x20 ) {
            i++;
        }
        if ( place < in->size && i > 0 && i <= FIRST_LONGEST && place + i < in->size && name[i] == 0 ) {
            count++;
            continue;
        }
        if ( count == FIRST_SPELLS + FIRST_CHARS ) {
            if ( found != in->size ) {
                return in->size;
            }
            found = at - count * 4;
        }
        count = 0;
    }
    return found;
}

// The texts in the scripts of the program itself. They have no place of a map in them, so each is one row of commands to its end.
static int AddCommonScripts( language_t *of )
{
    unsigned    table[2] = { COMMON_AT - PROGRAM_AT, OtherPlace( of, COMMON_AT ) };
    items_t     items[2];
    int         *partner = NULL, isRight, i, k, number = 0;

    isRight = StartItems( &items[0], &of->program[0] ) & StartItems( &items[1], &of->program[1] );
    for ( k = 0; k < 2 && isRight; k++ ) {
        for ( i = 0; i < languageTables[LANGUAGE_COMMON_SCRIPTS].count; i++ ) {
            Ask( &items[k], &of->program[k], PlaceOf( &of->program[k], Word( &of->program[k], table[k] + i * 4 ) ) );
        }
        Follow( &items[k], &of->program[k] );
        SortItems( &items[k] );
        isRight = !items[k].isWrong;
    }
    of->isFound[LANGUAGE_COMMON_SCRIPTS] = table[1] < of->program[1].size && isRight && items[1].count > 0;
    partner = isRight ? malloc( ( items[0].count + 1 ) * sizeof( *partner ) ) : NULL;
    isRight = partner && PairItems( &of->program[0], &items[0], &of->program[1], &items[1], partner );
    for ( i = 0; isRight && i < items[0].count; i++ ) {
        const item_t *one = &items[0].list[i], *other = partner[i] >= 0 ? &items[1].list[partner[i]] : NULL;

        if ( IsText( one ) ) {
            isRight = AddText( of, LANGUAGE_COMMON_SCRIPTS, number++, &of->program[0], (found_t){ one->text, one->textSize }, &of->program[1],
                               other ? (found_t){ other->text, other->textSize } : (found_t){ 0, -1 } );
        }
    }
    free( partner );
    EndItems( &items[0] );
    EndItems( &items[1] );
    return isRight;
}

static int CompareTexts( const void *a, const void *b )
{
    const languageText_t *one = a, *other = b;

    return one->at != other->at ? ( one->at < other->at ? -1 : 1 ) : one->table != other->table ? one->table - other->table : one->number - other->number;
}

static int IndexTexts( language_t *of )
{
    int i, count = 0;

    qsort( of->texts.texts, of->texts.count, sizeof( *of->texts.texts ), CompareTexts );
    for ( i = 0; i < of->texts.count; i++ ) {
        int *most = &of->counts[of->texts.texts[i].table];

        *most = of->texts.texts[i].number >= *most ? of->texts.texts[i].number + 1 : *most;
    }
    for ( i = 0; i < LANGUAGE_TABLES; i++ ) {
        of->first[i] = count;
        count += of->counts[i];
    }
    of->places = malloc( ( count + 1 ) * sizeof( *of->places ) );
    for ( i = 0; of->places && i < count; i++ ) {
        of->places[i] = -1;
    }
    for ( i = 0; of->places && i < of->texts.count; i++ ) {
        of->places[of->first[of->texts.texts[i].table] + of->texts.texts[i].number] = i;
    }
    return of->places != NULL;
}

static int ReadTables( language_t *of )
{
    int         partner[MOST_MARKS], i, isRight, count = 0;
    unsigned    names[2];

    FindMarks( &of->program[0], &of->marks[0] );
    FindMarks( &of->program[1], &of->marks[1] );
    if ( !LineUp( of->marks[0].list, of->marks[0].count, of->marks[1].list, of->marks[1].count, ScoreMarks, partner ) ) {
        return -1;
    }
    for ( i = 0; i < of->marks[0].count; i++ ) {
        of->marks[0].list[i].partner = partner[i];
    }
    for ( i = 0, isRight = 1; i < LANGUAGE_FIRST_SPELLS && isRight; i++ ) {
        isRight = AddTable( of, i, &of->program[0], languageTables[i].at - PROGRAM_AT, &of->program[1], OtherPlace( of, languageTables[i].at ) );
        count += of->isFound[i];
    }
    for ( i = 0; i < 2; i++ ) {
        names[i] = FindFirstNames( &of->overlay[i] );
    }
    isRight = isRight && ( names[0] == of->overlay[0].size
                           || ( AddTable( of, LANGUAGE_FIRST_SPELLS, &of->overlay[0], names[0], &of->overlay[1], names[1] )
                                && AddTable( of, LANGUAGE_FIRST_CHARS, &of->overlay[0], names[0] + FIRST_SPELLS * 4, &of->overlay[1],
                                             names[1] < of->overlay[1].size ? names[1] + FIRST_SPELLS * 4 : names[1] ) ) );
    return isRight && AddCommonScripts( of ) && IndexTexts( of ) ? count : -1;
}

void Language_Close( language_t *of )
{
    int i;

    if ( !of ) {
        return;
    }
    for ( i = 0; i < 2; i++ ) {
        free( of->program[i].bytes );
        free( of->overlay[i].bytes );
        free( of->map[i].bytes );
    }
    free( of->texts.texts );
    free( of->places );
    free( of->mapTexts.list.texts );
    free( of );
}

// Which release a disc is. 0, and why it is none that can be used.
static int FindRelease( language_t *of, char *why, int size )
{
    char        boot[32];
    const char  *leaf;
    int         i;

    if ( !OtherDisc_Boot( of->disc[1], boot, sizeof( boot ) ) ) {
        snprintf( why, size, "it is no disc of a PlayStation game, or it is damaged: there is no SYSTEM.CNF that says what to start" );
        return 0;
    }
    leaf = OtherDisc_LeafOf( boot );
    for ( i = 0; i < LANGUAGE_RELEASES; i++ ) {
        if ( !strcasecmp( leaf, languageReleases[i].boot ) ) {
            of->release = &languageReleases[i];
            return 1;
        }
    }
    if ( !strcasecmp( leaf, AMERICAN ) ) {
        snprintf( why, size, "it is the American disc, the one that the game is played from. The disc of another language is wanted" );
        return 0;
    }
    for ( i = 0; boot[i]; i++ ) {
        boot[i] = boot[i] > ' ' && boot[i] < 0x7F ? boot[i] : '?';
    }
    snprintf( why, size, "it is another disc: it starts %s, and that is none of the European releases of Wild Arms (SCES-00321, SCES-01171 to SCES-01174)", boot );
    return 0;
}

language_t *Language_Open( otherDisc_t *ours, otherDisc_t *other, char *why, int size )
{
    language_t  *of = calloc( 1, sizeof( *of ) );
    int         i, bytes, tables;

    if ( !of ) {
        snprintf( why, size, "there is no memory" );
        return NULL;
    }
    of->disc[0] = ours;
    of->disc[1] = other;
    of->mapNumber = -1;
    if ( !FindRelease( of, why, size ) ) {
        Language_Close( of );
        return NULL;
    }
    for ( i = 0; i < 2; i++ ) {
        otherDisc_t *disc = of->disc[i];
        const char  *missing = !Load( disc, PROGRAM_FILE, PROGRAM_HEAD, i ? PROGRAM_MOST : PROGRAM_BYTES, PROGRAM_BYTES, PROGRAM_AT, i, &of->program[i] ) ? PROGRAM_FILE
                               : !Load( disc, OVERLAY_FILE, 0, OVERLAY_BYTES, 0x1000, OVERLAY_AT, i, &of->overlay[i] ) ? OVERLAY_FILE
                               : !disc->find( disc, MAPS_FILE, &of->mapsFile[i], &bytes ) || bytes < MAP_BYTES ? MAPS_FILE : NULL;

        if ( missing ) {
            snprintf( why, size, "%s is not on %s, or cannot be read: it is damaged or not complete", missing, i ? "it" : "the American disc" );
            Language_Close( of );
            return NULL;
        }
        of->maps[i] = bytes / MAP_BYTES < MAPS ? bytes / MAP_BYTES : MAPS;
        of->map[i] = (block_t){ calloc( 1, MAP_DATA + 4 ), MAP_DATA, MAP_AT, i };
    }
    tables = of->map[0].bytes && of->map[1].bytes ? ReadTables( of ) : -1;
    if ( tables <= 0 ) {
        snprintf( why, size, tables < 0 ? "there is no memory" : "none of the game's tables of texts is in its " PROGRAM_FILE ": it is damaged, or was changed" );
        Language_Close( of );
        return NULL;
    }
    return of;
}

/* ===== Asking ===== */

const languageRelease_t *Language_Release( const language_t *of )
{
    return of->release;
}

int Language_HasTable( const language_t *of, int table )
{
    return table >= 0 && table < LANGUAGE_TABLES && of->isFound[table];
}

const languageText_t *Language_OfTable( const language_t *of, int table, int number )
{
    int place = table >= 0 && table < LANGUAGE_TABLES && number >= 0 && number < of->counts[table] ? of->places[of->first[table] + number] : -1;

    return place >= 0 ? &of->texts.texts[place] : NULL;
}

const languageList_t *Language_Program( const language_t *of )
{
    return &of->texts;
}

const languageText_t *Language_At( const languageList_t *in, unsigned address )
{
    int low = 0, high = in->count;              // the first one behind the address

    while ( low < high ) {
        int middle = ( low + high ) / 2;

        if ( in->texts[middle].at <= address ) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if ( !low || ( in->texts[low - 1].at != address && in->texts[low - 1].at + in->texts[low - 1].lead != address ) ) {
        return NULL;
    }
    for ( low--; low && in->texts[low - 1].at == in->texts[low].at; low-- ) {      // several tables may lead to one text: the first is as good
    }
    return &in->texts[low];
}

// Reads one map of a disc. 0: it has none of this number.
static int LoadMap( language_t *of, int side, int map )
{
    block_t *to = &of->map[side];

    return map < of->maps[side] && of->disc[side]->read( of->disc[side], of->mapsFile[side], map * MAP_BYTES, to->bytes, MAP_DATA )
           && PlaceOf( to, Word( to, 0 ) ) < to->size && PlaceOf( to, Word( to, MAP_TABLES + KIND_SCRIPTS * 4 ) ) < to->size;
}

static void PairMap( language_t *of, const items_t *items, const int *partner )
{
    languageMap_t   *to = &of->mapTexts;
    int             i, k, texts = 0, matched = 0;

    for ( k = 0; k < 2; k++ ) {
        to->lost[k] = items[k].lost;
        for ( i = 0; i < items[k].count; i++ ) {
            to->commands[k] += !IsText( &items[k].list[i] );
        }
    }
    to->others = items[1].count - to->commands[1];
    to->isByOrder = to->others == items[0].count - to->commands[0];
    to->list.texts = calloc( items[0].count - to->commands[0] + 1, sizeof( languageText_t ) );
    for ( i = 0; to->list.texts && i < items[0].count; i++ ) {
        const item_t    *one = &items[0].list[i], *other = partner[i] >= 0 ? &items[1].list[partner[i]] : NULL;
        languageText_t  *text = &to->list.texts[to->list.count];

        if ( !IsText( one ) ) {
            matched += other != NULL;
            to->changed += other && other->sum != one->sum;
            continue;
        }
        *text = (languageText_t){ .at = MAP_AT + one->text, .size = one->textSize, .ours = of->map[0].bytes + one->text, .table = -1, .number = to->list.count };
        to->list.count++;
        if ( other ) {
            text->text = of->map[1].bytes + other->text;
            text->textSize = other->textSize;
            to->paired++;
            for ( ; texts < partner[i]; texts++ ) {     // the texts of the other one before this must have been in pairs too
                to->isByOrder &= !IsText( &items[1].list[texts] );
            }
            texts++;
        }
        to->isByOrder &= other != NULL;
    }
    to->othersLeft = to->others - to->paired;
    to->added = to->commands[1] - matched;
    to->removed = to->commands[0] - matched;
}

const languageMap_t *Language_Map( language_t *of, int map )
{
    items_t items[2];
    int     *partner = NULL, k;

    if ( map == of->mapNumber ) {
        return &of->mapTexts;
    }
    free( of->mapTexts.list.texts );
    of->mapTexts = (languageMap_t){ 0 };
    of->mapNumber = map;
    if ( map < 0 || !LoadMap( of, 0, map ) || !LoadMap( of, 1, map ) ) {
        return &of->mapTexts;
    }
    of->mapTexts.isThere = 1;
    if ( StartItems( &items[0], &of->map[0] ) & StartItems( &items[1], &of->map[1] ) ) {
        for ( k = 0; k < 2; k++ ) {
            ReadScripts( &items[k], &of->map[k] );
        }
        partner = malloc( ( items[0].count + 1 ) * sizeof( *partner ) );
        of->mapTexts.isTooFar = !partner || !PairItems( &of->map[0], &items[0], &of->map[1], &items[1], partner );
        if ( partner ) {
            PairMap( of, items, partner );
        }
    }
    free( partner );
    EndItems( &items[0] );
    EndItems( &items[1] );
    return &of->mapTexts;
}

/* ===== The letters ===== */

// It lies behind the last table. Known by its first letter, the space, which is empty, by the next 94, which are not, and by the lowest rows, which no letter of these uses.
static int IsFont( const block_t *in, unsigned at )
{
    int letter, row, isEmpty;

    if ( at + 95 * LANGUAGE_LETTER_BYTES > in->size ) {
        return 0;
    }
    for ( letter = 0; letter < 95; letter++ ) {
        const unsigned char *rows = in->bytes + at + letter * LANGUAGE_LETTER_BYTES;

        for ( row = 0, isEmpty = 1; row < LANGUAGE_LETTER_BYTES; row++ ) {
            isEmpty &= !rows[row];
        }
        if ( isEmpty != !letter || rows[12] || rows[13] || rows[14] || rows[15] ) {
            return 0;
        }
    }
    return 1;
}

languageFont_t Language_Font( language_t *of, int isOther )
{
    const block_t   *in = &of->program[!!isOther];
    languageFont_t  to = { 0 };
    unsigned        at = isOther ? OtherPlace( of, FONT_AT ) : FONT_AT - PROGRAM_AT;
    int             i, k;

    for ( i = 0; isOther && i < (int)in->size && !IsFont( in, at ); i += 4 ) {      // not where it was to be: anywhere
        at = i;
    }
    if ( !IsFont( in, at ) ) {
        return to;
    }
    to.letters = in->bytes + at;
    to.at = in->address + at;
    for ( i = 0; i < ( isOther ? 224 : 96 ) && at + ( i + 1 ) * LANGUAGE_LETTER_BYTES <= in->size; i++ ) {
        for ( k = 0; k < LANGUAGE_LETTER_BYTES; k++ ) {
            to.count = to.letters[i * LANGUAGE_LETTER_BYTES + k] ? i + 1 : to.count;
        }
    }
    if ( isOther ) {                            // in our copy of the program. A second time there is nothing left to do
        Accents_MendFont( in->bytes + at, to.count, of->made );
        memcpy( to.made, of->made, sizeof( to.made ) );
    }
    return to;
}
