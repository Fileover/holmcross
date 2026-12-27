// watch.h -- the black box: whether the game goes on, and what the log says when it does not (port/game/watch.c, port/sys/watch.c)
#ifndef PORT_WATCH_H
#define PORT_WATCH_H

// port/game/watch.c, of WILDARMS.EXE
void Watch_Boxes( void );               // at the end of a round of the game's main loop: a box or a text that can never open is helped on
void Watch_PrintGame( void );           // the game's main variables into the log. It only reads, so any thread may call it

// port/sys/watch.c
void Watch_Print( const char *format, ... ) __attribute__(( format( printf, 1, 2 ) ));      // a line of the log that is in the file at once
int  Watch_ModsAreOn( void );

#endif
