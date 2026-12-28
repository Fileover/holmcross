// modcompare.h -- which bytes two discs have others, sector by sector (modcompare.c)
#ifndef SYS_MODCOMPARE_H
#define SYS_MODCOMPARE_H

#include "layer.h"

#define FORM_AT             18                  // in a raw sector: what kind it is
#define FORM_2              0x20                // with more data, and no check bytes but four
#define MOST_COMPARED       200000000           // bytes that a mod brings: more are not compared

struct content_s;

typedef struct {
    int             (*old)( unsigned at, void *to, unsigned size );
    int             (*new)( const layer_t *of, unsigned at, void *to, unsigned size );
    const layer_t   *from;                      // "new" is read through it, and what is kept are pieces of it...
    layer_t         *copies;                    // ...or, with this, copies of the bytes: its only store. The caller frees it
    const pieces_t  *where;                     // settled: only sectors with one of these are looked at
    unsigned        sectors;                    // and only so many

    pieces_t        kept;                       // out: the bytes that are others, without heads and check bytes
    int             otherHeads, goodSums, badSums;      // sectors: with another beginning, with other check bytes that are right or wrong
    int             noMemory;
    unsigned        room;                       // of the copies
} compare_t;

unsigned Compare_Bytes( const compare_t *of );  // how many there are to look at
int  Compare_All( compare_t *c );               // 0: something cannot be read, or noMemory
void Compare_Keep( compare_t *c, unsigned first, unsigned last );       // whatever "from" has between these places
int  Compare_IsForThis( struct content_s *of, const compare_t *c );     // 0, and the content says why: it was not made for this disc

extern const unsigned char syncBytes[12];       // a raw sector begins with these

#endif
