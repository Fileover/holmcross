// makelayout.c -- writes port/sys/relaylist.c from the finished matching build: how the data of the American disc is laid out
//
//   makelayout <module>...  > port/sys/relaylist.c        (make -C port layout; make -C port check-layout compares)
//
// With it a European disc can be laid out as the American one (port/sys/relay.c). The list has addresses, sizes, and sums of a few words each, by which the
// same data is found in another program: nothing of what the game holds at those addresses. Which words are addresses is seen from what they hold.
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symbols.h"
#include "../sys/relay.h"

#define FIRST_ADDRESS   0x80010000u
#define LAST_ADDRESS    0x80200000u

static module_t         module, mainModule;
static const char       *elf;                           // of "module"
static unsigned         base;                           // its first address

/* ===== What cannot be seen ===== */

typedef struct { const char *module; unsigned from, to; } area_t;

// The areas with marks: tables with the texts that they lead to, and pictures.
static const area_t marked[] = {
    { "main", 0x80011420, 0x80011498 }, { "main", 0x80011A90, 0x8001E50C }, { "boot", 0x8001142C, 0x80018B00 }, { "opening", 0x80140000, 0x80142094 }
};

// Smaller gaps between two functions of a library have a word or two that nobody reads.
#define SMALLEST_PIECE  12

// Numbers that look like addresses: pictures, and tables that hold nothing but numbers.
static const area_t numbers[] = {
    { "main", 0x800173E4, 0x80017900 }, { "main", 0x80019B34, 0x80019B7C }, { "boot", 0x80011740, 0x80018B00 }, { "opening", 0x80140004, 0x80142064 }
};

// Addresses in a buffer for a file, which is another file on another disc.
static const area_t inFiles[] = { { "opening", 0x80142068, 0x80142084 } };

// Texts without a name of their own: only addresses lead to them.
static const area_t texts[] = { { "ut0", 0x801B0000, 0x801B0354 } };

// The names of the saves: the port has the American ones itself (relay.c).
static const area_t saveNames[] = { { "ut0", 0x801BE37C, 0x801BE384 } };

// Where another program has more or less than the American one between two things.
static const struct { const char *module; unsigned at; } cuts[] = {
    { "main", 0x800D2540 }, { "ut0", 0x801BE37C }, { "ut0", 0x801BE384 }
};

// The libraries' data that the port reads all the same: kinds of echo (port/psyq/libsnd.c), arc tangents (libgte.c), and for a test the tables for films
// (port/sys/filmtwins.c).
static const area_t alsoRead[] = {
    { "main", 0x800CFE44, 0x800D0648 }, { "opening", 0x80165678, 0x8016577C }
};

#define IN( list, addr )    IsIn( list, sizeof( list ) / sizeof( ( list )[0] ), addr )

static int IsIn( const area_t *list, int count, unsigned addr )
{
    int i;

    for ( i = 0; i < count && ( strcmp( list[i].module, module.name ) || addr < list[i].from || addr >= list[i].to ); i++ ) {
    }
    return i < count;
}

static int IsCut( unsigned addr )
{
    int i;

    for ( i = 0; i < (int)( sizeof( cuts ) / sizeof( cuts[0] ) ); i++ ) {
        if ( !strcmp( cuts[i].module, module.name ) && cuts[i].at == addr ) {
            return 1;
        }
    }
    return 0;
}

/* ===== The program ===== */

static const unsigned char *Bytes( unsigned addr )
{
    const Elf32_Ehdr    *eh = (const Elf32_Ehdr *)elf;
    const Elf32_Shdr    *sh = (const Elf32_Shdr *)( elf + eh->e_shoff );
    const char          *names = elf + sh[eh->e_shstrndx].sh_offset;
    int                 i;

    for ( i = 0; i < eh->e_shnum; i++ ) {
        if ( sh[i].sh_type == SHT_PROGBITS && ( sh[i].sh_flags & SHF_ALLOC ) && strcmp( names + sh[i].sh_name, ".exe_padding" )
             && addr >= sh[i].sh_addr && addr + 4 <= sh[i].sh_addr + sh[i].sh_size ) {
            return (const unsigned char *)elf + sh[i].sh_offset + ( addr - sh[i].sh_addr );
        }
    }
    return NULL;
}

static unsigned Word( unsigned addr )
{
    const unsigned char *at = Bytes( addr );

    return at ? at[0] | at[1] << 8 | at[2] << 16 | (unsigned)at[3] << 24 : 0;
}

static int IsMark( unsigned addr )
{
    return Word( addr ) == addr;
}

static int IsFunction( const module_t *of, unsigned addr )
{
    int i;

    for ( i = 0; i < of->count; i++ ) {
        if ( of->syms[i].isOwn && of->syms[i].isFunc && of->syms[i].addr == addr ) {
            return 1;
        }
    }
    return 0;
}

