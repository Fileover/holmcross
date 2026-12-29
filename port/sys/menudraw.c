// menudraw.c -- what the port's own pages are drawn with: the letters, the windows and the pictures of the game's menus
//
// The letters, the window's frame and the cursor are the game's, read from the player's disc (SY0.BIN) when a page first
// opens. In the game the frame is the one the player has made of it with the "Window" editor. Everything is drawn in 320 x 240
// dots, each a block of dots where the game's picture is finer than that. SetMenu_Write.. draw the same into any other picture, such as the second screen.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "../include/controller.h"
#include "../include/portwords.h"
#include "menudraw.h"
#include "setmenu.h"
#include "translation.h"

#define WIDTH           320                     // of the drawing
#define HEIGHT          240

/* ===== The game's pictures ===== */

#define ART_FILE        "\\SYS\\SY0.BIN;1"
#define ART_ADDR        0x80164000u             // where the game loads it: it begins with addresses in there
#define LZ_RING         4096
#define LZ_START        0xFEE

enum { ART_COLOURS, ART_FONT, ART_WINDOW, ART_FACES = 4, ART_CURSOR };

// where in ART_COLOURS: tables of 16 colours
#define COLOURS_FONT    0x000                   // 16 of them, a letter's colour is the row 15 - n
#define COLOURS_WINDOW  0x200
#define COLOURS_BUTTONS 0x380
#define COLOURS_FACES   0xA00                   // four
#define COLOURS_CURSOR  0xC00

// the frame as the "Window" editor changes it, in video memory
#define FRAME_X         898
#define FRAME_Y         264
#define FRAME_COLOURS_X 976
#define FRAME_COLOURS_Y 256
#define FRAME_SIDE      32                      // dots, 8 of them border on each side

typedef unsigned char   colourIndex_t;

static int              artLoaded, artMissing;
static colourIndex_t    font[256][256], cursorCells[32][256];
static colourIndex_t    faces[2 * FACE_H][256];         // two by two; of each the first of three
static colourIndex_t    frameDots[FRAME_SIDE][FRAME_SIDE], discFrame[FRAME_SIDE][FRAME_SIDE];
static colourIndex_t    buttonDots[256][256];           // the window's sheet: it has the button symbols too (buttons.c)
static unsigned short   buttonColours[16];
static unsigned short   fontColours[16][16], faceColours[4][16], cursorColours[16], frameColours[16], discFrameColours[16];

// The game's packing: flag bytes, each bit for a byte as it is or for a repetition of what went before.
static int Unpack( const unsigned char *from, const unsigned char *end, unsigned char *to, int size )
{
    unsigned char   ring[LZ_RING] = { 0 };
    int             at = LZ_START, done = 0, flags = 0;

    for ( from += 4; done < size; ) {
        if ( !( ( flags >>= 1 ) & 0x100 ) ) {
            if ( from >= end ) {
                return 0;
            }
            flags = *from++ | 0xFF00;
        }
        if ( from + 2 > end ) {
            return 0;
        }
        if ( flags & 1 ) {
            to[done++] = ring[at++ % LZ_RING] = *from++;
        } else {
            int place = from[0] | ( from[1] & 0xF0 ) << 4, length = ( from[1] & 0xF ) + 3;

            for ( from += 2; length-- && done < size; place++ ) {
                to[done++] = ring[at++ % LZ_RING] = ring[place % LZ_RING];
            }
        }
    }
    return 1;
}

// A picture of 16 colours, at most 256 dots wide.
int MenuDraw_Unpack( const unsigned char *file, int size, int number, colourIndex_t (*to)[256], int width, int rows )
{
    static unsigned char    packed[128 * 256];
    unsigned                at = ( (const unsigned *)file )[number] - ART_ADDR;
    int                     x, y;

    if ( at >= size || !Unpack( file + at, file + size, packed, width / 2 * rows ) ) {
        return 0;
    }
    for ( y = 0; y < rows; y++ ) {
        for ( x = 0; x < width; x++ ) {
            to[y][x] = packed[y * width / 2 + x / 2] >> x % 2 * 4 & 15;
        }
    }
    return 1;
}

