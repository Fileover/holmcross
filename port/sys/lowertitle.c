// lowertitle.c -- the second screen before the game itself: the name, and on the title a button for START and one for the settings
//
// The buttons are there with "Main menu" on "Second screen", and only while the title waits. They are those of the controller (Lower_Keys), so all that follows is the
// game's own, or the port's (startline.c).
#include <string.h>
#include "port.h"
#include "lowerparts.h"
#include "../include/portwords.h"

#define NAME            "Wild Arms"
#define TITLE_OF_IT     0x300                   // for lowerparts.c
#define GAP             8
#define START_W         150
#define START_H         52
#define SETTINGS_H      36

static void DrawName( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    lowerSheet_t large = *to;

    large.by *= 2;
    Lower_Fill( to, 0, 0, to->w, to->h, LOWER_BACK );
    Lower_Write( &large, x + ( to->w - (int)strlen( NAME ) * MENU_LETTER_STEP * large.by ) / 2, y + part->number * ( to->h - MENU_LETTER_H * large.by ) / 4, LETTERS_WHITE, NAME );
}

static void DrawButton( const lowerSheet_t *to, const pagePart_t *part, int x, int y )
{
    const char *name = PortWord( part->name );

    Parts_Window( to, part, x, y );
    Lower_Write( to, x + ( part->w - (int)strlen( name ) * MENU_LETTER_STEP ) * to->by / 2, y + ( part->h - MENU_LETTER_H ) * to->by / 2, LETTERS_WHITE, name );
}

static void PutButton( int x, int y, int h, const char *name, unsigned button )
{
    Parts_Mean( Parts_Add( DrawButton, 0, x, y, START_W, h, name, strlen( name ) ), ON_KEY, button )->name = name;
}

static unsigned Key( const lowerSheet_t *to )
{
    int         w = to->w / to->by, h = to->h / to->by, x = ( w - START_W ) / 2, y = h - START_H - SETTINGS_H - 3 * GAP, hasButtons = secondMenus && StartLine_IsTitle();
    unsigned    settings = StartLine_SettingsButton();

    Parts_Clear( TITLE_OF_IT + hasButtons );
    Parts_Add( DrawName, hasButtons ? 1 : 2, 0, 0, w, h, &hasButtons, sizeof( hasButtons ) );      // the name in the middle, or higher
    if ( hasButtons ) {
        PutButton( x, y, START_H, PORT_WORD( "Start" ), BUTTON_START );
        if ( settings ) {
            PutButton( x, y + START_H + GAP, SETTINGS_H, PORT_WORD( "Settings" ), settings );
        }
    }
    return Parts_Key();
}

const lowerPage_t lowerTitlePage = { Key, NULL, Parts_Begin, Parts_Step, 100000, NULL, NULL, Parts_At };
