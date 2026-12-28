// anydisc.c -- anydisc.h: the first program in the folder EXE says which release it is, and the volume descriptor how long the disc is
//
// There is no list of checksums: ours are one copy of each release, and another may be as good. A sector with data has a sum of its own, so that damage shows without one.
// Nothing of the port or of Setup is used here, for both have their own ways to files.
#include <string.h>
#include "anydisc.h"

const languageRelease_t languageReleases[LANGUAGE_RELEASES] = {
    { "SCES_003.21", "SCES-00321", "English", 1 },
    { "SCES_011.71", "SCES-01171", "French", 1 },
    { "SCES_011.72", "SCES-01172", "German", 1 },
    { "SCES_011.73", "SCES-01173", "Italian", 1 },
    { "SCES_011.74", "SCES-01174", "Spanish", 1 },
};

#define AMERICAN        "SCUS_946.08"

#define DATA_AT         24                      // in a sector
#define DATA_BYTES      2048
#define VOLUME          16                      // the sector that describes the disc
#define LENGTH_AT       80                      // in it, in sectors
#define ROOT_AT         156
#define FOLDER_MOST     4                       // sectors

typedef struct {
    imageRead_t     read;
    void            *of;
    unsigned char   data[DATA_BYTES];
} image_t;

static unsigned Word( const unsigned char *p )
{
    return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24;
}

static int ReadSector( image_t *image, unsigned sector )
{
    return image->read( image->of, (long long)sector * IMAGE_SECTOR + DATA_AT, image->data, DATA_BYTES );
}

// Goes through a folder: "is" says whether a name is wanted, and gets its number. Gives where that file or folder is, or 0.
static unsigned FindIn( image_t *image, unsigned folder, int (*is)( const unsigned char *name, int length, int *number ), int *number )
{
    int i, at;

    for ( i = 0; i < FOLDER_MOST && ReadSector( image, folder + i ); i++ ) {
        for ( at = 0; at + 34 <= DATA_BYTES && image->data[at] >= 34 && at + 33 + image->data[at + 32] <= DATA_BYTES; at += image->data[at] ) {
            if ( is( &image->data[at + 33], image->data[at + 32], number ) ) {
                return Word( &image->data[at + 2] );
            }
        }
    }
    return 0;
}

static int IsPrograms( const unsigned char *name, int length, int *number )
{
    return length == 3 && !memcmp( name, "EXE", 3 );
}

static int IsBoot( const unsigned char *name, int length, int *number )
{
    int i, size = strlen( AMERICAN );

    if ( length < size || ( length > size && name[size] != ';' ) ) {
        return 0;
    }
    for ( i = 0; i < LANGUAGE_RELEASES && memcmp( name, languageReleases[i].boot, size ); i++ ) {
    }
    *number = i < LANGUAGE_RELEASES ? i : AMERICAN_RELEASE;
    return i < LANGUAGE_RELEASES || !memcmp( name, AMERICAN, size );
}

imageKind_t AnyDisc_Look( imageRead_t read, void *of, int *release, long long *wanted )
{
    image_t     image = { read, of, { 0 } };
    unsigned    folder, sectors;

    if ( !ReadSector( &image, VOLUME ) || memcmp( image.data + 1, "CD001", 5 ) ) {
        return IMAGE_NOT_RAW;
    }
    sectors = Word( image.data + LENGTH_AT );
    folder = FindIn( &image, Word( image.data + ROOT_AT + 2 ), IsPrograms, NULL );
    if ( !folder || !FindIn( &image, folder, IsBoot, release ) ) {
        return IMAGE_OTHER;
    }
    *wanted = (long long)sectors * IMAGE_SECTOR;
    return sectors && ReadSector( &image, sectors - 1 ) ? IMAGE_RIGHT : IMAGE_SHORT;
}

/* ===== Damage ===== */

#define MODE_AT         15                      // in a sector: 2 on every disc of the console...
#define FORM_AT         18                      // ...and a byte...
#define FORM_2          0x20                    // ...with this for sound and films, which have no sum
#define SUMMED_FROM     16
#define SUM_AT          2072

static unsigned SumOf( const unsigned char *data, int size )
{
    static unsigned table[256];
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

int AnyDisc_IsDamaged( const unsigned char *sector )
{
    static const unsigned char begin[] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };

    return memcmp( sector, begin, sizeof( begin ) ) || sector[MODE_AT] != 2
           || ( !( sector[FORM_AT] & FORM_2 ) && SumOf( sector + SUMMED_FROM, SUM_AT - SUMMED_FROM ) != Word( sector + SUM_AT ) );
}
