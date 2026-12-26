// setmenu.c -- the settings menu: a screen of the port's own, in the look of the game's windows
//
// It opens over whatever the game shows, at the one moment that is always safe: the game has done its work for a frame
// and waits for the screen (VSync, port/psyq/libetc.c). Nothing of the game runs until it is closed, and nothing of the
// game is touched. Its clock is held, so afterwards it goes on with the same frame as if no time had passed; the disc's
// sound waits with it, and only the music of the sound chip plays on. While a film plays or a save is on its way to the
// memory card it does not open.
//
// What it opens by: both sticks pressed or F1 (input.c), entries of the game's own Options window (port/game/option.c), and icons of its main
// menu (port/game/mainmenu.c). The first two give everything, in parts under headings; an entry or icon gives what belongs to it, a page.
// What is in it: the table in settings.c.
//
// It is drawn with menudraw.c.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "../include/controller.h"
#include "../include/option.h"
#include "menudraw.h"
#include "mods.h"
#include "setmenu.h"
#include "touch.h"

/* ===== The menu ===== */

int SetMenu_PageJump( int at, int by, int rows, int page )
{
    at += by * page;
    return at < 0 ? 0 : at >= rows ? rows - 1 : at;
}

#define VISIBLE         8                       // rows at most; more than that move along with the cursor
#define VALUE_X         152
#define REPEAT_AFTER    20                      // frames a direction is held before it repeats
#define REPEAT_EVERY    4

typedef enum {
    ROW_OPTION,                                 // of: its number in settings.c's table
    ROW_HEADING,                                // of: a page
    ROW_SUBHEADING,                             // of: the first option under it, which has its text
    ROW_ORIGINAL,                               // the page the game has itself; of: the port's page it is on
    ROW_STATES,                                 // the page of the save states
    ROW_ACHIEVEMENTS,                           // that of the achievements
    ROW_ACCOUNT,                                // that of who is logged in for them
    ROW_MODS,                                   // that of the mods
    ROW_FILES,                                  // the app's own page, on Android
    ROW_SECOND,                                 // the page of the second screen, from that of the screen
    ROW_DEFAULTS,
    ROW_QUIT,
    ROW_BACK
} rowKind_t;

static const struct {
    const char  *title;
    const char  *original;                      // the line for the game's own page, if there is one
    int         first;                          // that line comes first
    const char  *help[2];
} pages[PAGES] = {
    [PAGE_ALL] = { "Settings" },
    [PAGE_SCREEN] = { "Screen", "Position", 0, { "The original's: moves the picture and", "the small windows of the field." } },
    [PAGE_SECOND] = { "Second screen" },
    [PAGE_SOUND] = { "Sound", "Stereo or mono", 0, { "The original's: how the game mixes", "its sound." } },
    [PAGE_CONTROLLER] = { "Controller", "Controller Config.", 1, { "The original's: what the buttons do,", "those of fast forward too." } },
    [PAGE_MAP] = { "Map" },
    [PAGE_SETTINGS] = { "Settings" },
    [PAGE_STATES] = { "Save states" },
    [PAGE_ACHIEVEMENTS] = { "Achievements" },
    [PAGE_ACCOUNT] = { "RetroAchievements" },
    [PAGE_MODS] = { "Mods" },
};

#define MOST_ROWS       64

static struct {
    rowKind_t   kind;
    int         of;
} rows[MOST_ROWS];
static int          rowCount, visible;

static int          page;                       // PAGE_ALL or one of them
static int          isWithin;                   // the page of a row has been opened from here, and goes back:
static int          pageBefore, rowBefore, topBefore;
static int          row, top;                   // under the cursor; the first one that is shown
static int          sure;                       // "All defaults" or "Quit game" has been picked once
static const char   *problem;                   // why the settings could not be kept
static int          wanted, wantedAt;           // SetMenu_Ask
static int          wantedPage;
static int          withoutStates;              // SetMenu_AskWithoutStates
static int          original;                   // for SetMenu_TakeOriginal
static int          atOnce;                     // SetMenu_AskNow

static void AddRow( rowKind_t kind, int of )
{
    rows[rowCount].kind = kind;
    rows[rowCount++].of = of;
}

static int IsHeading( int i )
{
    return rows[i].kind == ROW_HEADING || rows[i].kind == ROW_SUBHEADING;
}

// Whether the first option of a page has a heading of its own: among all options those stand in the place of the page's.
static int HasSubheadings( int part )
{
    int i;

    for ( i = 0; Settings_Get( i )->page != part; i++ ) {
    }
    return Settings_Get( i )->heading != NULL;
}

