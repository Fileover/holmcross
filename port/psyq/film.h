// film.h -- the film that plays, between libcd's streaming (film.c), the picture decoder (libpress.c) and the display
#ifndef PORT_FILM_H
#define PORT_FILM_H

#define FILM_HEADER_BYTES   32              // StHEADER, at the start of every sector of pictures
#define FILM_SECTOR_BYTES   2016            // of a picture, after it
#define FILM_FRAME_SECTORS  31              // the most a frame can have: the game's ring has 32 places

// Puts the next whole frame together from the sectors *at to end (not included) of the disc, moves *at to behind it and
// returns its number of sectors; 0 when it is not complete yet. first: the sector it starts at.
int  Film_ReadFrame( int *at, int end, void *header, unsigned char *data, int *first );

void Film_Start( int sector );              // the disc plays a film from there (CdRead2)
void Film_Stop( void );                     // it does something else
int  Film_IsPlaying( void );
void Film_DecodeFrame( void );              // the frame read last goes to the picture decoder
void Film_Placed( int x, int y );           // the first part of its picture goes there in the video memory
void Film_ShowFrame( void );                // the frame that was decoded is on the display
void Film_AddTime( unsigned microseconds ); // unpacking and decoding took that long
unsigned Film_TakeTime( void );             // all of it since the last call

// Where the film's pictures are on the display and how large, in dots.
typedef struct {
    int x, y, w, h;
} filmFrame_t;

int  Film_Frame( filmFrame_t *frame );      // 0 before the first one

#endif
