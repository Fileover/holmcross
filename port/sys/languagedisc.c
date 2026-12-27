// languagedisc.c -- the European disc that lies beside the American one: where it is, and whether it can be read (language.c, languagecheck.c, translation.c)
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "port.h"
#include "language.h"
#include "languagedisc.h"
#include "modimage.h"
#include "mods.h"
#include "../include/state.h"

/* ===== Which disc ===== */

static int FindIn( const char *folder, int release, char *to )
{
    int i, found = 0;

    for ( i = 0; i < LANGUAGE_RELEASES && !found; i++ ) {
        found = ( release == LANGUAGE_ANY || release == i ) && ModImage_FindIn( folder, languageReleases[i].boot, to );
    }
    return found;
}

// By what a disc says itself, whatever its name.
int LanguageDisc_Find( const char *american, int release, char *to )
{
    char    folder[PATH_MAX];
    int     i, end = 0;

    for ( i = 0; american[i]; i++ ) {
        end = american[i] == '/' || american[i] == '\\' ? i : end;
    }
    snprintf( folder, sizeof( folder ), "%.*s", end ? end : 1, end ? american : *american == '/' ? "/" : "." );
    if ( FindIn( folder, release, to ) ) {
        return 1;
    }
    for ( i = 0; Package_DiscFolder( i, folder ); i++ ) {
        if ( FindIn( folder, release, to ) ) {
            return 1;
        }
    }
    return *Mods_Folder() && FindIn( Mods_Folder(), release, to );
}

otherDisc_t *LanguageDisc_Open( const char *path, char *why, int size )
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

int LanguageDisc_CountDamaged( otherDisc_t *disc, const char *name, unsigned from, unsigned bytes )
{
    unsigned char   *raw = malloc( AT_ONCE * RAW_SECTOR_BYTES );
    int             file, size, sector, end, count, bad = 0, i;

    if ( raw && disc->find( disc, name, &file, &size ) && disc->readRaw( disc, file, 0, raw, 1 ) ) {
        end = ( ( bytes && from + bytes < (unsigned)size ? from + bytes : (unsigned)size ) + SECTOR_BYTES - 1u ) / SECTOR_BYTES;
        for ( sector = from / SECTOR_BYTES; sector < end; sector += count ) {
            count = end - sector < AT_ONCE ? end - sector : AT_ONCE;
            if ( !disc->readRaw( disc, file, sector, raw, count ) ) {
                bad += end - sector;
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
