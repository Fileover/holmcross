// translation.h -- the texts of a European disc in the place of the American ones, while the game is played (translation.c). port/game/words.c puts them there
#ifndef SYS_TRANSLATION_H
#define SYS_TRANSLATION_H

#include "language.h"

extern int  language;                           // the setting: 0, or the place of a release in languageReleases + 1
extern int  translationOn;                      // its disc is there and open: 1, and 0 otherwise
#define TRANSLATION_OWN 2                       // or the disc that is played is a European one itself: there are no other texts then, but its own have that alphabet

void Translation_Start( const char *played );   // the image that is played, once it is open
void Translation_Changed( void );               // the setting is another one: from the next text on
int  Translation_Has( int value );              // whether the setting can have this value now: the disc for it was found

/* ===== A text ===== */

// The one that this address lies in, its end included: of the program, or of the map gameState has. NULL: none, or it has no partner, or what is there now is not
// what the disc has there. So a name that the player has given and a text that a mod has changed are none.
const languageText_t *Translation_At( unsigned address, int map );
const languageText_t *Translation_Name( int table, int number, const char *is );        // a place where the player gives names has this now: is it a name of the disc's?
const languageText_t *Translation_Find( int table, const char *is );                    // the first text of a table that is this one
const languageText_t *Translation_OfTable( int table, int number );

typedef struct {
    const unsigned char *text;                  // the other one's letters, without the lead. Its end is a 0
    int                 size;
    const short         *back;                  // for each of them, and for the end: which byte of the American one, without its lead, the game would be at
    int                 oldSize;
    int                 widest, lines;          // of the American one: letters in a line, lines until it waits for the button
} translation_t;

const translation_t *Translation_Of( const languageText_t *of );        // it stays for the next few calls

int  Translation_Widest( int table );           // letters of the longest American text of a table: every place that shows one has room for it

void Translation_IsCut( const char *text );     // words of it find no room: for the log (owntext.c)

/* ===== Letters ===== */

const unsigned char *Translation_Letter( int code );                    // 16 bytes, a bit for a dot, of the other disc's
int  Translation_Dot( int code, int x, int y );                         // the colour (0 to 15) of a dot of a letter from 0x80 on in the picture below
// The letters from 0x80 on in the picture that the menus print with. The American one has Japanese letters there, which no text of the game uses.
int  Translation_WhoseLetters( void );          // that are in the video memory now: 0 the American ones, 1 the other's, -1 it is another picture
unsigned short *Translation_Letters( int *x, int *y, int *w, int *h );      // the other's, and where they belong in the video memory
void Translation_TakeLetters( unsigned short *video );      // out of a copy of the video memory, for a save state

#endif