int MenuDraw_Load( void )
{
    int                     sector, size, i, done;
    unsigned char           *file;
    unsigned                colours;

    if ( artLoaded || artMissing ) {
        return artLoaded;
    }
    artMissing = 1;
    if ( !Disc_FindFile( ART_FILE, &sector, &size ) || size < 64 ) {
        Log_Always( "settings: %s is not on the disc", ART_FILE );
        return 0;
    }
    file = malloc( size + SECTOR_BYTES );
    for ( i = 0; i * SECTOR_BYTES < size; i++ ) {
        Disc_ReadSector( sector + i, file + i * SECTOR_BYTES );
    }
    colours = ( (const unsigned *)file )[ART_COLOURS] - ART_ADDR;
    done = colours + 0x1000 <= size && MenuDraw_Unpack( file, size, ART_FONT, font, 256, 256 )
           && MenuDraw_Unpack( file, size, ART_WINDOW, buttonDots, 256, 256 )
           && MenuDraw_Unpack( file, size, ART_CURSOR, cursorCells, 256, 32 )
           && MenuDraw_Unpack( file, size, ART_FACES, faces, 6 * FACE_W, 2 * FACE_H );
    if ( done ) {
        memcpy( fontColours, file + colours + COLOURS_FONT, sizeof( fontColours ) );
        memcpy( faceColours, file + colours + COLOURS_FACES, sizeof( faceColours ) );
        memcpy( cursorColours, file + colours + COLOURS_CURSOR, sizeof( cursorColours ) );
        memcpy( buttonColours, file + colours + COLOURS_BUTTONS, sizeof( buttonColours ) );
        memcpy( discFrameColours, file + colours + COLOURS_WINDOW, sizeof( discFrameColours ) );
        for ( i = 0; i < FRAME_SIDE; i++ ) {
            memcpy( discFrame[i], &buttonDots[8 + i][8], FRAME_SIDE );
        }
    } else {
        Log_Always( "settings: %s is not what was expected", ART_FILE );
    }
    free( file );
    artLoaded = done;
    artMissing = !done;
    return done;
}

// Mods may have other pictures (mods.c).
void SetMenu_ForgetArt( void )
{
    artLoaded = artMissing = 0;
}

// The player's own frame if the game has one in video memory, else the one on the disc.
void MenuDraw_ChooseFrame( void )
{
    const unsigned short    *own = &vram[FRAME_COLOURS_Y][FRAME_COLOURS_X];
    int                     x, y, any = 0;

    memcpy( frameDots, discFrame, sizeof( frameDots ) );
    memcpy( frameColours, discFrameColours, sizeof( frameColours ) );
    for ( x = 0; x < 16; x++ ) {
        any |= own[x];
    }
    if ( any && !strcmp( Program_Name(), "main" ) ) {
        memcpy( frameColours, own, sizeof( frameColours ) );
        for ( y = 0; y < FRAME_SIDE; y++ ) {
            for ( x = 0; x < FRAME_SIDE; x++ ) {
                frameDots[y][x] = vram[FRAME_Y + y][FRAME_X + x / 4] >> x % 4 * 4 & 15;
            }
        }
    }
}

/* ===== Drawing ===== */

static unsigned     *canvas, *behind;           // PICTURE_DOTS each
static int          scaleX, scaleY;             // of the drawing's dots on the canvas
static int          beside;                     // columns of the drawing on each side of it, in a wider picture
static int          detail;                     // of the picture behind: so many of its dots for each of the console's

#define CANVAS_W        ( ( WIDTH + 2 * beside ) * scaleX )

void SetMenu_Dot( int x, int y, unsigned colour, blend_t blend )
{
    int i, j;

    if ( x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT ) {
        return;
    }
    for ( j = 0; j < scaleY; j++ ) {
        for ( i = 0; i < scaleX; i++ ) {
            unsigned *to = &canvas[( y * scaleY + j ) * CANVAS_W + ( beside + x ) * scaleX + i];

            if ( blend == PUT ) {
                *to = colour;
            } else if ( blend == MIX ) {
                *to = ( ( *to >> 1 ) & 0x7F7F7F ) + ( ( colour >> 1 ) & 0x7F7F7F );
            } else {
                unsigned    r = *to >> 16 & 255, g = *to >> 8 & 255, b = *to & 255;

                r = r > colour ? r - colour : 0;
                g = g > colour ? g - colour : 0;
                b = b > colour ? b - colour : 0;
                *to = r << 16 | g << 8 | b;
            }
        }
    }
}