static void MakeRows( void )
{
    int part, i;

    rowCount = 0;
    if ( page == PAGE_ALL ) {                   // what a player looks for on the title too: before all options, under no heading
        AddRow( ROW_ACHIEVEMENTS, 0 );
        if ( !withoutStates ) {
            AddRow( ROW_STATES, 0 );
        }
    }
    for ( part = PAGE_ALL + 1; part < PAGE_STATES; part++ ) {
        if ( ( page != PAGE_ALL && page != part ) || ( part == PAGE_SECOND && !Lower_IsPossible() ) ) {
            continue;
        }
        if ( page == PAGE_ALL && !HasSubheadings( part ) ) {
            AddRow( ROW_HEADING, part );
        } else if ( page != PAGE_ALL && pages[part].original && pages[part].first ) {
            AddRow( ROW_ORIGINAL, part );
        }
        for ( i = 0; i < Settings_Count(); i++ ) {
            const setting_t *setting = Settings_Get( i );

            if ( setting->page == part && !( Port_OnAndroid() && setting->value == &windowFull )
                 && !( !Touch_IsPossible() && ( setting->value == &touchMode || setting->value == &touchSize || setting->value == &touchGlass ) ) ) {
                if ( Settings_Get( i )->heading ) {
                    AddRow( ROW_SUBHEADING, i );
                }
                AddRow( ROW_OPTION, i );
            }
        }
        if ( page == PAGE_SCREEN && Lower_IsPossible() ) {
            AddRow( ROW_SECOND, part );
        }
        if ( part == PAGE_SETTINGS ) {
            AddRow( ROW_ACCOUNT, part );
            AddRow( ROW_MODS, part );
            if ( Port_OnAndroid() ) {
                AddRow( ROW_FILES, part );
            }
        }
        if ( page != PAGE_ALL && pages[part].original && !pages[part].first ) {
            AddRow( ROW_ORIGINAL, part );
        }
    }
    if ( page == PAGE_ALL || page == PAGE_SETTINGS ) {
        AddRow( ROW_DEFAULTS, 0 );
        AddRow( ROW_QUIT, 0 );
    }
    AddRow( ROW_BACK, 0 );
    visible = rowCount < VISIBLE ? rowCount : VISIBLE;
    top = 0;
    row = IsHeading( 0 );
}

// The option on a row, or NULL.
static const setting_t *OptionOn( int i )
{
    return rows[i].kind == ROW_OPTION ? Settings_Get( rows[i].of ) : NULL;
}

static void GoTo( int to )
{
    int from;

    row = to;
    from = row > 0 && IsHeading( row - 1 ) ? row - 1 : row;        // its heading is to be seen too
    top = from < top ? from : row >= top + visible ? row - visible + 1 : top;
    sure = 0;
    Sound_Blip( TONE_MOVE );
}

static void Move( int by )
{
    int to = row;

    do {
        to = ( to + by + rowCount ) % rowCount;
    } while ( IsHeading( to ) );
    GoTo( to );
}

// To the first line of the next or the last part; from the last part to the first and back. A part begins with its heading, and the first has none.
static void MovePart( int by )
{
    int to = row;

    if ( page != PAGE_ALL ) {
        return;
    }
    while ( by < 0 && to > 0 && !IsHeading( to ) ) {
        to--;
    }
    do {
        to = ( to + by + rowCount ) % rowCount;
    } while ( to > 0 && !IsHeading( to ) );
    GoTo( to + ( to > 0 ) );
    top = to < rowCount - visible ? to : rowCount - visible;
}

// round: after the last choice comes the first one. A number has an end.
static void Change( int by, int round )
{
    int most, value;

    if ( !OptionOn( row ) ) {
        return;
    }
    most = Settings_Most( rows[row].of );
    value = *OptionOn( row )->value + by;
    if ( round ) {
        value = ( value + most + 1 ) % ( most + 1 );
    }
    if ( value < 0 || value > most ) {
        Sound_Blip( TONE_NO );
        return;
    }
    Settings_Set( rows[row].of, value );
    Sound_Blip( TONE_CHANGE );
}

static void OpenPage( void )
{
    if ( page == PAGE_STATES ) {
        StateMenu_Open();
    } else if ( page == PAGE_ACHIEVEMENTS || page == PAGE_ACCOUNT ) {
        AchieveMenu_Open( page == PAGE_ACHIEVEMENTS );
    } else if ( page == PAGE_MODS ) {
        ModMenu_Open();
    } else {
        MakeRows();
    }
}

