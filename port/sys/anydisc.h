// anydisc.h -- which release of the game a disc image is, by what is in it, and whether all of it is there (anydisc.c). The game uses it, and Setup
#ifndef SYS_ANYDISC_H
#define SYS_ANYDISC_H

/* ===== The European releases ===== */

typedef struct {
    const char  *boot;                          // the file that the console starts
    const char  *serial, *name;                 // "SCES-01171", "French"
    int         isTried;                        // somebody has had this disc and this code together
} languageRelease_t;

#define LANGUAGE_RELEASES   5

extern const languageRelease_t languageReleases[LANGUAGE_RELEASES];

/* ===== An image ===== */

#define AMERICAN_BYTES      637163856LL         // track 1 of the American release, 2352 bytes a sector
#define AMERICAN_RELEASE    -1
// Track 1 of the five European ones: the French and the German one are a sector longer. Another dump may have another size.
#define IS_EUROPEAN_BYTES( size )   ( ( size ) == 637203840LL || ( size ) == 637206192LL )
#define SMALLEST_IMAGE      400000000LL         // and every release has more than this

typedef enum {
    IMAGE_RIGHT,
    IMAGE_NOT_RAW,                              // no image of a disc with 2352 bytes a sector
    IMAGE_OTHER,                                // another disc
    IMAGE_SHORT                                 // not all of it is there
} imageKind_t;

typedef int (*imageRead_t)( void *of, long long at, void *to, int size );       // 0: not so much is there

// release: a place in languageReleases, or AMERICAN_RELEASE; wanted: how many bytes it says that it has. Both only when it is one of the game's.
imageKind_t AnyDisc_Look( imageRead_t read, void *of, int *release, long long *wanted );

#define IMAGE_SECTOR        2352
int  AnyDisc_IsDamaged( const unsigned char *sector );      // it is no sector, or its bytes do not have the sum that is written behind them. Sound and films have none

#endif