static unsigned Colour24( unsigned colour )
{
    unsigned r = colour & 31, g = colour >> 5 & 31, b = colour >> 10 & 31;

    return ( r << 3 | r >> 2 ) << 16 | ( g << 3 | g >> 2 ) << 8 | ( b << 3 | b >> 2 );
}

// The console's 15 bits; a colour of 0 is a hole.
static void ColourDot( int x, int y, unsigned short colour, blend_t blend )
{
    if ( colour ) {
        SetMenu_Dot( x, y, Colour24( colour ), blend );
    }
}

#define LETTER_W        8

static int          cursorY = -1;               // the words on its row, for play.c: a list draws the cursor first and then its rows, from the left
static char         underCursor[48];

const char *SetMenu_UnderCursor( void )
{
    const char *below = LowerPort_ChosenName();

    return below ? below : underCursor;
}

// The names of the game in what the port draws can be another disc's, with that disc's letters from 0x80 on.
static int LetterOf( char letter )
{
    return (unsigned char)letter < 0x80 || !translationOn ? letter & 0x7F : (unsigned char)letter;
}

// A bracket of the letters that the program itself has: 15 the stroke, 14 its shadow, as in the picture of the letters.
static int BracketDot( const unsigned char *rows, int x, int y )
{
    return rows[y] >> ( 7 - x ) & 1 ? 15 : x && y && rows[y - 1] >> ( 8 - x ) & 1 ? 14 : 0;
}

// The picture of the American disc has the brackets round a name at '^' and '~'. That of a European disc has no such picture there, but its program has the letters,
// the other way round (LowerList_CopyHelp).
static int LetterDot( int c, int x, int y )
{
    if ( ( c == '^' || c == '~' ) && translationOn == TRANSLATION_OWN ) {
        return BracketDot( Translation_Letter( c == '^' ? '~' : '^' ), x, y );
    }
    return c < 0x80 ? font[c / 32 * 16 + y][c % 32 * 8 + x] : Translation_Dot( c, x, y );
}

void SetMenu_DrawText( int x, int y, int colour, const char *text )
{
    int i, j;

    if ( y == cursorY + 1 && cursorY >= 0 ) {
        snprintf( underCursor, sizeof( underCursor ), "%s", text );
        cursorY = -1;
    }
    for ( ; *text; text++, x += MENU_LETTER_STEP ) {
        int c = LetterOf( *text );

        for ( j = 0; j < MENU_LETTER_H; j++ ) {
            for ( i = 0; i < LETTER_W; i++ ) {
                ColourDot( x + i, y + j, fontColours[15 - colour][LetterDot( c, i, j )], PUT );
            }
        }
    }
}

void SetMenu_DrawFace( int x, int y, int look, int lines )
{
    int i, j;

    for ( j = 0; j < lines; j++ ) {
        for ( i = 0; i < FACE_W; i++ ) {
            ColourDot( x + i, y + j, faceColours[look][faces[look / 2 * FACE_H + j][look % 2 * 3 * FACE_W + i]], PUT );
        }
    }
}

int SetMenu_DrawLines( int x, int y, int lines, int letters, const char *text )
{
    char    part[64];
    int     used = 0;

    for ( ; used < lines && *text; used++, y += 13 ) {
        int all = strlen( text ), length = PortWords_LineOf( text, letters );

        memcpy( part, text, length );
        part[length] = 0;
        if ( used == lines - 1 && length < all ) {
            strcpy( &part[length > letters - 2 ? letters - 2 : length], ".." );        // there is more
        }
        SetMenu_DrawText( x, y, WHITE, part );
        text += length;
        text += *text == ' ';
    }
    return used;
}

void SetMenu_WriteIn( unsigned *dots, int w, int h, int x, int y, int by, int letters, const char *text )
{
    int i, j;

    if ( !MenuDraw_Load() ) {
        return;
    }
    for ( ; *text; text++, x += MENU_LETTER_STEP * by ) {
        int c = LetterOf( *text );

        for ( j = 0; j < MENU_LETTER_H * by; j++ ) {
            for ( i = 0; i < LETTER_W * by; i++ ) {
                unsigned colour = fontColours[15 - letters][LetterDot( c, i / by, j / by )];

                if ( colour && x + i >= 0 && y + j >= 0 && x + i < w && y + j < h ) {
                    dots[( y + j ) * w + x + i] = Colour24( colour );
                }
            }
        }
    }
}