static void OpenWithin( int which )
{
    pageBefore = page;
    rowBefore = row;
    topBefore = top;
    isWithin = 1;
    page = which;
    OpenPage();
    Sound_Blip( TONE_CHANGE );
}

// What a press does; 0 closes the menu.
static int Press( unsigned pressed )
{
    const setting_t *s = OptionOn( row );
    int             isList = s && s->choices;

    if ( pressed & BUTTON_CIRCLE || ( pressed & BUTTON_CROSS && rows[row].kind == ROW_BACK ) ) {
        return 0;
    }
    if ( pressed & ( BUTTON_UP | BUTTON_DOWN ) ) {
        Move( pressed & BUTTON_UP ? -1 : 1 );
    } else if ( pressed & ( BUTTON_L1 | BUTTON_R1 ) ) {
        MovePart( pressed & BUTTON_L1 ? -1 : 1 );
    } else if ( pressed & ( BUTTON_LEFT | BUTTON_RIGHT ) ) {
        Change( pressed & BUTTON_LEFT ? -1 : 1, isList );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_DEFAULTS ) {
        if ( sure ) {
            problem = Settings_Reset();
            Mods_Reset();
        }
        sure = !sure;
        Sound_Blip( TONE_CHANGE );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_QUIT ) {
        if ( sure ) {                           // no save is on its way to a card: then the menu would not have opened
            Log_Always( "settings: the player quits" );
            Port_Exit( 0 );
        }
        sure = 1;
        Sound_Blip( TONE_CHANGE );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_STATES ) {
        OpenWithin( PAGE_STATES );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_ACHIEVEMENTS ) {
        OpenWithin( PAGE_ACHIEVEMENTS );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_ACCOUNT ) {
        OpenWithin( PAGE_ACCOUNT );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_MODS ) {
        OpenWithin( PAGE_MODS );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_SECOND ) {
        OpenWithin( PAGE_SECOND );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_FILES ) {
        Package_ShowFiles();                    // over the game, which stands still meanwhile
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_ORIGINAL ) {
        original = page;
        return 0;
    } else if ( pressed & BUTTON_CROSS && isList ) {
        Change( 1, 1 );
    }
    return 1;
}

// To the page before this one; 0 when there is none.
static int GoBack( void )
{
    if ( !isWithin ) {
        return 0;
    }
    page = pageBefore;
    MakeRows();
    row = rowBefore;
    top = topBefore;
    isWithin = 0;
    Sound_Blip( TONE_CHANGE );
    return 1;
}

// On a page that is no list of options.
static int PressOwn( unsigned pressed )
{
    int does = page == PAGE_STATES ? StateMenu_Press( pressed ) : page == PAGE_MODS ? ModMenu_Press( pressed ) : AchieveMenu_Press( pressed );

    return ( does == STATES_BACK && GoBack() ) || does == STATES_STAY;
}

void SetMenu_DrawHeading( const char *title, int y )
{
    int x = LIST_X + 10 + strlen( title ) * MENU_LETTER_STEP + 6;

    SetMenu_DrawText( LIST_X + 8, y, HEADING_COLOUR, title );
    for ( ; x < LIST_X + LIST_W - 12; x++ ) {
        SetMenu_Dot( x, y + 6, 0x101010, MIX );
        SetMenu_Dot( x, y + 7, 0x808080, MIX );
    }
}

/* ===== What there is to read on it ===== */

static const char *NameOf( int i )
{
    static const char *const names[] = { [ROW_DEFAULTS] = "All defaults", [ROW_QUIT] = "Quit game", [ROW_BACK] = "Back",
                                         [ROW_STATES] = "Save states", [ROW_ACHIEVEMENTS] = "Achievements", [ROW_ACCOUNT] = "RetroAchievements",
                                         [ROW_MODS] = "Mods", [ROW_FILES] = "Files and saves", [ROW_SECOND] = "Second screen" };

    switch ( rows[i].kind ) {
    case ROW_HEADING:    return pages[rows[i].of].title;
    case ROW_SUBHEADING: return Settings_Get( rows[i].of )->heading;
    case ROW_OPTION:     return Settings_Get( rows[i].of )->label;
    case ROW_ORIGINAL:   return pages[rows[i].of].original;
    default:             return names[rows[i].kind];
    }
}