static int KindAt( const module_t *of, unsigned addr )
{
    int i;

    for ( i = 0; i < of->rangeCount && !( addr >= of->ranges[i].from && addr < of->ranges[i].to ); i++ ) {
    }
    return i < of->rangeCount ? of->ranges[i].kind : 0;
}

static int IsTable( unsigned addr )
{
    const area_t *tables = !strcmp( module.name, "boot" ) ? &marked[2] : &marked[1];

    return addr >= tables->from && addr < tables->to && strcmp( module.name, "opening" );
}

static int IsAddress( unsigned at )
{
    unsigned        to = Word( at );
    const module_t  *whose = strcmp( module.name, "boot" ) && strcmp( module.name, "opening" ) && !( to >= base && to < module.end ) ? &mainModule : &module;

    if ( to < FIRST_ADDRESS || to >= LAST_ADDRESS || IN( numbers, at ) || IsMark( at ) ) {
        return 0;
    }
    if ( KindAt( whose, to ) == RANGE_CODE && !IN( inFiles, at ) ) {
        return IsFunction( whose, to );
    }
    return 1;
}

/* ===== The list ===== */

static int IsData( unsigned addr )
{
    return !KindAt( &module, addr ) || IN( alsoRead, addr );
}

// The first text behind a mark: before it there are only addresses.
static unsigned FirstText( unsigned mark, unsigned end )
{
    unsigned    at, first = end;
    int         i;

    for ( at = base; at + 4 <= module.end; at += 4 ) {
        unsigned to = Word( at );

        if ( to > mark + 4 && to < first && IsData( at ) && IsAddress( at ) ) {
            first = to;
        }
    }
    for ( i = 0, at = mark + 4; at + 4 <= first; at += 4 ) {
        i += !IsAddress( at );
    }
    // the scripts of the program itself have a table of numbers before them, and the files of the first program are addresses and numbers in turn
    return first < end && ( !i || mark == 0x80019B7C || mark == 0x800114AC ) ? first : 0;
}

static void WriteParts( void )
{
    unsigned    at, next, i;
    int         k;

    printf( "static const relayPart_t %sParts[] = {\n", module.name );
    for ( k = 0; k < (int)( sizeof( marked ) / sizeof( marked[0] ) ); k++ ) {
        if ( strcmp( marked[k].module, module.name ) ) {
            continue;
        }
        for ( at = marked[k].from; at < marked[k].to; at = next ) {
            unsigned    text;
            int         count = 0;

            if ( !IsMark( at ) ) {
                Die( "%s has no mark at 0x%x", module.name, at );
            }
            for ( next = at + 4; next < marked[k].to && !IsMark( next ); next += 4 ) {
            }
            for ( i = at + 4; i + 4 <= module.end && !IsMark( i ) && Word( i ) >= base && Word( i ) < module.end; i += 4 ) {
                count++;
            }
            text = FirstText( at, next );
            for ( i = next; !strcmp( module.name, "opening" ) && next == marked[k].to && i + 4 <= module.end && !IsMark( i ); i += 4 ) {
            }
            if ( i > next && i + 4 <= module.end ) {        // what stands behind it, to the next mark, is no part of it, but tells it from others
                text = next;
                next = i;
            }
            printf( "    { 0x%X, 0x%X, 0x%X, %d },\n", at, next, text, count );
        }
    }
    printf( "    { 0 }\n};\n\n" );
}

unsigned Relay_Add( unsigned sum, unsigned word )       // as in relay.c
{
    return ( sum ^ word ) * 0x01000193u ^ sum >> 15;
}

// Whether so many words are enough to know a place by.
static int IsTelling( unsigned at, int words )
{
    int i, k, different = 0;

    for ( i = 0; i < words; i++ ) {
        unsigned word = Word( at + i * 4 );
        int      isNew = word && !IsAddress( at + i * 4 ) && !IsMark( at + i * 4 );

        for ( k = 0; isNew && k < i; k++ ) {
            isNew = Word( at + k * 4 ) != word;
        }
        different += isNew;
    }
    return different >= 4;
}

static unsigned SumOf( unsigned at, int words )
{
    unsigned    sum = 0;
    int         i;

    for ( i = 0; i < words; i++ ) {
        sum = Relay_Add( sum, IsAddress( at + i * 4 ) || IsMark( at + i * 4 ) ? RELAY_ADDRESS : Word( at + i * 4 ) );
    }
    return sum;
}

typedef struct { unsigned from, to; relayAnchor_t anchors[RELAY_ANCHORS]; int count; } found_t;

