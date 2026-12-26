// numbers.h -- the numbers of a battle that stay in the picture for longer than the game has them (numbers.c)
#ifndef PORT_NUMBERS_H
#define PORT_NUMBERS_H

#include "../include/enemies.h"

void Numbers_PutIn( void );                     // the game's list is about to be drawn: ours come into it,
void Numbers_TakeOut( void );                   // and it is drawn: they are out of it, and one picture older
int  Numbers_Has( const unsigned long *word );  // a primitive of ours
int  Numbers_Went( const unsigned long *word, int went[2] );    // how far it has gone since the last picture; 0: it is none of ours, or was not there
int  Numbers_StaysOn( int record );             // the game has just ended this one, but it is in this picture and in the next
cover_t *Numbers_Covers( cover_t *to, const cover_t *end );     // where they are in the picture that the game has put together
void Numbers_Forget( void );                    // from here on only the game's

#endif
