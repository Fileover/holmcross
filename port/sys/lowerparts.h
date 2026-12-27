// lowerparts.h -- a page of the second screen that is made of parts (lowerparts.c): each a rectangle with what is drawn in it and what a finger on it means
#ifndef SYS_LOWERPARTS_H
#define SYS_LOWERPARTS_H

#include "lowertouch.h"

#define PART_CHOSEN     0xFFE070                // edges: what the cursor points at,
#define PART_HELD       0x60B8F8                // and what is on already

typedef struct pagePart_s {
    int         x, y, w, h;                     // in the console's dots
    void        (*draw)( const lowerSheet_t *to, const struct pagePart_s *part, int x, int y );         // from that dot of the screen on
    int         number, isDim;
    const char  *name;
    unsigned    edge, inner;                    // around it, and within that; 0: none
    lowerSpot_t on;                             // what a finger there means
    unsigned    key;                            // of what is on it
} pagePart_t;

typedef void partDraw_t( const lowerSheet_t *to, const pagePart_t *part, int x, int y );

// A page begins with Clear, puts its parts, and gives Key; the other three are its Step and At. base: a number for the page and what kind of it that is, not 0.
void        Parts_Clear( unsigned base );
pagePart_t  *Parts_Add( partDraw_t *draw, int number, int x, int y, int w, int h, const void *of, int size );      // another picture when what is at `of` changes
pagePart_t  *Parts_Mean( pagePart_t *part, lowerOn_t what, int number );
void        Parts_AddButton( const lowerSheet_t *to, lowerOn_t what, int x, int y, int w, int h, const char *name );       // as on every other page; name NULL: the usual one
unsigned    Parts_Key( void );
void        Parts_Begin( const lowerSheet_t *to );
lowerStep_t Parts_Step( const lowerSheet_t *to );
lowerSpot_t Parts_At( const lowerSheet_t *to, int x, int y );
unsigned    Parts_Shown( void );                // the base of what is on the screen
void        Parts_Forget( void );

// for what is drawn in them
void Parts_Window( const lowerSheet_t *to, const pagePart_t *part, int x, int y );
void Parts_WriteRight( const lowerSheet_t *to, int right, int y, int letters, const char *text );

#endif
