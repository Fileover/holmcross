// encounters.c -- the deed "encounters off / on": random battles gone and back with one press, on a button of the controller or on the second screen's bar
//
// It has no state of its own: it changes the setting "Encounter rate" (rates.c does what that says), so the menu, the button and the bar always
// say the same. Off, the rate that was there before is kept beside it in the settings, and on again it is that one, also after another start of the
// program. If there was none it is the original's.
//
// The buttons are the row "Encounters" of "Controller Config." (port/game/controller.c), and at first it has none. The game does not get them, wherever
// they do something. On a page of the port, in a film and on the title they do nothing. In a battle they work: it is for the way after it.
#include "port.h"
#include "../include/controller.h"
#include "../include/portwords.h"
#include "../include/state.h"

int             encounterButtons[2];
int             encountersBefore = 3;                   // as encounterRate; its first value is the original's here too

static int      last;                                   // the rate when no menu was open; 0: off
static press_t  press;

// The setting has another value. In the menu the way to "Off" leads through all the lower rates, and none of those is meant.
void Encounters_Changed( void )
{
    if ( !encounterRate && last ) {
        encountersBefore = last;
    }
}

void Encounters_VBlank( void )
{
    if ( !setMenuOpen ) {
        last = encounterRate;
    }
}

void Encounters_Toggle( void )
{
    int i, on = encountersBefore ? encountersBefore : Settings_Default( &encounterRate );

    last = encounterRate;
    for ( i = 0; Settings_Get( i )->value != &encounterRate; i++ ) {
    }
    Settings_Set( i, encounterRate ? 0 : on );
}

// Without those that another row of the port's has too, by hand in settings.txt, and those that the game cannot do without.
static unsigned Mine( void )
{
    unsigned others = MiniMap_Buttons() | Input_ButtonsOf( speedButtons ) | Input_ButtonsOf( quickSaveButtons ) | Input_ButtonsOf( quickLoadButtons );
    unsigned mine = Input_ButtonsOf( encounterButtons ) & ~others;

    return mine & ~Controller_Needs( ( mine | others ) & GAME_BUTTONS );
}

// The buttons now, on the game's thread; without those it keeps from the game.
unsigned Encounters_Look( unsigned held )
{
    int         isOthers = !Program_IsPlayed() || Screen_ShowsFilm() || rushing || setMenuOpen || controllerOpen || ( held & TO_TITLE ) == TO_TITLE;
    unsigned    mine = isOthers ? 0 : Mine();

    if ( Press_Counts( &press, held, mine ) ) {
        Encounters_Toggle();
        QuickSave_Say( encounterRate ? PORT_WORD( "Encounters on" ) : PORT_WORD( "Encounters off" ), "" );
    }
    return held & ~mine;
}

STATE_OUT( "settings", encounterButtons, encountersBefore, last );
STATE_OUT( "of the buttons that are held now", press );
