// discimage.h -- the player's disc image as it is, whatever mods are on (disc.c)
//
// A European disc is laid out anew when it is opened (relay.c): then "the disc" is everywhere the one that was made of it, and only who asks for the raw image gets
// what is in the player's file.
#ifndef SYS_DISCIMAGE_H
#define SYS_DISCIMAGE_H

unsigned Disc_ImageSize( void );                                    // bytes, 2352 for each sector
int  Disc_ReadImage( unsigned at, void *to, unsigned size );        // from any thread; behind its end are zeros. 0 when it cannot be read
unsigned Disc_RawImageSize( void );                                 // the same of the player's file itself
int  Disc_ReadRawImage( unsigned at, void *to, unsigned size );

#endif