// Where in the frame's 32 dots a dot of a window comes from: the borders once, the middle again and again.
static int FramePlace( int at, int size )
{
    return at < 8 ? at : at >= size - 8 ? at - size + FRAME_SIDE : 8 + ( at - 8 ) % 16;
}

static void PutBlock( unsigned *dots, int w, int h, int x, int y, int by, unsigned colour )
{
    int i, j;

    for ( j = y < 0 ? -y : 0; j < by && y + j < h; j++ ) {
        for ( i = x < 0 ? -x : 0; i < by && x + i < w; i++ ) {
            dots[( y + j ) * w + x + i] = colour;
        }
    }
}

void SetMenu_WriteFace( unsigned *dots, int w, int h, int x, int y, int by, int look )
{
    int i, j;

    for ( j = 0; j < FACE_H && MenuDraw_Load(); j++ ) {
        for ( i = 0; i < FACE_W; i++ ) {
            unsigned colour = faceColours[look][faces[look / 2 * FACE_H + j][look % 2 * 3 * FACE_W + i]];

            if ( colour ) {
                PutBlock( dots, w, h, x + i * by, y + j * by, by, Colour24( colour ) );
            }
        }
    }
}

void SetMenu_WriteWindow( unsigned *dots, int w, int h, int x, int y, int by, int wide, int high )
{
    int i, j;

    if ( !MenuDraw_Load() ) {
        return;
    }
    MenuDraw_ChooseFrame();
    for ( j = 0; j < high; j++ ) {
        for ( i = 0; i < wide; i++ ) {
            unsigned colour = frameColours[frameDots[FramePlace( j, high )][FramePlace( i, wide )]];

            if ( colour ) {
                PutBlock( dots, w, h, x + i * by, y + j * by, by, Colour24( colour ) );
            }
        }
    }
}

void SetMenu_Write( unsigned *dots, int w, int h, int x, int y, int by, const char *text )
{
    SetMenu_WriteIn( dots, w, h, x, y, by, LETTERS_WHITE, text );
}

// A button symbol of the set in force (buttons.c).
static void ReadSymbol( int symbol, buttonPicture_t picture, unsigned short colours[16] )
{
    int set = Buttons_Set(), fromX, fromY, j;

    if ( set != SYMBOLS_PLAYSTATION ) {
        Buttons_Draw( set, symbol, picture );
        ButtonArt_Colours( colours );
        return;
    }
    Buttons_Place( symbol, &fromX, &fromY );
    for ( j = 0; j < BUTTON_H; j++ ) {
        memcpy( picture[j], &buttonDots[fromY + j][fromX], ButtonArt_Width( symbol ) );
    }
    memcpy( colours, buttonColours, 16 * sizeof( *colours ) );
}

// The game's L1, R1, L2 and R2 are dark on dark, and its SELECT is a word across a key that is too small for it. Its own menu has them on a
// lighter ground. Here the first four are the port's, and of the last one only the word is taken.
static void ReadClearSymbol( int symbol, buttonPicture_t picture, unsigned short colours[16] )
{
    int i;

    ReadSymbol( symbol, picture, colours );
    if ( Buttons_Set() != SYMBOLS_PLAYSTATION ) {
        return;
    }
    if ( symbol < SYMBOL_FACES ) {
        Buttons_Draw( SYMBOLS_DECK, symbol, picture );
        ButtonArt_Colours( colours );
    } else if ( symbol == SYMBOL_SELECT ) {
        for ( i = 0; i < 16; i++ ) {
            colours[i] = ( colours[i] & 31 ) >= 20 ? colours[i] : 0;
        }
    }
}

// Of one of the game's own buttons, whatever it is for.
void MenuDraw_Symbol( int x, int y, int symbol )
{
    buttonPicture_t picture;
    unsigned short  colours[16];
    int             i, j;

    ReadClearSymbol( symbol, picture, colours );
    for ( j = 0; j < BUTTON_H; j++ ) {
        for ( i = 0; i < ButtonArt_Width( symbol ); i++ ) {
            ColourDot( x + i, y + j, colours[picture[j][i]], PUT );
        }
    }
}

