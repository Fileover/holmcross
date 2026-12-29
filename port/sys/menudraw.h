// menudraw.h -- the drawing of the settings menu (menudraw.c), for the menu itself (setmenu.c). What its pages draw with is in setmenu.h
#ifndef SYS_MENUDRAW_H
#define SYS_MENUDRAW_H

// Where the cursor and the arrows stand on the page that is drawn now, for a finger
typedef struct { int x, y, w; } menuCursor_t;           // w 0: there is none
typedef struct { int x, y; } menuArrow_t;               // y 0: the same

extern menuCursor_t menuCursor;
extern menuArrow_t  menuArrows[2];              // [1]: the one that points up

int  MenuDraw_Load( void );                     // the game's pictures, once; 0: they are not on the disc
int  MenuDraw_Unpack( const unsigned char *file, int size, int number, unsigned char (*to)[256], int width, int rows );     // one of such a file's, of 16 colours; 0: it is none
int  MenuDraw_TakePicture( void );              // the game's, which is behind the pages from now on; 0: there is none
void MenuDraw_ChooseFrame( void );              // of the windows: the player's own
void MenuDraw_Begin( int up );                  // each page begins with the game's picture, so many rows of the drawing further up
void MenuDraw_Show( void );
void MenuDraw_End( void );                      // no page is open any more
void MenuDraw_Symbol( int x, int y, int symbol );       // of one of the game's own buttons, whatever it is for

#endif
