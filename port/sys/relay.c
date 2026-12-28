// relay.c -- a European disc, laid out anew as the American one, so that it can be played alone (relay.h)
//
// The port has the C of the American program in it, and finds the game's data where that program has it on the console. A European disc has the same data, but its
// programs were built anew with longer texts in them, so nearly all of it stands somewhat further on. What is made here, when such a disc is opened, are the
// programs and overlays once more with every table, picture and number at the American address, all of it from the player's own disc:
//
// - Tables with texts. Each begins behind a mark, a word with its own address, and the marks come in the same order on every disc. A table goes to its American
//   place, and so do its texts when there is room; those that are too many go where the American program has machine code, which nobody reads here (modules.c).
// - Other data stands together in long pieces. Where a piece has gone is found by what a few of its words have for a sum, and then it is copied as it is.
// - Every address in all of this is written anew. Which words are addresses is in the list (relaylist.c): an address that leads into a table is found anew on
//   this disc, for a longer language may have its texts in another order; one that leads to a function or a variable is the American one.
// - The maps. The program of a map is the same in every release, but stands behind the map's scripts and sounds, and so moves with them. It goes back to its place,
//   and what of the sounds is in its way goes behind it. The scripts stay as they are.
//
// All else is read from the disc where it is. Only what differs is kept, as the pieces of a layer (layer.c): sectors of the image that are read from memory. So the
// rest of the port, mods too, sees one disc with the American names, sizes and addresses. The directory is this disc's own but for the name of the first program.
//
// Nothing is taken for true: an address or a size that leads nowhere is left out and counted.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "accents.h"
#include "discimage.h"
#include "lineup.h"
#include "../include/moretexts.h"
#include "../include/portwords.h"
#include "modules.h"
#include "port.h"
#include "relay.h"

#define BOOT_NAME       "SCUS_946.08"           // the first program of the American release...
#define BOOT_LETTERS    11                      // ...in a directory and in the program itself, where a European one has "SCES_"
#define EUROPEAN        "SCES_"

#define HEAD_BYTES      0x800                   // of a program's file, before what is loaded
#define HEAD_ENTRY      0x10
#define HEAD_ADDRESS    0x18
#define HEAD_SIZE       0x1C

#define FONT_AT         0x8001F110u             // of the American program, and behind it zeros
#define FONT_ROOM       0x1800
#define FONT_LETTERS    224                     // from the code 0x20 on
#define FONT_BYTES      ( FONT_LETTERS * 16 )
#define EMPTY_AT        ( FONT_AT + FONT_ROOM - 8 )     // there is nothing: for an address that leads nowhere

#define MOST_PARTS      200
#define MOST_TARGETS    6000
#define FARTHEST        0x8000                  // that a piece may have gone from where the one before it has
#define SMALLEST_ROOM   0x40

// The names of the saves are the American ones, so that a save goes from any release to any other. These two are ours.
#define SAVE_NAMES_AT   0x801BE37Cu             // demoSaveName, saveName of UT0.OVR
static const char *const saveNames[2] = { "bu%02X:BASCUS-94609WILDARM%X", "bu%02X:BASCUS-94608WILDARM%X" };

/* ===== The bytes ===== */

typedef struct {
    unsigned char   *bytes;
    unsigned        at, size;                   // its first address, and how many there are
} block_t;

typedef struct {
    const discList_t    *from;
    const discFile_t    *boot;
    relayRead_t         read;
    layer_t             *to;
    unsigned char       *store;                 // what the pieces of the layer have
    unsigned            used, room;
    unsigned            sectors;                // of the disc with what was added
    relayCounts_t       *counts;
    char                *why;
    int                 size;                   // of "why"
    int                 isWrong;
    unsigned char       letters[32], made[32];  // a bit for each code: that the texts have, and that the font had not
} relay_t;

static unsigned Word( const block_t *of, unsigned at )
{
    const unsigned char *p = of->bytes + ( at - of->at );

    return at >= of->at && at - of->at + 4 <= of->size && at + 4 > at ? p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24 : 0;
}

static void SetWord( block_t *of, unsigned at, unsigned word )
{
    unsigned char *p = of->bytes + ( at - of->at );

    if ( at >= of->at && at - of->at + 4 <= of->size ) {
        p[0] = word, p[1] = word >> 8, p[2] = word >> 16, p[3] = word >> 24;
    }
}

static int IsWithin( const block_t *of, unsigned at, unsigned size )
{
    return at >= of->at && at - of->at <= of->size && size <= of->size - ( at - of->at );
}

static int CopyBytes( block_t *to, unsigned at, const block_t *from, unsigned fromAt, unsigned size )
{
    if ( !IsWithin( to, at, size ) || !IsWithin( from, fromAt, size ) ) {
        return 0;
    }
    memcpy( to->bytes + ( at - to->at ), from->bytes + ( fromAt - from->at ), size );
    return 1;
}

static int Refuse( relay_t *r, const char *why, const char *name )
{
    if ( !r->isWrong ) {
        snprintf( r->why, r->size, why, name );
    }
    r->isWrong = 1;
    return 0;
}

static void *Need( relay_t *r, void *memory )
{
    if ( !memory ) {
        Refuse( r, PORT_WORD( "There is too little memory to read this disc." ), "" );
    }
    return memory;
}

/* ===== The disc ===== */