int SetMenu_SymbolWidth( int symbol )
{
    int number = Actions_Number( symbol );

    return number ? ButtonArt_Width( number == NUMBER_START ? SYMBOL_START : number - 1 ) : 0;
}

int SetMenu_DrawSymbol( int x, int y, int symbol )
{
    int number = Actions_Number( symbol );

    if ( number ) {
        MenuDraw_Symbol( x, y, number == NUMBER_START ? SYMBOL_START : number - 1 );
    }
    return SetMenu_SymbolWidth( symbol );
}

int SetMenu_WriteButton( unsigned *dots, int w, int h, int x, int y, int by, int number )
{
    buttonPicture_t picture;
    unsigned short  colours[16];
    int             symbol = number == NUMBER_START ? SYMBOL_START : number - 1, width, i, j;

    if ( !MenuDraw_Load() ) {
        return 0;
    }
    if ( NUMBER_IS_GAMES( number ) ) {
        ReadClearSymbol( symbol, picture, colours );
        width = ButtonArt_Width( symbol );
    } else {
        width = Buttons_DrawExtra( number, picture );
        ButtonArt_Colours( colours );
    }
    for ( j = 0; dots && j < BUTTON_H * by; j++ ) {
        for ( i = 0; i < width * by; i++ ) {
            unsigned colour = colours[picture[j / by][i / by]];

            if ( colour && x + i >= 0 && y + j >= 0 && x + i < w && y + j < h ) {
                dots[( y + j ) * w + x + i] = Colour24( colour );
            }
        }
    }
    return width * by;
}

// Such a one on a page of the menu, its right side there.
void SetMenu_DrawButton( int right, int y, int number )
{
    int             symbol = number == NUMBER_START ? SYMBOL_START : number - 1, width, i, j;
    buttonPicture_t picture;
    unsigned short  colours[16];

    if ( NUMBER_IS_GAMES( number ) ) {
        MenuDraw_Symbol( right - ButtonArt_Width( symbol ), y, symbol );
        return;
    }
    width = Buttons_DrawExtra( number, picture );
    ButtonArt_Colours( colours );
    for ( j = 0; j < BUTTON_H; j++ ) {
        for ( i = 0; i < width; i++ ) {
            ColourDot( right - width + i, y + j, colours[picture[j][i]], PUT );
        }
    }
}

#define SHADOW          8

void SetMenu_DrawWindow( int x, int y, int w, int h )
{
    int i, j;

    for ( j = 0; j < h; j++ ) {
        for ( i = 0; i < w; i++ ) {
            ColourDot( x + i, y + j, frameColours[frameDots[FramePlace( j, h )][FramePlace( i, w )]], PUT );
        }
    }
    for ( j = SHADOW; j < h + SHADOW; j++ ) {
        for ( i = j < h ? w : SHADOW; i < w + SHADOW; i++ ) {
            int away = i - w > j - h ? i - w : j - h;

            SetMenu_Dot( x + i, y + j, 0x80 * ( SHADOW - away ) / SHADOW, DARKEN );
        }
    }
}

menuCursor_t    menuCursor;
menuArrow_t     menuArrows[2];

#define CURSOR_H        13
#define CURSOR_CELLS    16                      // its pattern moves: pictures of 32 x 16 dots, eight in a row

void SetMenu_DrawCursor( int x, int y, int w, int frame )
{
    int i, j, cell = frame / 2 % CURSOR_CELLS;

    menuCursor.x = x;
    menuCursor.y = y;
    menuCursor.w = w;
    cursorY = y;
    for ( j = 0; j < CURSOR_H; j++ ) {
        for ( i = 0; i < w; i++ ) {
            if ( i == 0 || j == 0 ) {
                SetMenu_Dot( x + i, y + j, 0x808080, MIX );
            } else if ( i == w - 1 || j == CURSOR_H - 1 ) {
                SetMenu_Dot( x + i, y + j, 0x101010, MIX );
            } else {
                ColourDot( x + i, y + j, cursorColours[cursorCells[cell / 8 * 16 + j][cell % 8 * 32 + i % 32]], MIX );
            }
        }
    }
}

