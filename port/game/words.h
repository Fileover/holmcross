// words.h -- the texts of the game with a mod's words in them, or as a European disc has them (words.c), for what the port draws itself, and for a save state
#ifndef PORT_WORDS_H
#define PORT_WORDS_H

const char *Words_Shown( const char *text );        // text itself while no mod has other words for it; else a copy, until the next call
const char *Words_Name( const char *text );         // the same for a name, and the copy stays for the next few calls

// Menu_Printf with a text of the port's own, which has its letters as the other disc has them (port/include/portwords.h).
void Words_Print( int x, int y, int colour, const char *format, const char *name );

void Words_Clean( unsigned char *memory );          // a copy of the console's memory, for a save state: nothing of another language stays in it
void Words_Forget( void );                          // a state has been taken up: what we had put into the memory is gone

#endif