static const discFile_t *FindFile( relay_t *r, const char *name )
{
    int i;

    for ( i = 0; i < r->from->count; i++ ) {
        if ( !strcmp( r->from->files[i].name, name ) ) {
            return &r->from->files[i];
        }
    }
    Refuse( r, PORT_WORD( "This disc has no %s." ), name );
    return NULL;
}

static int ReadPart( relay_t *r, const discFile_t *file, unsigned at, unsigned char *to, unsigned size )
{
    unsigned done, n;

    for ( done = 0; done < size; done += n ) {
        unsigned in = ( at + done ) % DATA_BYTES;

        n = size - done < DATA_BYTES - in ? size - done : DATA_BYTES - in;
        if ( !r->read( ( file->sector + ( at + done ) / DATA_BYTES ) * RAW_BYTES + RAW_HEAD + in, to + done, n ) ) {
            return Refuse( r, PORT_WORD( "The disc image cannot be read: %s" ), file->name );
        }
    }
    return 1;
}

static void AddPiece( relay_t *r, unsigned at, const unsigned char *bytes, unsigned size )
{
    if ( r->used + size > r->room ) {
        unsigned        room = r->room ? r->room * 2 : 0x100000;
        unsigned char   *more = Need( r, realloc( r->store, room ) );

        if ( !more ) {
            return;
        }
        r->store = more;
        r->room = room;
    }
    memcpy( r->store + r->used, bytes, size );
    Pieces_Add( &r->to->pieces, at, size, FROM_STORE, 0, r->used );
    r->used += size;
    r->counts->bytes += size;
}

// What a file has from there on, whole sectors but for the last. old: what it had; NULL: it stands at another place.
static void WritePart( relay_t *r, int sector, const unsigned char *old, const unsigned char *new, unsigned size )
{
    unsigned at, n;

    for ( at = 0; at < size; at += n, sector++ ) {
        n = size - at < DATA_BYTES ? size - at : DATA_BYTES;
        if ( !old || memcmp( old + at, new + at, n ) ) {
            AddPiece( r, sector * RAW_BYTES + RAW_HEAD, new + at, n );
        }
    }
}

static void SetBoth( unsigned char *at, unsigned number )       // as a directory has it, both ways round
{
    int i;

    for ( i = 0; i < 4; i++ ) {
        at[i] = at[7 - i] = number >> i * 8;
    }
}

// A whole file. Is it larger than its place, it goes behind the disc's end.
static void WriteFile( relay_t *r, const discFile_t *file, const unsigned char *old, const unsigned char *new, unsigned size )
{
    unsigned        had = ( file->size + DATA_BYTES - 1 ) / DATA_BYTES, sectors = ( size + DATA_BYTES - 1 ) / DATA_BYTES;
    int             sector = file->sector;
    unsigned char   entry[34 + BOOT_LETTERS];

    if ( sectors > had ) {
        sector = r->sectors;
        r->sectors += sectors;
        old = NULL;
    }
    WritePart( r, sector, old, new, size );
    if ( !r->read( file->record, entry, sizeof( entry ) ) ) {
        Refuse( r, PORT_WORD( "The disc image cannot be read: %s" ), file->name );
        return;
    }
    SetBoth( entry + 2, sector );
    SetBoth( entry + 10, size );
    if ( file == r->boot ) {
        memcpy( entry + 33, BOOT_NAME, BOOT_LETTERS );
    }
    AddPiece( r, file->record, entry, file == r->boot ? 33 + BOOT_LETTERS : 33 );
}

/* ===== A program or an overlay ===== */

typedef struct {
    unsigned    at, end;                        // on this disc; "end": the next mark
    int         count;                          // addresses behind it
} mark_t;

typedef struct { unsigned from, to; } moved_t;          // a text, from its place on this disc

typedef struct {
    const relayModule_t *list;
    modulePlace_t       place;
    int                 number;                 // in portModules
    block_t             old, new;
    mark_t              marks[MOST_PARTS];
    int                 markCount;
    int                 partner[MOST_PARTS];    // of each part: a mark's number, or -1
    int                 partCount;
    moved_t             *moved;                 // in the order of "from"
    int                 movedCount;
    unsigned            roomAt, roomEnd;        // what is left of a stretch where nothing is read
} program_t;

unsigned Relay_Add( unsigned sum, unsigned word )
{
    return ( sum ^ word ) * 0x01000193u ^ sum >> 15;
}

static int IsMark( const block_t *of, unsigned at )
{
    return IsWithin( of, at, 4 ) && Word( of, at ) == at;
}

static void FindMarks( program_t *p, unsigned until )
{
    unsigned at, i;

    for ( at = p->old.at; at < until && p->markCount < MOST_PARTS; at += 4 ) {
        if ( IsMark( &p->old, at ) ) {
            mark_t *mark = &p->marks[p->markCount++];

            mark->at = at;
            mark->end = until;
            mark->count = 0;
            for ( i = at + 4; i < until && !IsMark( &p->old, i ) && IsWithin( &p->old, Word( &p->old, i ), 1 ); i += 4 ) {
                mark->count++;
            }
            if ( p->markCount > 1 ) {
                mark[-1].end = at;
            }
        }
    }
}

// Texts may be longer or shorter, and so may a packed picture; all else is as long as ours.
static int ScoreParts( const void *a, const void *b, int i, int j )
{
    const relayPart_t   *part = (const relayPart_t *)a + i;
    const mark_t        *mark = (const mark_t *)b + j;
    unsigned            ours = part->end - part->at, others = mark->end - mark->at;

    if ( part->count != mark->count ) {
        return 0;
    }
    return ( part->count ? 10 + part->count : 1 ) + ( ours == others ? 6 : ours * 3 < others * 4 && others * 3 < ours * 4 ? 3 : 0 );
}