// There is more above (up) or below.
void SetMenu_DrawArrow( int x, int y, int up )
{
    int i, j;

    menuArrows[up].x = x;
    menuArrows[up].y = y;
    for ( j = 0; j < 4; j++ ) {
        for ( i = -j; i <= j; i++ ) {
            SetMenu_Dot( x + i, up ? y + j : y + 3 - j, 0xF8F8F8, PUT );
        }
    }
}

// The game's picture at the place it has on the screen: over the whole width, its lines in the middle.
int MenuDraw_TakePicture( void )
{
    static unsigned *picture;
    int             w, h, more, x, y, top;

    if ( !picture ) {
        picture = malloc( PICTURE_DOTS * sizeof( *picture ) );
        behind = malloc( PICTURE_DOTS * sizeof( *behind ) );
        canvas = malloc( PICTURE_DOTS * sizeof( *canvas ) );
    }
    if ( !picture || !behind || !canvas || !Screen_Read( picture, &w, &h, &more, &detail ) ) {
        return 0;
    }
    scaleX = ( w - more > WIDTH ? 2 : 1 ) * detail;
    beside = more / 2;
    scaleY = ( h > 256 ? 2 : 1 ) * detail;
    w *= detail;
    h *= detail;
    memset( behind, 0, CANVAS_W * HEIGHT * scaleY * sizeof( *behind ) );
    top = ( HEIGHT * scaleY - h ) / 2;
    for ( y = 0; y < HEIGHT * scaleY; y++ ) {
        for ( x = 0; x < CANVAS_W && y >= top && y < top + h; x++ ) {
            behind[y * CANVAS_W + x] = picture[( y - top ) * w + x * w / CANVAS_W];
        }
    }
    return 1;
}

// The game's picture in w x h dots, three bytes each, without what a wider one has at its sides.
void SetMenu_ReadPicture( unsigned char *to, int w, int h )
{
    SetMenu_Shrink( to, w, h, behind + beside * scaleX, CANVAS_W, WIDTH * scaleX, HEIGHT * scaleY );
}

// The same of any picture of fullW x fullH, whose rows are stride dots apart.
void SetMenu_Shrink( unsigned char *to, int w, int h, const unsigned *from, int stride, int fullW, int fullH )
{
    int x, y, i, j;

    for ( y = 0; y < h; y++ ) {
        for ( x = 0; x < w; x++, to += 3 ) {
            int x0 = x * fullW / w, x1 = ( x + 1 ) * fullW / w, y0 = y * fullH / h, y1 = ( y + 1 ) * fullH / h;
            int sum[3] = { 0 }, count = ( x1 - x0 ) * ( y1 - y0 );

            for ( j = y0; j < y1; j++ ) {
                for ( i = x0; i < x1; i++ ) {
                    unsigned dot = from[j * stride + i];

                    sum[0] += dot >> 16 & 255;
                    sum[1] += dot >> 8 & 255;
                    sum[2] += dot & 255;
                }
            }
            for ( i = 0; i < 3; i++ ) {
                to[i] = sum[i] / count;
            }
        }
    }
}

// Such a picture at a place of the drawing, wide x high of its dots.
void SetMenu_DrawPicture( int x, int y, int wide, int high, const unsigned char *from, int w, int h )
{
    int i, j;

    for ( j = 0; j < high * scaleY; j++ ) {
        for ( i = 0; i < wide * scaleX; i++ ) {
            const unsigned char *dot = from + ( j * h / ( high * scaleY ) * w + i * w / ( wide * scaleX ) ) * 3;

            canvas[( y * scaleY + j ) * CANVAS_W + ( beside + x ) * scaleX + i] = dot[0] << 16 | dot[1] << 8 | dot[2];
        }
    }
}

/* ===== One picture of a page ===== */

void MenuDraw_Begin( int up )
{
    int rows = HEIGHT - up;

    memcpy( canvas, &behind[up * scaleY * CANVAS_W], rows * scaleY * CANVAS_W * sizeof( *canvas ) );
    memset( &canvas[rows * scaleY * CANVAS_W], 0, up * scaleY * CANVAS_W * sizeof( *canvas ) );
    memset( menuArrows, 0, sizeof( menuArrows ) );
    menuCursor.w = 0;
}

void MenuDraw_Show( void )
{
    Screen_ShowInstead( canvas, CANVAS_W / detail, HEIGHT * scaleY / detail, 2 * beside, detail );
}

void MenuDraw_End( void )
{
    *underCursor = 0;
}