static void FindAnchors( found_t *of )
{
    int         words = ( of->to - of->from ) / 4, most = words / RELAY_WORDS, i, k;

    of->count = 0;
    for ( i = 0; i < RELAY_ANCHORS; i++ ) {             // the first that is telling in each eighth
        for ( k = most * i / RELAY_ANCHORS; k < most * ( i + 1 ) / RELAY_ANCHORS; k++ ) {
            unsigned at = of->from + k * RELAY_WORDS * 4;

            if ( IsTelling( at, RELAY_WORDS ) ) {
                of->anchors[of->count++] = (relayAnchor_t){ at, RELAY_WORDS, SumOf( at, RELAY_WORDS ) };
                break;
            }
        }
    }
    if ( !of->count ) {                                 // it is small, or has little in it: then the nearest place counts
        words = words < RELAY_WORDS ? words : RELAY_WORDS;
        of->anchors[of->count++] = (relayAnchor_t){ of->from, words, SumOf( of->from, words ) };
    }
}

static int IsNothing( const found_t *of )               // a gap, or something that begins as zeros
{
    unsigned at;

    for ( at = of->from; at < of->to && !Word( at ); at += 4 ) {
    }
    return at == of->to || of->to - of->from < SMALLEST_PIECE;
}

static int IsForPieces( unsigned at )
{
    return Bytes( at ) && IsData( at ) && !IN( marked, at ) && !IN( texts, at ) && !IN( saveNames, at ) && !( !strcmp( module.name, "main" ) && at >= 0x8001F10C && at < 0x80020910 );
}

static void WritePieces( void )
{
    static found_t  pieces[2000];
    int             count = 0, i, k;
    unsigned        at;

    for ( at = base; at + 4 <= module.end; at += 4 ) {
        if ( !IsForPieces( at ) ) {
            continue;
        }
        if ( count && pieces[count - 1].to == at && !IsCut( at ) ) {
            pieces[count - 1].to = at + 4;
        } else {
            count -= count && IsNothing( &pieces[count - 1] );
            pieces[count++] = (found_t){ at, at + 4 };
        }
    }
    count -= count && IsNothing( &pieces[count - 1] );
    printf( "static const relayPiece_t %sPieces[] = {\n", module.name );
    for ( i = 0; i < count; i++ ) {
        FindAnchors( &pieces[i] );
        while ( i == count - 1 && !strncmp( module.name, "cd", 2 ) && !Word( pieces[i].to - 4 ) ) {     // an overlay's variables: the European ones are not in the
            pieces[i].to -= 4;                                                                          // file, and something else may stand there
        }
        printf( "    { 0x%X, 0x%X, %d },\n", pieces[i].from, pieces[i].to, pieces[i].count );
    }
    printf( "    { 0 }\n};\n\nstatic const relayAnchor_t %sAnchors[] = {\n", module.name );
    for ( i = 0; i < count; i++ ) {
        for ( k = 0; k < pieces[i].count; k++ ) {
            printf( "    { 0x%X, %d, 0x%08X },\n", pieces[i].anchors[k].at, pieces[i].anchors[k].words, pieces[i].anchors[k].sum );
        }
    }
    printf( "    { 0 }\n};\n\n" );
}

static int IsText( unsigned at )
{
    unsigned to = Word( at );

    return ( IN( texts, to ) || ( to >= base && to < module.end && KindAt( &module, to ) == RANGE_FIXED ) ) && !IN( saveNames, at ) && !IN( inFiles, at );
}

static int LeadsThere( unsigned at )                    // where, the other disc has to say
{
    return IsTable( Word( at ) ) || IN( inFiles, at );
}

static int CompareTargets( const void *a, const void *b )
{
    const unsigned *x = a, *y = b;

    return *x < *y ? -1 : *x > *y;
}

static void WriteWords( void )
{
    static unsigned targets[10000];
    int             count = 0, i, onLine = 0;
    unsigned        at, next;

    printf( "static const relayWord_t %sWords[] = {", module.name );
    for ( at = base; at + 4 <= module.end; at = next ) {
        next = at + 4;
        if ( IsData( at ) && IsMark( at ) && !IN( marked, at ) ) {
            printf( "%s{ 0x%X, 0x%X },", onLine++ % 6 ? " " : "\n    ", at, at );
            continue;
        }
        if ( !IsData( at ) || !IsAddress( at ) ) {
            continue;
        }
        if ( IsText( at ) ) {
            targets[count++] = Word( at );
            continue;
        }
        while ( LeadsThere( at ) && next + 4 <= module.end && IsData( next ) && IsAddress( next ) && LeadsThere( next ) && !IsText( next ) ) {
            next += 4;
        }
        printf( "%s{ 0x%X, 0x%X },", onLine++ % 6 ? " " : "\n    ", at, LeadsThere( at ) ? ( next - at ) / 4 : Word( at ) );
    }
    printf( "\n    { 0 }\n};\n\nstatic const relayText_t %sTexts[] = {\n", module.name );
    qsort( targets, count, sizeof( targets[0] ), CompareTargets );
    for ( at = base; at + 4 <= module.end; at += 4 ) {
        unsigned to = Word( at ), end;

        if ( !IsData( at ) || !IsAddress( at ) || !IsText( at ) ) {
            continue;
        }
        end = ( to + strlen( (const char *)Bytes( to & ~3u ) + ( to & 3 ) ) + 4 ) & ~3u;
        for ( i = 0; i < count; i++ ) {
            end = targets[i] > to && targets[i] < end ? targets[i] : end;
        }
        printf( "    { 0x%X, 0x%X, %u },\n", at, to, end - to );
    }
    printf( "    { 0 }\n};\n\n" );
}

