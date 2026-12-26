// typing.h -- a line of text from the player, on a page of the settings menu (typing.c)
#ifndef SYS_TYPING_H
#define SYS_TYPING_H

enum { TYPING_GOES_ON, TYPING_BACK, TYPING_DONE };

// The text is in "to" when it is done; what is in there now is where it starts. secret: stars are drawn instead of it. done: the word on the key.
void Typing_Open( const char *label, char *to, int size, int secret, const char *done );
int  Typing_Press( unsigned pressed );                  // once a frame. After TYPING_BACK or TYPING_DONE:
// The parts of that, for a page without the drawn keys:
int  Typing_Letters( void );                            // takes what has been typed; 0: nothing
int  Typing_GoOn( void );                               // TYPING_DONE, or TYPING_GOES_ON when the line is empty
const char *Typing_Label( void );
void Typing_WriteLine( char *to, int size );            // as it may be seen: a secret one has a star for each letter
void Typing_Close( void );                              // the keyboard's letters are buttons again
void Typing_Draw( int frame );

#endif