// Two lines about the row under the cursor.
static const char *const *HelpOf( int i )
{
    static const char *const help[][2] = {
        [ROW_DEFAULTS] = { "Every option as it was at first. Mods", "and achievements are off then." },
        [ROW_QUIT] = { "Ends the program. What you have not", "saved is lost." },
        [ROW_BACK] = { "On with the game. What you changed", "is kept." },
        [ROW_STATES] = { "Load a moment that you have saved, or", "save this one." },
        [ROW_ACHIEVEMENTS] = { "What there is to earn, and what you", "have earned." },
        [ROW_ACCOUNT] = { "Achievements, on the internet: on or", "off, and your name there." },
        [ROW_MODS] = { "Changes of the game that others have", "made, from the folder \"mods\"." },
        [ROW_FILES] = { "Your saves out of this app or into it,", "the disc image, and the log." },
        [ROW_SECOND] = { "What is on the lower screen, and which", "menus." }
    };
    static const char *const given[2] = { "The command line sets this. A change", "here lasts until the next start." };
    static const char *const wrong = "These settings cannot be saved:";
    static const char       *problems[2];

    if ( problem ) {
        problems[0] = wrong;
        problems[1] = problem;
        return problems;
    }
    switch ( rows[i].kind ) {
    case ROW_OPTION:     return Settings_IsGiven( rows[i].of ) ? given : Settings_Get( rows[i].of )->help;
    case ROW_ORIGINAL:   return pages[page].help;
    default:             return help[rows[i].kind];
    }
}

/* ===== Drawing ===== */

static void DrawRow( int i, int y )
{
    const setting_t *s = OptionOn( i );
    char            number[] = "10";

    if ( IsHeading( i ) ) {
        SetMenu_DrawHeading( NameOf( i ), y );
        return;
    }
    SetMenu_DrawText( LIST_X + 14, y, WHITE, NameOf( i ) );
    if ( !s ) {
        if ( i == row && sure ) {
            SetMenu_DrawText( LIST_X + VALUE_X, y, WHITE, "Press again" );
        }
        return;
    }
    if ( i == row ) {
        int end = s->choices ? strlen( s->choices[*s->value].text ) : s->most + 3;

        SetMenu_DrawText( LIST_X + VALUE_X - 10, y, WHITE, "<" );
        SetMenu_DrawText( LIST_X + VALUE_X + end * MENU_LETTER_STEP + 3, y, WHITE, ">" );
    }
    if ( s->choices ) {
        SetMenu_DrawText( LIST_X + VALUE_X, y, WHITE, s->choices[*s->value].text );
    } else {
        int bar;

        for ( bar = 0; bar < s->most; bar++ ) {
            int x, h;

            for ( x = 0; x < 5; x++ ) {
                for ( h = 0; h < 9; h++ ) {
                    SetMenu_Dot( LIST_X + VALUE_X + bar * 7 + x, y + 1 + h, bar < *s->value ? 0xF8F8F8 : 0x404040,
                         bar < *s->value ? PUT : DARKEN );
                }
            }
        }
        number[0] = *s->value >= 10 ? '0' + *s->value / 10 : ' ';
        number[1] = '0' + *s->value % 10;
        SetMenu_DrawText( LIST_X + VALUE_X + s->most * 7 + 4, y, WHITE, number );
    }
}

static void Draw( int frame )
{
    const char *const   *help = HelpOf( row );
    const setting_t     *s = OptionOn( row );
    int                 i, helpY = LIST_Y + visible * ROW_H + 16 + 4;

    MenuDraw_Begin();
    SetMenu_DrawWindow( LIST_X, 4, LIST_W, 28 );
    SetMenu_DrawText( LIST_X + 14, 12, WHITE, page == PAGE_MODS ? ModMenu_Title() : pages[page].title );
    if ( page == PAGE_STATES ) {
        StateMenu_Draw( frame );
        return;
    }
    if ( page == PAGE_ACHIEVEMENTS || page == PAGE_ACCOUNT ) {
        AchieveMenu_Draw( frame );
        return;
    }
    if ( page == PAGE_MODS ) {
        ModMenu_Draw( frame );
        return;
    }
    if ( s && s->value == &buttonSymbols ) {
        for ( i = 0; i < 5; i++ ) {                         // what they look like: the four faces and START
            MenuDraw_Symbol( LIST_X + LIST_W - 130 + i * 18, 12, i == 4 ? SYMBOL_START : SYMBOL_FACES + i );
        }
    } else if ( page == PAGE_ALL ) {                        // from part to part
        SetMenu_DrawSymbol( LIST_X + LIST_W - 84, 12, SYMBOL_L1 );
        SetMenu_DrawSymbol( LIST_X + LIST_W - 46, 12, SYMBOL_R1 );
    }
    SetMenu_DrawWindow( LIST_X, LIST_Y, LIST_W, visible * ROW_H + 16 );
    SetMenu_DrawCursor( LIST_X + 8, LIST_Y + 10 + ( row - top ) * ROW_H, LIST_W - 16, frame );
    for ( i = top; i < rowCount && i < top + visible; i++ ) {
        DrawRow( i, LIST_Y + 11 + ( i - top ) * ROW_H );
    }
    if ( top > 0 ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, LIST_Y + 3, 1 );
    }
    if ( top + visible < rowCount ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, LIST_Y + visible * ROW_H + 9, 0 );
    }
    SetMenu_DrawWindow( LIST_X, helpY, LIST_W, 40 );
    SetMenu_DrawText( LIST_X + 10, helpY + 8, WHITE, help[0] );
    SetMenu_DrawText( LIST_X + 10, helpY + 21, WHITE, help[1] );
}

