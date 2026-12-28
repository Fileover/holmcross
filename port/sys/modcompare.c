// modcompare.c -- what of a mod is really another byte (modcompare.h)
//
// What a patch does to a sector's first 16 bytes and to its check bytes at the end is left out: nothing in the port reads them. But they say something: a patch
// that writes check bytes that do not belong to the data was not made for this disc.
#include <stdlib.h>
#include <string.h>
#include "disc.h"
#include "modcompare.h"
#include "mods.h"
#include "../include/portwords.h"

#define MANY_PIECES         ( MOST_PIECES / 2 ) // from then on a sector's bytes are not told apart any more
#define DATA_END            2072                // of an ordinary sector
#define DATA_END_2          2348
#define BATCH               32                  // sectors read at once

const unsigned char syncBytes[12] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };

static unsigned CheckSum( const unsigned char *data, int size )
{
    static unsigned table[256];
    unsigned        sum = 0;
    int             i, k;

    if ( !table[1] ) {
        for ( i = 0; i < 256; i++ ) {
            unsigned value = i;

            for ( k = 0; k < 8; k++ ) {
                value = value >> 1 ^ ( value & 1 ? 0xD8018001 : 0 );
            }
            table[i] = value;
        }
    }
    while ( size-- ) {
        sum = sum >> 8 ^ table[( sum ^ *data++ ) & 255];
    }
    return sum;
}

void Compare_Keep( compare_t *c, unsigned first, unsigned last )
{
    const pieces_t  *in = &c->from->pieces;
    unsigned        i;

    for ( i = Pieces_Find( in, first ); i < in->count && in->list[i].at < last; i++ ) {
        const piece_t   *p = &in->list[i];
        unsigned        from = p->at > first ? p->at : first, to = p->at + p->size < last ? p->at + p->size : last;

        Pieces_Add( &c->kept, from, to - from, p->kind, p->store, p->kind == FROM_BYTE ? p->from : p->from + ( from - p->at ) );
    }
}

// These bytes themselves.
static void Copy( compare_t *c, unsigned at, const unsigned char *bytes, unsigned size )
{
    store_t         *to = c->copies->stores;
    unsigned char   *more;

    if ( to->size + size > c->room ) {
        c->room = c->room ? c->room * 2 : 0x100000;
        more = c->room <= MOST_UNPACKED ? realloc( to->bytes, c->room ) : NULL;
        if ( !more ) {
            c->noMemory = 1;
            return;
        }
        to->bytes = more;
    }
    memcpy( to->bytes + to->size, bytes, size );
    Pieces_Add( &c->kept, at, size, FROM_STORE, 0, to->size );
    to->size += size;
}

static void KeepBytes( compare_t *c, unsigned at, const unsigned char *new, int first, int end )
{
    if ( !c->copies ) {
        Compare_Keep( c, at + first, at + end );
    } else if ( !c->noMemory ) {
        Copy( c, at + first, new + first, end - first );
    }
}

static void CompareSector( compare_t *c, unsigned at, const unsigned char *old, const unsigned char *new )
{
    int end = old[FORM_AT] & FORM_2 ? DATA_END_2 : DATA_END, i, first;

    if ( !memcmp( old, new, RAW_BYTES ) ) {
        return;
    }
    c->otherHeads += memcmp( old, new, sizeof( syncBytes ) ) != 0;
    if ( memcmp( old + end, new + end, 4 ) ) {
        unsigned sum = new[end] | new[end + 1] << 8 | new[end + 2] << 16 | (unsigned)new[end + 3] << 24;

        if ( sum == CheckSum( new + 16, end - 16 ) || ( !sum && end == DATA_END_2 ) ) {
            c->goodSums++;
        } else {
            c->badSums++;
        }
    }
    if ( c->kept.count > MANY_PIECES ) {
        KeepBytes( c, at, new, 16, end );
        return;
    }
    for ( i = 16; i < end; i++ ) {
        if ( old[i] == new[i] ) {
            continue;
        }
        for ( first = i; i < end && old[i] != new[i]; i++ ) {
        }
        KeepBytes( c, at, new, first, i );
    }
}

unsigned Compare_Bytes( const compare_t *of )
{
    unsigned i, bytes = 0;

    for ( i = 0; i < of->where->count; i++ ) {
        unsigned size = of->where->list[i].at / RAW_BYTES < of->sectors ? of->where->list[i].size : 0;

        bytes = size < 0xFFFFFFFF - bytes ? bytes + size : 0xFFFFFFFF;
    }
    return bytes;
}

int Compare_All( compare_t *c )
{
    const pieces_t  *in = c->where;
    unsigned char   *old = malloc( BATCH * RAW_BYTES ), *new = malloc( BATCH * RAW_BYTES );
    unsigned        i, k, sector = 0, count;
    int             done;

    c->noMemory |= !old || !new || ( c->copies && Layer_AddMemory( c->copies, NULL, 0 ) != 0 );
    done = !c->noMemory;
    for ( i = 0; i < in->count && done; ) {
        const piece_t *p = &in->list[i];

        sector = p->at / RAW_BYTES > sector ? p->at / RAW_BYTES : sector;
        if ( sector >= c->sectors ) {
            break;
        }
        for ( count = 1, k = i; count < BATCH && sector + count < c->sectors; count++ ) {       // as long as every sector has something
            while ( k < in->count && in->list[k].at + in->list[k].size <= ( sector + count ) * RAW_BYTES ) {
                k++;
            }
            if ( k == in->count || in->list[k].at >= ( sector + count + 1 ) * RAW_BYTES ) {
                break;
            }
        }
        done = c->old( sector * RAW_BYTES, old, count * RAW_BYTES ) && c->new( c->from, sector * RAW_BYTES, new, count * RAW_BYTES );
        for ( k = 0; k < count && done; k++ ) {
            CompareSector( c, ( sector + k ) * RAW_BYTES, old + k * RAW_BYTES, new + k * RAW_BYTES );
        }
        done = done && !c->noMemory;
        sector += count;
        while ( i < in->count && in->list[i].at + in->list[i].size <= sector * RAW_BYTES ) {
            i++;
        }
    }
    free( old );
    free( new );
    return done;
}

int Compare_IsForThis( content_t *of, const compare_t *c )
{
    if ( c->otherHeads ) {
        return Content_Refuse( of, PORT_WORD( "It was made for another kind of disc image, or for another disc: nothing would be in its place." ) );
    }
    if ( c->badSums && !c->goodSums ) {
        return Content_Refuse( of, PORT_WORD( "It was made for another disc: with what this one has, its check sums come out wrong." ) );
    }
    return 1;
}
