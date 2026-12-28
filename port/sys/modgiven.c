// modgiven.c -- a patch for the whole of a European disc: put over the player's image first, and then the disc is laid out anew with it
//
// The game sees a European disc as one like the American (relay.c), and a patch that was made for the player's image knows nothing of that: it changes the disc's own
// programs, where everything stands elsewhere. So the disc is laid out a second time with the patch in it, and what then is another byte than without it is what
// the mod does. From there on it is a mod like any other: it is looked at, summed up and put in force as they are.
//
// What such a patch does to machine code is lost, as with every mod, but here it is not told: the code is not laid out at all. A patch of the texts,
// the letters, the pictures or the maps comes through, also one with longer or shorter texts, for these are found by the disc's own addresses.
#include <stdlib.h>
#include <string.h>
#include "disc.h"
#include "modcompare.h"
#include "mods.h"
#include "../include/portwords.h"

// Both in one: "above" wins. The stores stay theirs.
static int Stack( const layer_t *below, const layer_t *above, layer_t *to )
{
    pieces_t    more = {};
    unsigned    i;

    memset( to, 0, sizeof( *to ) );
    to->storeCount = below->storeCount + above->storeCount;
    to->stores = malloc( to->storeCount * sizeof( *to->stores ) + 1 );
    if ( !to->stores ) {
        return 0;
    }
    memcpy( to->stores, below->stores, below->storeCount * sizeof( *to->stores ) );
    memcpy( to->stores + below->storeCount, above->stores, above->storeCount * sizeof( *to->stores ) );
    for ( i = 0; i < above->pieces.count; i++ ) {
        const piece_t *p = &above->pieces.list[i];

        Pieces_Add( &more, p->at, p->size, p->kind, p->store + below->storeCount, p->from );
    }
    Pieces_Overlay( &to->pieces, &below->pieces );
    Pieces_Overlay( &to->pieces, &more );
    Pieces_Free( &more );
    return !to->pieces.isFull;
}

static void Unstack( layer_t *of )
{
    free( of->stores );
    Pieces_Free( &of->pieces );
}

// Whether it was made for this very disc.
static int IsForThis( content_t *of )
{
    const pieces_t  *in = &of->given.pieces;
    compare_t       c = { .old = Disc_ReadRawImage, .new = Layer_ReadOverImage, .from = &of->given, .where = in, .sectors = Disc_RawImageSize() / RAW_BYTES };
    int             done;

    if ( in->count && in->list[in->count - 1].at + in->list[in->count - 1].size > Disc_RawImageSize() ) {
        return Content_Refuse( of, PORT_WORD( "It makes the disc longer. Of a European disc the port cannot use that." ) );
    }
    if ( Compare_Bytes( &c ) > MOST_COMPARED ) {
        return Content_NoRoom( of );
    }
    done = Compare_All( &c ) ? Compare_IsForThis( of, &c ) : c.noMemory ? Content_NoRoom( of ) : Content_NoRead( of );
    Pieces_Free( &c.kept );
    if ( done && !of->givenIsRight && !c.goodSums ) {
        return Content_Refuse( of, PORT_WORD( "Nothing in it says for which disc it was made, and those for the American one would do harm to this one." ) );
    }
    return done;
}

int Given_LayOut( content_t *of, layer_t *to )
{
    layer_t     laid = {}, both = {};
    pieces_t    where = {};
    compare_t   c = { .old = Disc_ReadImage, .new = Layer_ReadOverImage, .from = &both, .copies = to, .where = &where };
    unsigned    sectors, had = Disc_ImageSize() / RAW_BYTES;
    char        why[200];
    int         done;

    if ( !IsForThis( of ) ) {
        return 0;
    }
    if ( !Disc_LayOutWith( &of->given, &laid, &sectors, why, sizeof( why ) ) ) {
        return Content_Refuse( of, "%.150s", why );
    }
    if ( sectors > had ) {
        Layer_Free( &laid );
        return Content_Refuse( of, PORT_WORD( "It makes one of the disc's files too long for the port." ) );
    }
    done = Stack( &of->given, &laid, &both );
    Pieces_Overlay( &where, &both.pieces );
    Pieces_Overlay( &where, &Disc_LaidOut()->pieces );          // what it had there and has no more
    c.sectors = had;
    done = done && !where.isFull && Compare_All( &c ) ? 1 : c.noMemory || where.isFull || both.pieces.isFull ? Content_NoRoom( of ) : Content_NoRead( of );
    to->pieces = c.kept;
    Pieces_Free( &where );
    Unstack( &both );
    Layer_Free( &laid );
    return done && ( !to->pieces.isFull || Content_NoRoom( of ) );
}

// Its first program, or what says which one that is.
int Given_ChangesBoot( const content_t *of )
{
    const discFile_t    *boot = Disc_GivenBoot();
    const pieces_t      *in = &of->given.pieces;
    unsigned            at = boot ? boot->sector * RAW_BYTES : 0, i = Pieces_Find( in, at );

    return boot && i < in->count && in->list[i].at < at + ( boot->size + DATA_BYTES - 1 ) / DATA_BYTES * RAW_BYTES;
}