// Behind some overlays there is a part of an earlier one, which the makers' tool left there. The matching build knows where in those of CDEF.BIN; in those of
// CDGD.BIN it begins behind the last variable with a name.
static unsigned EndOfData( void )
{
    const Elf32_Ehdr    *eh = (const Elf32_Ehdr *)elf;
    const Elf32_Shdr    *sh = (const Elf32_Shdr *)( elf + eh->e_shoff );
    unsigned            end = module.end;
    int                 i;

    for ( i = 0; i < eh->e_shnum; i++ ) {
        const Elf32_Sym *sym = (const Elf32_Sym *)( elf + sh[i].sh_offset ), *last = sym + sh[i].sh_size / sizeof( *sym );

        for ( ; sh[i].sh_type == SHT_SYMTAB && sym < last; sym++ ) {
            if ( strstr( elf + sh[sh[i].sh_link].sh_offset + sym->st_name, "stale_bin_start" ) ) {
                end = sym->st_value;
            }
        }
    }
    if ( !strncmp( module.name, "cdgd", 4 ) ) {
        for ( i = 0, end = base; i < module.count; i++ ) {
            const symbol_t *sym = &module.syms[i];

            if ( sym->isOwn && !sym->isFunc && strncmp( sym->name, "D_", 2 ) && sym->addr + sym->size > end ) {
                end = ( sym->addr + sym->size + 3 ) & ~3u;
            }
        }
    }
    return end;
}

static void Load( const char *name )
{
    char        path[64];
    const char  *file;
    unsigned    offset;

    LoadModule( &module, name );
    DiscPlace( name, &file, &offset, &base );
    snprintf( path, sizeof( path ), "build/%s.elf", name );
    elf = ReadFile( path, NULL );
    module.end = EndOfData();
}

// The names that a save has. Each has an icon in front.
#define SPELL_NAMES 0x80016524
#define ARM_NAME    0x80015DEC                      // the last address in armNames
#define ARM_END     0x80015E48

static unsigned SumOfName( unsigned at )
{
    const char  *name = (const char *)Bytes( at & ~3u ) + at % 4 + 1;
    unsigned    sum = 0;

    while ( *name ) {
        sum = Relay_Add( sum, (unsigned char)*name++ );
    }
    return sum;
}

static void WriteNames( void )
{
    unsigned    arm;
    int         i;

    Load( "main" );
    arm = Word( ARM_NAME );
    printf( "/* ===== The names that a save has ===== */\n\nconst relayNames_t relayNames = {\n    {\n" );
    for ( i = 0; i < RELAY_SPELLS; i++ ) {
        unsigned at = Word( SPELL_NAMES + i * 4 );

        printf( "%s{ %u, 0x%08X },%s", i % 4 ? " " : "        ", Word( SPELL_NAMES + i * 4 + 4 ) - at, SumOfName( at ), i % 4 == 3 ? "\n" : "" );
    }
    printf( "    },\n    { %u, 0x%08X }\n};\n\n", ARM_END - arm, SumOfName( arm ) );
}

int main( int argc, char **argv )
{
    int i;

    LoadModule( &mainModule, "main" );
    printf( "// relaylist.c -- how the data of the American disc is laid out, to lay out a European one alike (relay.h)\n//\n"
            "// Made from the finished matching build by \"make -C port layout\"; do not edit it. Addresses, sizes, and sums to find the same data by, and nothing of what the\n"
            "// game has at those addresses.\n#include \"relay.h\"\n\n" );
    for ( i = 1; i < argc; i++ ) {
        Load( argv[i] );
        printf( "/* ===== %s ===== */\n\n", module.name );
        WriteParts();
        WritePieces();
        WriteWords();
    }
    WriteNames();
    printf( "const relayModule_t relayModules[] = {\n" );
    for ( i = 1; i < argc; i++ ) {
        printf( "    { \"%s\", %sParts, %sPieces, %sAnchors, %sWords, %sTexts },\n", argv[i], argv[i], argv[i], argv[i], argv[i], argv[i] );
    }
    printf( "    { 0 }\n};\n" );
    return 0;
}