// On whichever page is open; 0 closes the menu.
static int PressAny( unsigned pressed )
{
    return page >= PAGE_STATES ? PressOwn( pressed ) : Press( pressed ) || ( !original && GoBack() );
}

/* ===== A finger on the page, on a phone (touch.c) ===== */

// A tap is made of the presses that a controller would give, and so every page has it: they go up or down until the cursor is on the row that was tapped, and
// a tap on the row where it is already picks it. (Not at the first tap: the help belongs to the cursor, and a finger is less sure than a button.) The value of an option goes
// on by one, or back when the "<" is tapped. On the keyboard of typing.c, where the cursor is as small as a key, the first tap counts.

#define KEY_CURSOR      100                     // wider than this it is a row's

static int IsOnRow( int y )
{
    return menuCursor.w && y >= menuCursor.y - 1 && y < menuCursor.y - 1 + ROW_H;
}

// Presses a direction until the cursor is there; 0: it does not get there, and stands where it went last without having gone round.
static int GoWith( unsigned button, unsigned back, int x, int y, int isAcross, int frame )
{
    int i, before;

    for ( i = 0; i < 16; i++ ) {
        if ( isAcross ? x >= menuCursor.x && x < menuCursor.x + menuCursor.w : IsOnRow( y ) ) {
            return 1;
        }
        before = isAcross ? menuCursor.x : menuCursor.y;
        if ( isAcross ? button == BUTTON_LEFT ? x > before : x < before : button == BUTTON_UP ? y > before : y < before ) {
            return 0;                           // it has gone past: that row is a heading
        }
        PressAny( button );
        Draw( frame );
        if ( isAcross ? ( button == BUTTON_LEFT ) != ( menuCursor.x < before ) : ( button == BUTTON_UP ) != ( menuCursor.y < before ) ) {
            PressAny( back );                   // from the last one to the first, or the other way round
            Draw( frame );
            return 0;
        }
    }
    return 0;
}

// What a tap presses once the cursor is right, or 0.
static unsigned Tap( int x, int y, int frame )
{
    const setting_t *s;
    int             i, up;

    if ( page == PAGE_ALL && y < LIST_Y && x >= LIST_X + LIST_W - 90 && x < LIST_X + LIST_W ) {
        return x < LIST_X + LIST_W - 49 ? BUTTON_L1 : BUTTON_R1;        // their pictures in the title
    }
    for ( up = 0; up < 2; up++ ) {
        if ( menuArrows[up].y && abs( x - menuArrows[up].x ) < 50 && y >= menuArrows[up].y - ( up ? 8 : 2 ) && y < menuArrows[up].y + ( up ? 6 : 14 ) ) {
            for ( i = 0; i < VISIBLE - 1; i++ ) {
                PressAny( up ? BUTTON_UP : BUTTON_DOWN );
                Draw( frame );
                if ( !menuArrows[up].y ) {
                    break;                      // the end of the list is there
                }
            }
            return 0;
        }
    }
    if ( !menuCursor.w || ( menuCursor.w >= KEY_CURSOR && ( x < menuCursor.x || x >= menuCursor.x + menuCursor.w ) ) ) {
        return 0;
    }
    if ( menuCursor.w < KEY_CURSOR ) {
        return GoWith( y < menuCursor.y ? BUTTON_UP : BUTTON_DOWN, y < menuCursor.y ? BUTTON_DOWN : BUTTON_UP, x, y, 0, frame )
            && GoWith( x < menuCursor.x ? BUTTON_LEFT : BUTTON_RIGHT, x < menuCursor.x ? BUTTON_RIGHT : BUTTON_LEFT, x, y, 1, frame ) ? BUTTON_CROSS : 0;
    }
    if ( !IsOnRow( y ) ) {
        GoWith( y < menuCursor.y ? BUTTON_UP : BUTTON_DOWN, y < menuCursor.y ? BUTTON_DOWN : BUTTON_UP, x, y, 0, frame );
        return 0;
    }
    s = page < PAGE_STATES ? OptionOn( row ) : NULL;
    if ( s && x >= LIST_X + VALUE_X - 24 ) {
        return x < LIST_X + VALUE_X + ( s->choices ? -1 : s->most * 7 / 2 ) ? BUTTON_LEFT : BUTTON_RIGHT;
    }
    return BUTTON_CROSS;
}