static unsigned HeadOf( const relayPart_t *part )       // how much of it stands before its texts
{
    return ( part->texts ? part->texts : part->end ) - part->at;
}

static void CopyParts( relay_t *r, program_t *p )
{
    const relayPart_t   *parts = p->list->parts;
    int                 i;

    while ( parts[p->partCount].at && p->partCount < MOST_PARTS ) {
        p->partner[p->partCount++] = -1;
    }
    if ( !p->partCount ) {
        return;
    }
    FindMarks( p, parts[p->partCount - 1].end + FARTHEST );
    if ( !LineUp( parts, p->partCount, p->marks, p->markCount, ScoreParts, p->partner ) ) {
        Need( r, NULL );
        return;
    }
    for ( i = 0; i < p->partCount; i++ ) {
        const mark_t    *mark = &p->marks[p->partner[i] < 0 ? 0 : p->partner[i]];
        unsigned        head = HeadOf( &parts[i] ), there = mark->end - mark->at;

        r->counts->parts++;
        if ( p->partner[i] < 0 ) {
            Log_Print( LOG_SYS, "%s: the table at 0x%08X is not on this disc", p->place.name, parts[i].at );
            r->counts->partsLost++;
            continue;
        }
        if ( there < head ) {
            Log_Print( LOG_SYS, "%s: the table at 0x%08X is smaller on this disc: %u of %u bytes", p->place.name, parts[i].at, there, head );
        }
        CopyBytes( &p->new, parts[i].at + 4, &p->old, mark->at + 4, ( head < there ? head : there ) - 4 );
        SetWord( &p->new, parts[i].at, parts[i].at );
    }
}

/* ===== Data without marks ===== */

