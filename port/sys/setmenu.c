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
// It is drawn with menudraw.c, over the game's picture. While the main menu is on a second screen, though, these pages are there too: the game's picture stays above, and
// port/sys/lowerport.c shows below what the page says of itself (port/include/menuview.h, "The same page below" here). It is the same page with the same presses all the same.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "../include/controller.h"
#include "../include/lower.h"
#include "../include/menuview.h"
#include "../include/option.h"
#include "menudraw.h"
#include "mods.h"
#include "portwords.h"
#include "setmenu.h"
#include "touch.h"

/* ===== The menu ===== */

int SetMenu_PageJump( int at, int by, int rows, int page )
{
    at += by * page;
    return at < 0 ? 0 : at >= rows ? rows - 1 : at;
}

#define VISIBLE         8                       // rows at most; more than that move along with the cursor
#define FILTERS_VISIBLE 5                       // on the page of the filters: over them the game is to be seen, with what they do to it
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
    ROW_FILTERS,                                // the page of the filters, from that of the screen and from the whole menu
    ROW_SECOND,                                 // the page of the second screen, from that of the screen
    ROW_PAGE,                                   // of: that page, a tile of its own below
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
    [PAGE_ALL] = { PORT_WORD( "Settings" ) },
    [PAGE_SCREEN] = { PORT_WORD( "Screen" ), PORT_WORD( "Position" ), 0, { "The original's: moves the picture and", "the small windows of the field." } },
    [PAGE_FILTERS] = { PORT_WORD( "Filters" ) },
    [PAGE_SECOND] = { PORT_WORD( "Second screen" ) },
    [PAGE_SOUND] = { PORT_WORD( "Sound" ), PORT_WORD( "Stereo or mono" ), 0, { "The original's: how the game mixes", "its sound." } },
    [PAGE_CONTROLLER] = { PORT_WORD( "Controller" ), PORT_WORD( "Controller Config." ), 1, { "The original's: what the buttons do,", "those of fast forward too." } },
    [PAGE_MAP] = { PORT_WORD( "Map" ) },
    [PAGE_SETTINGS] = { PORT_WORD( "Settings" ) },
    [PAGE_STATES] = { PORT_WORD( "Save states" ) },
    [PAGE_ACHIEVEMENTS] = { PORT_WORD( "Achievements" ) },
    [PAGE_ACCOUNT] = { "RetroAchievements" },
    [PAGE_MODS] = { PORT_WORD( "Mods" ) },
};

#define MOST_ROWS       96

static struct {
    rowKind_t   kind;
    int         of;
} rows[MOST_ROWS];
static int          rowCount, visible;

static int          page;                       // PAGE_ALL or one of them
static int          row, top;                   // under the cursor; the first one that is shown

#define MOST_WITHIN     4

static struct { int page, row, top, isBelow; } before[MOST_WITHIN];      // each opened the next one, and comes back
static int          within;                     // so many of them
static int          isRunning, isBelow;         // it is open; and on the second screen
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

// Below they stand beside each other, each a page: a finger wants few and large ones.
static void MakeTiles( void )
{
    static const int    parts[] = { PAGE_SCREEN, PAGE_SECOND, PAGE_SOUND, PAGE_CONTROLLER, PAGE_MAP, PAGE_SETTINGS };
    int                 i;

    if ( !withoutStates ) {
        AddRow( ROW_STATES, 0 );
    }
    AddRow( ROW_ACHIEVEMENTS, 0 );
    AddRow( ROW_MODS, 0 );
    for ( i = 0; i < (int)( sizeof( parts ) / sizeof( *parts ) ); i++ ) {
        AddRow( ROW_PAGE, parts[i] );
    }
    AddRow( ROW_ACCOUNT, 0 );
    if ( Port_OnAndroid() ) {
        AddRow( ROW_FILES, 0 );
    }
    AddRow( ROW_DEFAULTS, 0 );
    AddRow( ROW_QUIT, 0 );
    row = top = 0;
    visible = rowCount;
}