static void Run( void )
{
    int         tapX, tapY;
    unsigned    held, last = 0, pressed;
    int         frame, heldFor = 0, open = 1;

    wanted = sure = 0;
    problem = NULL;
    isWithin = 0;
    OpenPage();
    Touch_TakeTap( &tapX, &tapY );                      // one on the large map was not for here
    for ( frame = 0; open; frame++ ) {
        Draw( frame );
        MenuDraw_Show();
        Port_FrameDrawn();
        Clock_WaitVBlank();
        Sound_VBlank();
        Achievements_Idle();
        Leave_Frame();
        Lower_Frame();                                  // a second screen has buttons for a finger meanwhile

        held = Actions_Roles( Input_Buttons( 0 ) );     // from here on cross is the player's "Accept"
        pressed = held & ~last;
        heldFor = held == last ? heldFor + 1 : 0;
        if ( heldFor >= REPEAT_AFTER && ( heldFor - REPEAT_AFTER ) % REPEAT_EVERY == 0 ) {
            pressed |= held & ( BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT );
        }
        last = held;
        if ( Touch_TakeTap( &tapX, &tapY ) && !pressed && !problem ) {
            pressed = Tap( tapX, tapY, frame );
        } else if ( problem && tapX ) {
            pressed = BUTTON_CROSS;
        }
        if ( problem && ( pressed || wanted ) ) {
            open = 0;                                   // it has been read
        } else if ( !PressAny( pressed ) || wanted ) {
            problem = Settings_Save();
            open = problem != NULL;
        }
        wanted = 0;
    }
    AchieveMenu_Close();
    ModMenu_Close();
    MenuDraw_End();
}

/* ===== The way in and out ===== */

#define ASKED_LONG_AGO  30                      // vertical blanks: the game did not wait for the screen meanwhile

void SetMenu_AskPage( int which )
{
    wanted = 1;
    wantedAt = Clock_VBlanks();
    wantedPage = which;
    withoutStates = 0;
    original = 0;
}

void SetMenu_Ask( void )
{
    SetMenu_AskPage( PAGE_ALL );
}

void SetMenu_AskWithoutStates( void )
{
    SetMenu_Ask();
    withoutStates = 1;
}

int SetMenu_TakeOriginal( void )
{
    int which = original;

    original = 0;
    return which;
}

int SetMenu_IsAsked( void )
{
    return wanted || original;
}

void SetMenu_AskNow( void )
{
    SetMenu_Ask();
    atOnce = 1;
}

void SetMenu_Look( int safe )
{
    if ( !wanted ) {
        return;
    }
    if ( safe && ( rushing || ( !atOnce && !Pause_IsReady() ) ) ) {
        wantedAt = Clock_VBlanks();
        return;
    }
    wanted = atOnce = 0;
    if ( !safe || Card_IsBusy() || Screen_ShowsFilm() || Clock_VBlanks() - wantedAt > ASKED_LONG_AGO || !MenuDraw_Load()
         || !MenuDraw_TakePicture() ) {
        Log_Print( LOG_SYS, "settings: not now" );
        return;
    }
    Log_Print( LOG_SYS, "settings: the menu opens%s%s", wantedPage ? ", page " : "", wantedPage ? pages[wantedPage].title : "" );
    MenuDraw_ChooseFrame();
    page = wantedPage;
    Pause_Hold( 1 );
    Run();
    Input_IgnoreHeld();                                 // what closed the menu is not for the game
    Screen_ShowInstead( NULL, 0, 0, 0, 1 );
    Pause_Hold( 0 );
    Log_Print( LOG_SYS, "settings: the game goes on" );
}