static int IsListed( const relayWord_t *words, unsigned at )
{
    int low = 0, high = 0, i;

    while ( words[high].at ) {
        high++;
    }
    while ( low < high ) {
        int mid = ( low + high ) / 2;

        if ( words[mid].at <= at ) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    i = low - 1;
    return i >= 0 && ( words[i].at == at || ( words[i].to < RELAY_FIRST && at < words[i].at + words[i].to * 4 ) );
}

static int IsTextWord( const relayText_t *texts, unsigned at )
{
    for ( ; texts->at && texts->at != at; texts++ ) {
    }
    return texts->at != 0;
}

// How many of the anchors are "shift" bytes further on.
static int CountAnchors( const program_t *p, const relayAnchor_t *anchors, unsigned ( *addresses ), int count, int shift )
{
    int i, k, found = 0;

    for ( i = 0; i < count; i++ ) {
        unsigned sum = 0;

        if ( !IsWithin( &p->old, anchors[i].at + shift, anchors[i].words * 4 ) ) {
            continue;
        }
        for ( k = 0; k < anchors[i].words; k++ ) {
            sum = Relay_Add( sum, addresses[i] >> k & 1 ? RELAY_ADDRESS : Word( &p->old, anchors[i].at + shift + k * 4 ) );
        }
        found += sum == anchors[i].sum;
    }
    return found;
}

static void CopyPieces( relay_t *r, program_t *p )
{
    const relayPiece_t  *piece;
    const relayAnchor_t *anchors = p->list->anchors;
    int                 shift = 0;                      // of the one before: the next is near that

    for ( piece = p->list->pieces; piece->from; anchors += piece->anchors, piece++ ) {
        unsigned    addresses[RELAY_ANCHORS] = { 0 };   // a bit for each word of each anchor
        int         best = 0, bestShift = shift, away, side, i, k;
        unsigned    size;

        for ( i = 0; i < piece->anchors; i++ ) {
            for ( k = 0; k < anchors[i].words; k++ ) {
                addresses[i] |= (unsigned)( IsListed( p->list->words, anchors[i].at + k * 4 ) || IsTextWord( p->list->texts, anchors[i].at + k * 4 ) ) << k;
            }
        }
        for ( away = 0; away <= FARTHEST && best < piece->anchors; away += 4 ) {
            for ( side = away ? -1 : 1; side <= 1; side += 2 ) {
                int found = CountAnchors( p, anchors, addresses, piece->anchors, shift + side * away );

                if ( found > best ) {
                    best = found;
                    bestShift = shift + side * away;
                }
            }
        }
        r->counts->pieces++;
        if ( best < piece->anchors ) {
            Log_Print( LOG_SYS, "%s: of the data from 0x%08X to 0x%08X %d of %d places were found, %d bytes further on", p->place.name, piece->from, piece->to, best,
                       piece->anchors, bestShift );
        }
        shift = bestShift;
        size = piece->to - piece->from;
        if ( piece->from + shift + size > p->old.at + p->old.size && piece->from + shift < p->old.at + p->old.size ) {     // the variables behind the file's data
            size = p->old.at + p->old.size - piece->from - shift;
        }
        if ( !CopyBytes( &p->new, piece->from, &p->old, piece->from + shift, size ) || !best ) {
            r->counts->piecesLost++;
        }
    }
}

/* ===== The texts of the tables ===== */

// A place for something that has none at the American address, 0: there is no room.
static unsigned Room( program_t *p, unsigned size )
{
    unsigned at;

    size = ( size + 3 ) & ~3u;
    while ( p->roomEnd - p->roomAt < size ) {
        do {
            if ( !Module_NextRoom( p->number, p->roomEnd, &p->roomAt, &p->roomEnd ) ) {
                p->roomAt = p->roomEnd = p->place.end;
                return 0;
            }
        } while ( p->roomEnd - p->roomAt < SMALLEST_ROOM );
    }
    at = p->roomAt;
    p->roomAt += size;
    return at;
}

static int PartOf( const program_t *p, unsigned address )       // on this disc
{
    int i;

    for ( i = 0; i < p->partCount; i++ ) {
        if ( p->partner[i] >= 0 && address >= p->marks[p->partner[i]].at && address < p->marks[p->partner[i]].end ) {
            return i;
        }
    }
    return -1;
}

static int IsInTables( const program_t *p, unsigned address )
{
    return p->markCount && address >= p->marks[0].at && address < p->marks[p->markCount - 1].end;
}

// Where something of the tables has gone. 0: nowhere.
static unsigned Whither( const program_t *p, unsigned address )
{
    int         part = PartOf( p, address ), low = 0, high = p->movedCount;
    unsigned    in;

    if ( part < 0 ) {
        return 0;
    }
    while ( low < high ) {                              // the last one that begins there or before
        int mid = ( low + high ) / 2;

        if ( p->moved[mid].from <= address ) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    in = address - p->marks[p->partner[part]].at;
    return in >= HeadOf( &p->list->parts[part] ) && low ? p->moved[low - 1].to + ( address - p->moved[low - 1].from ) : p->list->parts[part].at + in;
}

static int CompareAddresses( const void *a, const void *b )
{
    const unsigned *x = a, *y = b;

    return *x < *y ? -1 : *x > *y;
}

static void CountLetters( relay_t *r, const block_t *in, unsigned at, unsigned size )
{
    for ( ; size && IsWithin( in, at, 1 ); at++, size-- ) {
        unsigned char code = in->bytes[at - in->at];

        r->letters[code / 8] |= 1 << code % 8;
    }
}

// Every text that an address of the program leads to is one by itself: from there to the next.
static void CopyTexts( relay_t *r, program_t *p )
{
    const relayWord_t   *word;
    unsigned            *targets = Need( r, calloc( MOST_TARGETS + MOST_PARTS, sizeof( *targets ) ) );
    int                 count = 0, i, k;

    p->moved = Need( r, calloc( MOST_TARGETS + MOST_PARTS, sizeof( *p->moved ) ) );
    if ( r->isWrong ) {
        free( targets );
        return;
    }
    for ( word = p->list->words; word->at; word++ ) {
        for ( k = 0; word->to < RELAY_FIRST && k < (int)word->to && count < MOST_TARGETS; k++ ) {
            unsigned    to = Word( &p->new, word->at + k * 4 );
            int         part = PartOf( p, to );

            if ( part >= 0 && to >= p->marks[p->partner[part]].at + HeadOf( &p->list->parts[part] ) ) {
                targets[count++] = to;
            }
        }
    }
    for ( i = 0; i < p->partCount; i++ ) {              // and what stands before the first of them
        if ( p->list->parts[i].texts && p->partner[i] >= 0 ) {
            targets[count++] = p->marks[p->partner[i]].at + HeadOf( &p->list->parts[i] );
        }
    }
    qsort( targets, count, sizeof( *targets ), CompareAddresses );
    for ( i = 0; i < count; i++ ) {
        const relayPart_t   *part = &p->list->parts[PartOf( p, targets[i] )];
        const mark_t        *mark = &p->marks[p->partner[part - p->list->parts]];
        unsigned            end = i + 1 < count && targets[i + 1] < mark->end ? targets[i + 1] : mark->end, to;

        if ( i + 1 < count && targets[i] == targets[i + 1] ) {
            continue;                                   // more than one address leads there
        }
        to = part->at + ( targets[i] - mark->at );
        if ( mark->end - mark->at > part->end - part->at && to + ( end - targets[i] ) > part->end ) {      // it is over the end of its place
            to = Room( p, end - targets[i] );
            r->counts->textsMoved++;
        }
        r->counts->texts++;
        CountLetters( r, &p->old, targets[i], end - targets[i] );
        if ( !to || !CopyBytes( &p->new, to, &p->old, targets[i], end - targets[i] ) ) {
            Log_Print( LOG_SYS, "%s: no room for a text of %u bytes", p->place.name, end - targets[i] );
            to = EMPTY_AT;
        }
        p->moved[p->movedCount++] = (moved_t){ targets[i], to };
    }
    free( targets );
}

// Single ones, that have no table with a mark.
static void CopySingleTexts( relay_t *r, program_t *p )
{
    const relayText_t *text;

    for ( text = p->list->texts; text->at; text++ ) {
        unsigned    from = Word( &p->new, text->at ), to = text->to, size;

        if ( !IsWithin( &p->old, from, 1 ) ) {
            continue;
        }
        size = strnlen( (const char *)p->old.bytes + ( from - p->old.at ), p->old.size - ( from - p->old.at ) ) + 1;
        r->counts->texts++;
        CountLetters( r, &p->old, from, size );
        if ( size > text->room ) {
            to = Room( p, size );
            r->counts->textsMoved++;
        }
        if ( to && CopyBytes( &p->new, to, &p->old, from, size ) ) {
            SetWord( &p->new, text->at, to );
        }
    }
}

/* ===== Texts that the American disc has at no place of their own (moretexts.h) ===== */

#define CARD_TEXTS_MARK 0x800195ACu             // of the main program: the table before that of a European disc's six
#define MAP_FILE        "\\BIN\\CDSTG.BIN;1"
#define MAP_STRIDE      0x91000
#define MAP_BYTES       0x15000                 // of them the scripts, the tables, the sounds and the program
#define MAP_AT          0x8014F000u
#define MOST_IN_ANSWER  8                       // letters

// In a script, the texts of a shop: variables 66 and 67 are the addresses of its "Yes" and "No". 0: these are something else.
static unsigned AnswerAt( const unsigned char *script, const block_t *map )
{
    unsigned at = 0x80140000u + ( script[6] | script[7] << 8 ), i;

    if ( memcmp( script, "\x08\x13\x10", 3 ) || memcmp( script + 4, "\x00\x15", 2 ) ) {        // let variable (.) be the address (..)
        return 0;
    }
    at += at < MAP_AT ? 0x10000 : 0;
    for ( i = 0; i <= MOST_IN_ANSWER && IsWithin( map, at + i, 1 ); i++ ) {
        unsigned char letter = map->bytes[at + i - map->at];

        if ( !letter ) {
            return i ? at : 0;
        }
        if ( letter <= '@' ) {
            return 0;                           // a sentence: the guild has other texts in the same two
        }
    }
    return 0;
}

// The first shop's are taken, for all have the same.
static int FindAnswers( relay_t *r, block_t *map, unsigned answers[2] )
{
    const discFile_t    *file = FindFile( r, MAP_FILE );
    unsigned            offset, i;

    for ( offset = 0; file && offset + MAP_BYTES <= (unsigned)file->size; offset += MAP_STRIDE ) {
        if ( !ReadPart( r, file, offset, map->bytes, MAP_BYTES ) ) {
            return 0;
        }
        for ( i = 0; i + 16 <= MAP_BYTES; i++ ) {
            const unsigned char *p = map->bytes + i;

            if ( p[0] == 0x08 && p[3] == 0x42 && p[11] == 0x43 && ( answers[0] = AnswerAt( p, map ) ) != 0 && ( answers[1] = AnswerAt( p + 8, map ) ) != 0 ) {
                return 1;
            }
        }
    }
    return 0;
}

static unsigned PutText( relay_t *r, program_t *p, const block_t *from, unsigned at )
{
    unsigned size, to;

    if ( !IsWithin( from, at, 1 ) ) {
        return 0;
    }
    size = strnlen( (const char *)from->bytes + ( at - from->at ), from->size - ( at - from->at ) - 1 ) + 1;
    to = Room( p, size );
    CountLetters( r, from, at, size );
    return to && CopyBytes( &p->new, to, from, at, size ) ? to : 0;
}

// A table of so many addresses that belongs to none of ours.
static int IsExtra( const program_t *p, int mark )
{
    int i;

    for ( i = 0; i < p->partCount && p->partner[i] != mark; i++ ) {
    }
    return i == p->partCount && p->marks[mark].count == MORE_OF_TABLE;
}

static void CopyMoreTexts( relay_t *r, program_t *p )
{
    block_t     map = { Need( r, malloc( MAP_BYTES ) ), MAP_AT, MAP_BYTES };
    unsigned    table = Room( p, ( 1 + MORE_TEXTS ) * 4 ), answers[2];
    int         i, k;

    if ( table != MORE_TEXTS_AT ) {
        Log_Print( LOG_SYS, "%s: the room for more texts is at 0x%08X", p->place.name, table );
    }
    if ( r->isWrong || table != MORE_TEXTS_AT ) {
        free( map.bytes );
        return;
    }
    SetWord( &p->new, table, table );
    for ( i = 0; i < p->partCount && p->list->parts[i].at != CARD_TEXTS_MARK; i++ ) {
    }
    for ( k = i < p->partCount && p->partner[i] >= 0 ? p->partner[i] + 1 : p->markCount; k < p->markCount && !IsExtra( p, k ); k++ ) {
    }
    for ( i = 0; k < p->markCount && i < MORE_OF_TABLE; i++ ) {
        SetWord( &p->new, table + 4 + i * 4, PutText( r, p, &p->old, Word( &p->old, p->marks[k].at + 4 + i * 4 ) ) );
    }
    if ( k == p->markCount ) {
        Log_Print( LOG_SYS, "%s: no more texts for the memory card's screens", p->place.name );
    }
    if ( FindAnswers( r, &map, answers ) ) {
        SetWord( &p->new, table + 4 + MORE_YES * 4, PutText( r, p, &map, answers[0] ) );
        SetWord( &p->new, table + 4 + MORE_NO * 4, PutText( r, p, &map, answers[1] ) );
    } else {
        Log_Print( LOG_SYS, "%s: no answers in the scripts of the shops", p->place.name );
    }
    free( map.bytes );
}

/* ===== The addresses ===== */

// tables: the program whose tables an address may lead into: its own, or that of the game for an overlay. NULL: none.
static void WriteWords( relay_t *r, program_t *p, const program_t *tables )
{
    const relayWord_t   *word;
    unsigned            k;

    for ( word = p->list->words; word->at; word++ ) {
        if ( word->to >= RELAY_FIRST ) {
            SetWord( &p->new, word->at, word->to );
            continue;
        }
        for ( k = 0; tables && k < word->to; k++ ) {
            unsigned was = Word( &p->new, word->at + k * 4 ), is = Whither( tables, was );

            if ( !is && was ) {
                Log_Print( LOG_SYS, "%s: the address at 0x%08X leads nowhere: 0x%08X", p->place.name, word->at + k * 4, was );
                is = IsInTables( tables, was ) ? EMPTY_AT : was;
            }
            SetWord( &p->new, word->at + k * 4, is );
        }
    }
}

/* ===== The programs ===== */

static int IsFont( const block_t *in, unsigned at )     // as in language.c: a letter for every code, and four empty rows below each
{
    int letter, row, isEmpty;

    if ( !IsWithin( in, at, 95 * 16 ) ) {
        return 0;
    }
    for ( letter = 0; letter < 95; letter++ ) {
        const unsigned char *rows = in->bytes + ( at - in->at ) + letter * 16;

        for ( row = 0, isEmpty = 1; row < 16; row++ ) {
            isEmpty &= !rows[row];
        }
        if ( isEmpty != !letter || rows[12] || rows[13] || rows[14] || rows[15] ) {
            return 0;
        }
    }
    return 1;
}

static void CopyFont( relay_t *r, program_t *p )
{
    unsigned char   *font = p->new.bytes + ( FONT_AT - p->new.at );
    unsigned        at;

    for ( at = p->old.at; at < FONT_AT + 2 * FARTHEST && !IsFont( &p->old, at ); at += 4 ) {
    }
    if ( !CopyBytes( &p->new, FONT_AT, &p->old, at, FONT_BYTES ) ) {
        Refuse( r, PORT_WORD( "This disc has no letters in %s." ), p->place.file );
        return;
    }
    Accents_MendFont( font, FONT_LETTERS, r->made );
}

static void SetNames( program_t *p )
{
    unsigned i;

    for ( i = 0; !strcmp( p->place.name, "boot" ) && i + BOOT_LETTERS <= p->new.size; i++ ) {      // of the program itself, in its list of files
        if ( !memcmp( p->new.bytes + i, EUROPEAN, strlen( EUROPEAN ) ) ) {
            memcpy( p->new.bytes + i, BOOT_NAME, BOOT_LETTERS );
        }
    }
    for ( i = 0; !strcmp( p->place.name, "ut0" ) && i < 2; i++ ) {
        unsigned to = Word( &p->new, SAVE_NAMES_AT + i * 4 ), size = strlen( saveNames[i] ) + 1;

        if ( IsWithin( &p->new, to, size ) ) {
            memcpy( p->new.bytes + ( to - p->new.at ), saveNames[i], size );
        }
    }
}

static int FindModule( const char *name, modulePlace_t *to )
{
    int number;

    for ( number = 0; Module_Place( number, to ) && strcmp( to->name, name ); number++ ) {
    }
    return number;
}

static void Convert( relay_t *r, program_t *p, const program_t *game )
{
    int isGame = !strcmp( p->place.name, "main" ), isBoot = !strcmp( p->place.name, "boot" );

    CopyParts( r, p );
    CopyPieces( r, p );
    if ( isGame ) {
        CopyMoreTexts( r, p );
    }
    if ( isGame || isBoot ) {
        CopyTexts( r, p );
    }
    if ( isGame ) {
        CopyFont( r, p );
    }
    CopySingleTexts( r, p );
    WriteWords( r, p, isGame || isBoot ? p : game );
    SetNames( p );
}

static void Forget( program_t *p )
{
    free( p->old.bytes );
    free( p->new.bytes );
    free( p->moved );
}

// One of the three programs, or an overlay that is a file of its own.
static void DoFile( relay_t *r, program_t *p, const program_t *game )
{
    int                 isBoot = !strcmp( p->place.name, "boot" );
    const discFile_t    *file = isBoot ? r->boot : FindFile( r, p->place.file );
    unsigned            head = p->place.isProgram ? HEAD_BYTES : 0, size = p->place.end - p->place.base, most;
    unsigned char       *old, *new;

    if ( !file ) {
        return;
    }
    size = head ? ( size + DATA_BYTES - 1 ) & ~( DATA_BYTES - 1u ) : size;
    most = head + size > (unsigned)file->size ? head + size : (unsigned)file->size;
    p->old.bytes = old = Need( r, calloc( most, 1 ) );
    p->new.bytes = new = Need( r, calloc( most, 1 ) );
    if ( r->isWrong || !ReadPart( r, file, 0, old, file->size ) ) {
        return;
    }
    memcpy( new, old, head );
    p->old = (block_t){ old + head, p->place.base, file->size - head };
    p->new = (block_t){ new + head, p->place.base, size };
    if ( head ) {
        block_t was = { old, 0, HEAD_BYTES }, is = { new, 0, HEAD_BYTES };

        if ( memcmp( old, "PS-X EXE", 8 ) || Word( &was, HEAD_ADDRESS ) != p->place.base ) {
            Refuse( r, PORT_WORD( "%s of this disc is no program that the port knows." ), file->name );
        }
        SetWord( &is, HEAD_ENTRY, p->place.entry );
        SetWord( &is, HEAD_ADDRESS, p->place.base );
        SetWord( &is, HEAD_SIZE, size );
    }
    if ( !r->isWrong ) {
        Convert( r, p, game );
    }
    if ( !r->isWrong ) {
        WriteFile( r, file, old, new, head + size );
    }
    p->old.bytes = NULL;                                // they are parts of these two
    p->new.bytes = NULL;
    free( old );
    free( new );
}

// An overlay in a file with many.
static void DoOverlay( relay_t *r, program_t *p, const program_t *game )
{
    const discFile_t    *file = FindFile( r, p->place.file );
    unsigned            size = ( p->place.end - p->place.base + DATA_BYTES - 1 ) & ~( DATA_BYTES - 1u );

    p->old = (block_t){ Need( r, calloc( size, 1 ) ), p->place.base, size };
    p->new = (block_t){ Need( r, calloc( size, 1 ) ), p->place.base, size };
    if ( r->isWrong || p->place.offset + size > (unsigned)file->size || !ReadPart( r, file, p->place.offset, p->old.bytes, size ) ) {
        Refuse( r, PORT_WORD( "%s of this disc is too short." ), p->place.file );
        return;
    }
    Convert( r, p, game );
    if ( !r->isWrong ) {
        WritePart( r, file->sector + p->place.offset / DATA_BYTES, p->old.bytes, p->new.bytes, size );
    }
}

/* ===== The maps ===== */

#define MAP_ENTRY       0x0                     // the head of the program
#define MAP_LOADED      0xC
#define MAP_LOADED_AT   0x40
#define MAP_TABLES      0x40
#define MAP_TABLE_COUNT 18
#define RECORDS         15                      // of the tables: a variable of the program (mapRecs)
#define SOUND_OFFSETS   16                      // of the tables: words, and -1 behind the last one, of what is in the next
#define SOUND_DATA      17
#define MOST_SOUNDS     32
#define MOST_TEXTS_FIRST 0x200                  // bytes
#define OP_CALL_CODE    0x18                    // a command: call a function of the map's program

// Where the program begins, as an address of ours. Most have code or texts of their own there; in a few a text comes first, that only the program's data leads to.
static unsigned FindFirst( const modulePlace_t *place, const block_t *old, int shift )
{
    unsigned    first = place->ranges[0].from, least = first, at;

    for ( at = first; at < place->end; at += 4 ) {
        unsigned to = Word( old, at + shift ) - shift;

        if ( to < least && to >= first - MOST_TEXTS_FIRST ) {
            least = to;
        }
    }
    return least & ~3u;
}

typedef struct { unsigned offset, at; } sound_t;        // a word of the list, and where that is

static int CompareSounds( const void *a, const void *b )
{
    const sound_t *x = a, *y = b;

    return x->offset < y->offset ? -1 : x->offset > y->offset;
}

// What stands where the program belongs goes to the end of the map's room, behind the program's variables, the last sound first. "front": the end of what stands
// before the program; "limit": where that has to end. Two maps have small tables behind their sounds, which go along.
static void MoveSounds( relay_t *r, const modulePlace_t *place, block_t *map, const block_t *old, unsigned front, unsigned limit )
{
    unsigned    list = Word( old, MAP_AT + MAP_TABLES + SOUND_OFFSETS * 4 ), data = Word( old, MAP_AT + MAP_TABLES + SOUND_DATA * 4 );
    unsigned    free = MAP_AT + MAP_BYTES, least = place->clearTo > place->end ? place->clearTo : place->end;
    sound_t     sounds[MOST_SOUNDS];
    int         count = 0, i;

    while ( count < MOST_SOUNDS && IsWithin( old, list + count * 4, 4 ) && Word( old, list + count * 4 ) != 0xFFFFFFFFu ) {
        sounds[count] = (sound_t){ Word( old, list + count * 4 ), list + count * 4 };
        count++;
    }
    qsort( sounds, count, sizeof( *sounds ), CompareSounds );
    while ( front > limit && count ) {
        const sound_t   *last = &sounds[--count];
        unsigned        from = data + last->offset, to = ( free - ( front - from ) ) & ~3u;

        if ( from >= front || to < least || to > free || !CopyBytes( map, to, old, from, front - from ) ) {
            break;
        }
        SetWord( map, last->at, to - data );
        for ( i = 0; i < SOUND_OFFSETS; i++ ) {
            unsigned table = Word( old, MAP_AT + MAP_TABLES + i * 4 );

            if ( table >= from && table < front ) {
                SetWord( map, MAP_AT + MAP_TABLES + i * 4, table - from + to );
            }
        }
        free = to;
        front = from;
        r->counts->soundsMoved++;
    }
    if ( front > limit ) {
        Log_Print( LOG_SYS, "%s: %u bytes of the map stand where its program belongs", place->name, front - limit );
        r->counts->mapsTooLong++;
    }
}

static void DoMap( relay_t *r, const discFile_t *file, int number, const modulePlace_t *place, unsigned char *oldBytes, unsigned char *newBytes )
{
    const block_t   old = { oldBytes, MAP_AT, MAP_BYTES };
    block_t         new = { newBytes, MAP_AT, MAP_BYTES };
    unsigned        first, at, top = MAP_AT + MAP_BYTES, end;
    int             shift, i;

    if ( place->offset + MAP_BYTES > (unsigned)file->size || !ReadPart( r, file, place->offset, oldBytes, MAP_BYTES ) ) {
        Refuse( r, PORT_WORD( "%s of this disc is too short." ), place->file );
        return;
    }
    r->counts->maps++;
    shift = Word( &old, MAP_AT + MAP_ENTRY ) - place->entry;
    if ( !shift ) {
        return;
    }
    if ( shift % 4 || shift < -FARTHEST || shift > FARTHEST ) {
        Log_Print( LOG_SYS, "%s begins at 0x%08X, %d bytes from its place", place->name, Word( &old, MAP_AT + MAP_ENTRY ), shift );
        Refuse( r, PORT_WORD( "%s of this disc has a map that the port does not know." ), place->file );
        return;
    }
    r->counts->mapsChanged++;
    first = FindFirst( place, &old, shift );
    end = MAP_AT + MAP_LOADED_AT + Word( &old, MAP_AT + MAP_LOADED );      // behind the program there is what was left in the makers' buffer
    memcpy( newBytes, oldBytes, MAP_BYTES );
    memset( newBytes + ( first + ( shift < 0 ? shift : 0 ) - MAP_AT ), 0, top - first - ( shift < 0 ? shift : 0 ) );
    if ( shift > 0 ) {
        MoveSounds( r, place, &new, &old, first + shift, first );
    }
    for ( i = 0, at = first; at < place->end; at += 4 ) {       // the program: its data. Of the code nothing is needed (modules.c)
        unsigned word = Word( &old, at + shift );

        while ( place->ranges[i].kind && place->ranges[i].to <= at ) {
            i++;
        }
        if ( place->ranges[i].kind && place->ranges[i].from <= at ) {
            continue;
        }
        SetWord( &new, at, at + shift >= end ? 0 : word >= first + shift && word < top ? word - shift : word );
    }
    for ( i = 0; i < MAP_TABLE_COUNT; i++ ) {
        unsigned table = Word( &old, MAP_AT + MAP_TABLES + i * 4 );

        if ( table >= first + shift && table < top ) {
            SetWord( &new, MAP_AT + MAP_TABLES + i * 4, table - shift );
        }
    }
    if ( Word( &new, MAP_AT + MAP_TABLES + RECORDS * 4 ) ) {        // on a multiple of 8 in both, so it can be 4 more or less than "shift" away
        SetWord( &new, MAP_AT + MAP_TABLES + RECORDS * 4, place->records );
    }
    for ( at = MAP_AT + MAP_TABLES + MAP_TABLE_COUNT * 4; at + 5 <= first + ( shift < 0 ? shift : 0 ); at++ ) {     // the scripts call functions of it
        const unsigned char *p = oldBytes + ( at - MAP_AT );
        unsigned            to = p[1] | p[2] << 8 | p[3] << 16 | (unsigned)p[4] << 24;

        if ( p[0] == OP_CALL_CODE && to >= first + shift && to < top && Module_IsStart( number, to - shift ) ) {
            unsigned is = to - shift;

            memcpy( newBytes + ( at + 1 - MAP_AT ), &is, 4 );
            r->counts->calls++;
        }
    }
    SetWord( &new, MAP_AT + MAP_ENTRY, place->entry );
    SetWord( &new, MAP_AT + MAP_LOADED, ( place->end - MAP_AT - MAP_LOADED_AT + DATA_BYTES - 1 ) & ~( DATA_BYTES - 1u ) );
    WritePart( r, file->sector + place->offset / DATA_BYTES, oldBytes, newBytes, MAP_BYTES );
}

static void DoMaps( relay_t *r )
{
    const discFile_t    *file = FindFile( r, MAP_FILE );
    unsigned char       *old = Need( r, malloc( MAP_BYTES ) ), *new = Need( r, malloc( MAP_BYTES ) );
    modulePlace_t       place;
    int                 i;

    for ( i = 0; !r->isWrong && Module_Place( i, &place ); i++ ) {
        if ( !strcmp( place.file, MAP_FILE ) ) {
            DoMap( r, file, i, &place, old, new );
        }
    }
    free( old );
    free( new );
}

/* ===== All of it ===== */

static int ComparePieces( const void *a, const void *b )
{
    const piece_t *x = a, *y = b;

    return x->at < y->at ? -1 : x->at > y->at;
}

int Relay_Make( const discList_t *from, const discFile_t *boot, unsigned imageSectors, relayRead_t read, layer_t *to, unsigned *sectors, relayCounts_t *counts,
                char *why, int size )
{
    relay_t             r = { .from = from, .boot = boot, .read = read, .to = to, .sectors = imageSectors, .counts = counts, .why = why, .size = size };
    const relayModule_t *list;
    program_t           *game = Need( &r, calloc( 2, sizeof( *game ) ) );      // its tables are wanted for every overlay
    int                 i;

    memset( counts, 0, sizeof( *counts ) );
    for ( list = relayModules; list->name && !r.isWrong; list++ ) {
        program_t *p = list == relayModules ? game : game + 1;

        memset( p, 0, sizeof( *p ) );
        p->list = list;
        p->number = FindModule( list->name, &p->place );
        p->roomAt = p->roomEnd = p->place.base;
        if ( p->place.isProgram || !strcmp( list->name, "ut0" ) ) {
            DoFile( &r, p, p->place.isProgram ? NULL : game );
        } else {
            DoOverlay( &r, p, game );
        }
        if ( p != game ) {
            Forget( p );
        }
    }
    if ( game ) {
        Forget( game );
        free( game );
    }
    if ( !r.isWrong ) {
        DoMaps( &r );
    }
    for ( i = 0; i < (int)sizeof( counts->letters ); i++ ) {
        counts->letters[i] = r.letters[i] & r.made[i];
    }
    if ( to->pieces.count ) {
        qsort( to->pieces.list, to->pieces.count, sizeof( *to->pieces.list ), ComparePieces );
    }
    if ( to->pieces.isFull || ( !r.isWrong && Layer_AddMemory( to, r.store, r.used ) != 0 ) ) {
        Need( &r, NULL );
    }
    if ( r.isWrong ) {
        if ( !to->storeCount ) {
            free( r.store );
        }
        Layer_Free( to );
        return 0;
    }
    *sectors = r.sectors;
    return 1;
}