static void MakeRows( void )
{
    int part, i, isPart = isBelow && within;            // of the tiles, which have the rest

    rowCount = 0;
    if ( isBelow && page == PAGE_ALL ) {
        MakeTiles();
        return;
    }
    if ( page == PAGE_ALL ) {                   // what a player looks for on the title too: before all options, under no heading
        AddRow( ROW_ACHIEVEMENTS, 0 );
        if ( !withoutStates ) {
            AddRow( ROW_STATES, 0 );
        }
    }
    for ( part = PAGE_ALL + 1; part < PAGE_STATES; part++ ) {
        if ( ( page != PAGE_ALL && page != part ) || ( part == PAGE_SECOND && !Lower_IsPossible() ) || ( page == PAGE_ALL && part == PAGE_FILTERS ) ) {
            continue;
        }
        if ( page == PAGE_ALL && !HasSubheadings( part ) ) {
            AddRow( ROW_HEADING, part );
        } else if ( page != PAGE_ALL && pages[part].original && pages[part].first && !isPart ) {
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
        if ( part == PAGE_SCREEN ) {
            AddRow( ROW_FILTERS, part );        // in the whole menu too: only on that page the game is to be seen beside them
        }
        if ( page == PAGE_SCREEN && Lower_IsPossible() && !isPart ) {
            AddRow( ROW_SECOND, part );
        }
        if ( part == PAGE_SETTINGS && !isPart ) {
            AddRow( ROW_ACCOUNT, part );
            AddRow( ROW_MODS, part );
            if ( Port_OnAndroid() ) {
                AddRow( ROW_FILES, part );
            }
        }
        if ( page != PAGE_ALL && pages[part].original && !pages[part].first && !isPart ) {
            AddRow( ROW_ORIGINAL, part );
        }
    }
    if ( ( page == PAGE_ALL || page == PAGE_SETTINGS ) && !isPart ) {
        AddRow( ROW_DEFAULTS, 0 );
        AddRow( ROW_QUIT, 0 );
    }
    if ( !isBelow ) {                           // there it has a place of its own
        AddRow( ROW_BACK, 0 );
    }
    visible = page == PAGE_FILTERS ? FILTERS_VISIBLE : VISIBLE;
    visible = rowCount < visible ? rowCount : visible;
    top = 0;
    row = IsHeading( 0 );
}

// The option on a row, or NULL.
static const setting_t *OptionOn( int i )
{
    return rows[i].kind == ROW_OPTION ? Settings_Get( rows[i].of ) : NULL;
}

// What it shows: the choice it has, as far as it can have that one now.
static const choice_t *ChoiceOn( int i )
{
    return &OptionOn( i )->choices[Settings_OfRank( rows[i].of, Settings_Rank( rows[i].of ) )];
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

    if ( isBelow ) {                            // where a group is no part of a longer list: some rows on
        for ( to = 0; to < 4 && page != PAGE_ALL && row + by >= IsHeading( 0 ) && row + by < rowCount; to++ ) {
            Move( by );
        }
        return;
    }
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

static void MoveOnTiles( unsigned pressed )
{
    int by = pressed & BUTTON_UP ? -VIEW_COLS : pressed & BUTTON_DOWN ? VIEW_COLS : pressed & BUTTON_LEFT ? -1 : 1, to = row + by;

    if ( to < 0 || to >= rowCount ) {           // up and down stay in their column, left and right go on in the next line
        to = by == 1 ? 0 : by == -1 ? rowCount - 1 : by > 0 ? to % VIEW_COLS : ( rowCount - 1 - row ) / VIEW_COLS * VIEW_COLS + row;
    }
    GoTo( to );
}

// round: after the last choice comes the first one. A number has an end.
static void Change( int by, int round )
{
    int most, value;                            // ranks, for an option that has not all of its values

    if ( !OptionOn( row ) ) {
        return;
    }
    most = OptionOn( row )->has ? Settings_Ranks( rows[row].of ) - 1 : Settings_Most( rows[row].of );
    value = Settings_Rank( rows[row].of ) + by;
    if ( round ) {
        value = ( value + most + 1 ) % ( most + 1 );
    }
    if ( value < 0 || value > most || !most ) {
        Sound_Blip( TONE_NO );
        return;
    }
    Settings_Set( rows[row].of, Settings_OfRank( rows[row].of, value ) );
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
    before[within].page = page;
    before[within].row = row;
    before[within].top = top;
    before[within++].isBelow = isBelow;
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
    if ( isBelow && page == PAGE_ALL && pressed & ( BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT ) ) {
        MoveOnTiles( pressed );
    } else if ( pressed & ( BUTTON_UP | BUTTON_DOWN ) ) {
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
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_FILTERS ) {
        OpenWithin( PAGE_FILTERS );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_SECOND ) {
        OpenWithin( PAGE_SECOND );
    } else if ( pressed & BUTTON_CROSS && rows[row].kind == ROW_PAGE ) {
        OpenWithin( rows[row].of );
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
    if ( !within ) {
        return 0;
    }
    page = before[--within].page;
    MakeRows();
    if ( before[within].isBelow == isBelow ) {
        row = before[within].row;
        top = before[within].top;
    }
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

static const char *TitleOf( int which )
{
    return PortWord( pages[which].title );
}

static const char *NameOf( int i )
{
    static const char *const names[] = { [ROW_DEFAULTS] = PORT_WORD( "All defaults" ), [ROW_QUIT] = PORT_WORD( "Quit game" ), [ROW_BACK] = PORT_WORD( "Back" ),
                                         [ROW_STATES] = "Save states", [ROW_ACHIEVEMENTS] = "Achievements", [ROW_ACCOUNT] = "RetroAchievements",
                                         [ROW_MODS] = "Mods", [ROW_FILES] = PORT_WORD( "Files and saves" ), [ROW_FILTERS] = "Filters", [ROW_SECOND] = "Second screen" };

    switch ( rows[i].kind ) {
    case ROW_HEADING:    return TitleOf( rows[i].of );
    case ROW_SUBHEADING: return PortWord( Settings_Get( rows[i].of )->heading );
    case ROW_OPTION:     return PortWord( Settings_Get( rows[i].of )->label );
    case ROW_ORIGINAL:   return PortWord( pages[rows[i].of].original );
    case ROW_PAGE:       return rows[i].of == PAGE_SETTINGS ? PortWord( "Game" ) : TitleOf( rows[i].of );       // within "Settings"
    default:             return PortWord( names[rows[i].kind] );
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
        [ROW_FILTERS] = { "Like an old television, and other", "colours: brightness, contrast .." },
        [ROW_SECOND] = { "What is on the lower screen, and which", "menus." }
    };
    static const char *const parts[PAGES][2] = {
        [PAGE_SCREEN] = { "The picture: its size, its shape and how", "sharp it is." },
        [PAGE_SECOND] = { "What is on the lower screen, and which", "menus." },
        [PAGE_SOUND] = { "How loud it is.", "" },
        [PAGE_CONTROLLER] = { "The button symbols, the keyboard and the", "buttons on the upper screen." },
        [PAGE_MAP] = { "The small and the large map, and what is", "marked on them." },
        [PAGE_SETTINGS] = { "Battles, HP bars, fast forward and the", "start." }
    };
    static const char *const given[2] = { "The command line sets this. A change", "here lasts until the next start." };
    static const char *const wrong = PORT_WORD( "These settings cannot be saved:" );
    static const char       *problems[2];
    const setting_t         *s;

    if ( problem ) {
        problems[0] = wrong;
        problems[1] = problem;
        return problems;
    }
    switch ( rows[i].kind ) {
    case ROW_OPTION:
        s = OptionOn( i );
        return Settings_IsGiven( rows[i].of ) ? given : s->has && !s->has( 0 ) ? s->only : s->help;
    case ROW_ORIGINAL:   return pages[page].help;
    case ROW_PAGE:       return parts[rows[i].of];
    default:             return help[rows[i].kind];
    }
}

static void ReadHelp( char to[2][64] )
{
    const char *const *help = HelpOf( row );

    if ( problem ) {
        snprintf( to[0], sizeof( to[0] ), "%s", PortWord( help[0] ) );
        snprintf( to[1], sizeof( to[1] ), "%s", PortWords_Of( help[1] ) );
        return;
    }
    PortWords_Help( help, to );
}

static const char *ChoiceText( const choice_t *choice )
{
    return PortWord( choice->text );
}

/* ===== Drawing ===== */

// Bars, filled from the left. Of a number with a middle they are filled from there to where it is, and a line marks it.
static void DrawNumber( const setting_t *s, int y )
{
    int     value = *s->value, from = value < s->middle ? value : s->middle, to = value < s->middle ? s->middle : value, bar, x, h;
    char    number[12];

    if ( !s->middle ) {
        from = 0;
    }
    for ( bar = 0; bar < s->most; bar++ ) {
        for ( x = 0; x < 5; x++ ) {
            for ( h = 0; h < 9; h++ ) {
                SetMenu_Dot( LIST_X + VALUE_X + bar * 7 + x, y + 1 + h, bar >= from && bar < to ? 0xF8F8F8 : 0x404040, bar >= from && bar < to ? PUT : DARKEN );
            }
        }
    }
    for ( h = 0; h < 13 && s->middle; h++ ) {
        SetMenu_Dot( LIST_X + VALUE_X + s->middle * 7 - 1, y - 1 + h, 0xF8F8F8, PUT );
    }
    snprintf( number, sizeof( number ), value > s->middle && s->middle ? "%+d" : "%2d", value - s->middle );
    SetMenu_DrawText( LIST_X + VALUE_X + s->most * 7 + 4, y, WHITE, number );
}

static void DrawRow( int i, int y )
{
    const setting_t *s = OptionOn( i );

    if ( IsHeading( i ) ) {
        SetMenu_DrawHeading( NameOf( i ), y );
        return;
    }
    SetMenu_DrawText( LIST_X + 14, y, WHITE, NameOf( i ) );
    if ( !s ) {
        if ( i == row && sure ) {
            SetMenu_DrawText( LIST_X + VALUE_X, y, WHITE, PortWord( "Press again" ) );
        }
        return;
    }
    if ( i == row && ( !s->has || Settings_Ranks( rows[i].of ) > 1 ) ) {
        int end = s->choices ? strlen( ChoiceText( ChoiceOn( i ) ) ) : s->most + 3;

        SetMenu_DrawText( LIST_X + VALUE_X - 10, y, WHITE, "<" );
        SetMenu_DrawText( LIST_X + VALUE_X + end * MENU_LETTER_STEP + 3, y, WHITE, ">" );
    }
    if ( s->choices ) {
        SetMenu_DrawText( LIST_X + VALUE_X, y, WHITE, ChoiceText( ChoiceOn( i ) ) );
    } else {
        DrawNumber( s, y );
    }
}

// '#' in it is the picture of the button for "Tools", for the option that is about it.
static void DrawHelpLine( int y, const char *text )
{
    const char *at = strchr( text, '#' );
    int        x = LIST_X + 10;
    char       before[48];

    if ( at ) {
        snprintf( before, sizeof( before ), "%.*s", (int)( at - text ), text );
        SetMenu_DrawText( x, y, WHITE, before );
        x += ( at - text ) * MENU_LETTER_STEP;
        x += SetMenu_DrawSymbol( x, y, SYMBOL_SQUARE );
        text = at + 1;
    }
    SetMenu_DrawText( x, y, WHITE, text );
}

#define FILTERS_Y       ( 240 - 4 - 40 - 4 - FILTERS_VISIBLE * ROW_H - 16 )     // the list of the filters stands as low as it can,
#define FILTERS_UP      64                      // and the game's picture so much higher that its middle is over it: there is the one who plays

static void Draw( int frame )
{
    char                help[2][64];
    const setting_t     *s = OptionOn( row );
    int                 i, listY = page == PAGE_FILTERS ? FILTERS_Y : LIST_Y, helpY = listY + visible * ROW_H + 16 + 4;

    MenuDraw_Begin( page == PAGE_FILTERS ? FILTERS_UP : 0 );
    SetMenu_DrawWindow( LIST_X, 4, page == PAGE_FILTERS ? strlen( TitleOf( page ) ) * MENU_LETTER_STEP + 28 : LIST_W, 28 );
    SetMenu_DrawText( LIST_X + 14, 12, WHITE, page == PAGE_MODS ? ModMenu_Title() : TitleOf( page ) );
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
    SetMenu_DrawWindow( LIST_X, listY, LIST_W, visible * ROW_H + 16 );
    SetMenu_DrawCursor( LIST_X + 8, listY + 10 + ( row - top ) * ROW_H, LIST_W - 16, frame );
    for ( i = top; i < rowCount && i < top + visible; i++ ) {
        DrawRow( i, listY + 11 + ( i - top ) * ROW_H );
    }
    if ( top > 0 ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, listY + 3, 1 );
    }
    if ( top + visible < rowCount ) {
        SetMenu_DrawArrow( LIST_X + LIST_W / 2, listY + visible * ROW_H + 9, 0 );
    }
    SetMenu_DrawWindow( LIST_X, helpY, LIST_W, 40 );
    ReadHelp( help );
    DrawHelpLine( helpY + 8, help[0] );
    DrawHelpLine( helpY + 21, help[1] );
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

/* ===== The same page below (port/sys/lowerport.c) ===== */

static int IsSwitch( const setting_t *s )
{
    return s->choices && s->choices[2].word == NULL && ( !strcmp( s->choices[0].text, "On" ) || !strcmp( s->choices[1].text, "On" ) );
}

static void ReadPage( viewPage_t *to )
{
    char                help[2][64];
    const setting_t     *s = OptionOn( row );
    const char          *at;
    char                word[12], text[130];

    ReadHelp( help );
    to->which = page + 1;
    snprintf( to->title, sizeof( to->title ), "%s", within && page == PAGE_SETTINGS ? PortWord( "Game" ) : TitleOf( page ) );
    to->symbols = s && s->value == &buttonSymbols;
    to->count = rowCount;
    to->row = row;
    snprintf( text, sizeof( text ), "%s %s", help[0], help[1] );
    at = strchr( text, '#' );
    if ( at ) {                                 // here it is a word (DrawHelpLine)
        Buttons_Word( Actions_Number( SYMBOL_SQUARE ) == 12 ? SYMBOL_START : Actions_Number( SYMBOL_SQUARE ) ? Actions_Number( SYMBOL_SQUARE ) - 1 : SYMBOL_SQUARE, word );
        snprintf( to->help, sizeof( to->help ), "%.*s%s%s", (int)( at - text ), text, word, at + 1 );
        return;
    }
    snprintf( to->help, sizeof( to->help ), "%s", text );
}

static void ReadRow( int i, viewItem_t *to )
{
    const setting_t *s = OptionOn( i );

    snprintf( to->name, sizeof( to->name ), "%s", NameOf( i ) );
    to->isArmed = i == row && sure;
    if ( to->isArmed ) {
        snprintf( to->word, sizeof( to->word ), "%s", PortWord( "Press again" ) );
    }
    if ( IsHeading( i ) ) {
        to->kind = VIEW_HEADING;
    } else if ( !s ) {
        to->kind = page == PAGE_ALL ? VIEW_TILE : VIEW_PRESS;
    } else if ( IsSwitch( s ) ) {
        to->kind = VIEW_SWITCH;
        to->value = !strcmp( s->choices[*s->value].text, "On" );
    } else {
        to->kind = s->choices ? VIEW_CHOICE : VIEW_NUMBER;
        to->value = Settings_Rank( rows[i].of );
        to->most = s->has ? Settings_Ranks( rows[i].of ) - 1 : Settings_Most( rows[i].of );
        to->middle = s->middle;
    }
}

static void WriteValue( int i, int value, char *to, int size )
{
    snprintf( to, size, "%s", ChoiceText( &OptionOn( i )->choices[Settings_OfRank( rows[i].of, value )] ) );
}

static int ChooseRow( int i )
{
    GoTo( i );
    return VIEW_STAYS;
}

static int PressRow( int i )
{
    int isSure = sure && i == row;

    GoTo( i );
    sure = isSure;
    return PressAny( BUTTON_CROSS ) ? VIEW_STAYS : VIEW_CLOSES;
}

static int SetRow( int i, int value )
{
    const setting_t *s = OptionOn( i );

    GoTo( i );
    if ( IsSwitch( s ) ) {
        value = strcmp( s->choices[value].text, value ? "On" : "Off" ) ? !value : value;
    }
    value = value < 0 || ( s->has && value >= Settings_Ranks( rows[i].of ) ) ? -1 : Settings_OfRank( rows[i].of, value );
    if ( value < 0 || value > Settings_Most( rows[i].of ) ) {
        Sound_Blip( TONE_NO );
    } else if ( value != *s->value ) {
        Settings_Set( rows[i].of, value );
        Sound_Blip( TONE_CHANGE );
    }
    return VIEW_STAYS;
}

static const menuView_t optionsView = { ReadPage, ReadRow, WriteValue, ChooseRow, PressRow, SetRow, NULL };

const menuView_t *SetMenu_View( void )
{
    if ( !isRunning || !isBelow ) {
        return NULL;
    }
    switch ( page ) {
    case PAGE_STATES:
        return &stateMenuView;
    case PAGE_ACHIEVEMENTS:
    case PAGE_ACCOUNT:
        return AchieveMenu_View();
    case PAGE_MODS:
        return ModMenu_View();
    default:
        return &optionsView;
    }
}

int SetMenu_IsBelow( void )
{
    return isBelow;
}

// The setting, or the screen itself, comes and goes while a page is open: then it is on the other side from now on.
static void ChooseSide( void )
{
    int                 is = ( lowerTakes & TAKES_MENU ) != 0, was = rows[row].kind, of = rows[row].of, i;
    const setting_t     *s = OptionOn( row );

    if ( is == isBelow ) {
        return;
    }
    isBelow = is;
    if ( page >= PAGE_STATES ) {
        AchieveMenu_Close();
        ModMenu_Close();
        OpenPage();
        return;
    }
    if ( isBelow && page == PAGE_ALL && s ) {   // there the options are behind the tiles
        OpenWithin( s->page );
    }
    MakeRows();
    for ( i = 0; i < rowCount; i++ ) {
        if ( rows[i].kind == was && rows[i].of == of ) {
            GoTo( i );
        }
    }
}

// What a finger wanted below. 0 closes the menu.
static int DoWish( const viewWish_t *wish )
{
    int does;

    if ( wish->does == WISH_BACK ) {
        StateMenu_PutDown();                    // a finger has not gone into a row, so "Back" is out of the page
        return PressAny( BUTTON_CIRCLE );
    }
    does = View_Do( SetMenu_View(), wish );
    return does == VIEW_STAYS || ( does == VIEW_GOES_BACK && GoBack() );
}

static void Run( void )
{
    int         tapX, tapY;
    unsigned    held, last = 0, pressed;
    int         frame, heldFor = 0, open = 1, goesOn, wasAbove = 0;
    viewWish_t  wish;

    wanted = sure = within = 0;
    problem = NULL;
    isRunning = 1;
    isBelow = ( lowerTakes & TAKES_MENU ) != 0;
    LowerPort_Open();
    OpenPage();
    Touch_TakeTap( &tapX, &tapY );                      // one on the large map was not for here
    for ( frame = 0; open; frame++ ) {
        ChooseSide();
        if ( !SetMenu_View() ) {
            Draw( frame );
            MenuDraw_Show();
        } else if ( wasAbove || !frame || LowerDim_HasChanged() ) {
            Screen_ShowInstead( NULL, 0, 0, 0, 1 );     // the game's own picture stays there
        }
        wasAbove = !SetMenu_View();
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
        if ( Touch_TakeTap( &tapX, &tapY ) && !pressed && !problem && !SetMenu_View() ) {
            pressed = Tap( tapX, tapY, frame );
        } else if ( problem && tapX ) {
            pressed = BUTTON_CROSS;
        }
        goesOn = 1;
        if ( LowerPort_TakeWish( SetMenu_View(), &wish ) ) {
            pressed = problem ? BUTTON_CROSS : 0;
            goesOn = problem || DoWish( &wish );
        } else if ( pressed & BUTTON_CIRCLE && LowerPort_CloseList() ) {
            pressed = 0;
        }
        if ( problem && ( pressed || wanted ) ) {
            open = 0;                                   // it has been read
        } else if ( !goesOn || !PressAny( pressed ) || wanted ) {
            problem = Settings_Save();
            open = problem != NULL;
        }
        wanted = 0;
    }
    AchieveMenu_Close();
    ModMenu_Close();
    MenuDraw_End();
    isRunning = 0;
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
