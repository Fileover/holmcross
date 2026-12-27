// watch.c -- a safety net under the game's boxes: one that can never finish opening or closing is helped on, and the log says so
//
// A box (menuPanel_t) opens and closes by itself, some frames of fading long, and what it holds is drawn, and its buttons heard, only when it is
// open. Menu_StepPanels does that for all boxes in a list. When one of them is not stepped any more, it stands there empty and the game waits
// for it for ever, with its music playing on: a player has seen just that, and nobody has found out why. So this looks, once for each
// round of the main loop, at three things that never happen in a sound game:
//
//     the list or its length has changed. Game_Init fills it before the first round, always with the same boxes, and nothing
//             changes it after that. It is put back as it was
//     a box has been opening or closing for 60 rounds; it takes 9. It is carried to where it was going
//     the text box is open to type, and has no line to type in. It gets its lines, and the text begins anew
//
// All boxes are in the list when the first round ends, so the copy of it made then knows every one, whatever becomes of the list. Rounds
// in which the main loop leaves the boxes alone (the screen dissolves into a battle, the debug view) do not count.
//
// In a sound game this only reads. It runs beside the game's stack (Port_Apart), so that a run is the same with it as without.
#include "common.h"
#include "main/main.h"
#include "main/fld_script.h"
#include "main/gfx_screen.h"
#include "main/menu_screen.h"
#include "main/menu_shop.h"
#include "main/sys_lz.h"
#include "main/sys_main.h"
#include "../include/watch.h"

#define BOXES_MOST      122             // as many as have room in panelList
#define TOO_LONG        60              // rounds
#define TIMES_MOST      10              // in the log, for each program: it must not fill the disk
#define TEXT_LINES      5               // as many as a text box can have
#define SYSTEM_WORD     ( *(const u32 *)0x80000004 )    // the console's address 4: the shops took the height of their text box from it

extern int snprintf( char *text, unsigned size, const char *format, ... );
extern const char *lowerSaid;                 // the text that the text box was opened with (lowerask.c)
extern int  Clock_Speed( void );
extern int  Forward_IsOn( void );

static menuPanel_t  *boxes[BOXES_MOST] = { NULL };      // the list as it was
static s32          boxCount = 0;                       // 0: not looked at yet
static u8           between[BOXES_MOST] = { 0 };        // rounds that each of them has been opening or closing
static s32          times = 0;

/* ===== The log ===== */

// Boxes that are not closed, by their number in the list: state, brightness, flags
static void DescribeBoxes( char *text, s32 size )
{
    s32 i, at = 0;

    *text = 0;
    for ( i = 0; i < boxCount && at < size - 40; i++ ) {
        if ( boxes[i]->state != PANEL_CLOSED ) {
            at += snprintf( text + at, size - at, " %d:%d/%d/%X", (int)i, boxes[i]->state, boxes[i]->bright, (u16)boxes[i]->flags );
        }
    }
}

void Watch_PrintGame( void )
{
    char    text[400];
    s32     screen = screenDepth > 0 && screenDepth < 8 ? screenStack[screenDepth] : 0;

    Watch_Print( "  map %d, runFlags %08X, screen %d at depth %d, shopMode %d, shopChoice %d, startState %d, mapChange %d", gameState.map, (unsigned)runFlags,
                 (int)screen, screenDepth, shopMode, shopChoice, startState, mapChange );
    Watch_Print( "  text box: open %d, state %d, lines %d, last line %d, panel %d/%d; battleScript %d, script %08X, resumeOp %d", textBox.open, textBox.state,
                 textBox.lineCount, textBox.lastLine, textBox.panel.state, textBox.panel.bright, (int)scriptBlock.battleScript, (unsigned)fldMap.script,
                 (int)fldMap.resumeOp );
    Watch_Print( "  frameStep %u, vsyncs %u, frameVsyncs %u, drawn %d, vsyncMode %d, lzStreaming %d; address 4: %08X; speed %d x, fast forward %s, mods %s", (unsigned)frameStep,
                 (unsigned)frameTimer.vsyncs, (unsigned)frameTimer.frameVsyncs, (int)frameTimer.drawn, (int)vsyncMode, (int)lzStreaming,
                 (unsigned)SYSTEM_WORD, Clock_Speed(), Forward_IsOn() ? "on" : "off", Watch_ModsAreOn() ? "on" : "off" );
    DescribeBoxes( text, sizeof( text ) );
    Watch_Print( "  boxes: %d in the list, %d at first; not closed:%s", (int)panelCount, (int)boxCount, *text ? text : " none" );
}

// Whether there is still room for one more in the log.
static s32 MayTell( void )
{
    if ( times == TIMES_MOST ) {
        Watch_Print( "watch: and so on; no more of it in the log" );
    }
    return times++ < TIMES_MOST;
}

/* ===== What is looked at ===== */

static void KeepList( void )
{
    s32 i;

    if ( panelCount > BOXES_MOST ) {
        return;
    }
    for ( i = 0; i < panelCount; i++ ) {
        boxes[i] = panelList[i];
    }
    boxCount = panelCount;
}

static void LookAtList( void )
{
    s32 i, first = -1, changed = 0;

    for ( i = 0; i < boxCount; i++ ) {
        if ( panelList[i] != boxes[i] ) {
            first = first < 0 ? i : first;
            changed++;
        }
    }
    if ( !changed && panelCount == boxCount ) {
        return;
    }
    if ( MayTell() ) {
        Watch_Print( "watch: the list of the boxes is damaged: %d in it instead of %d, and %d others than before; put back", (int)panelCount, (int)boxCount, (int)changed );
        if ( changed ) {
            Watch_Print( "  the first: number %d is %08X, was %08X", (int)first, (unsigned)panelList[first], (unsigned)boxes[first] );
        }
        Watch_PrintGame();
    }
    for ( i = 0; i < boxCount; i++ ) {
        panelList[i] = boxes[i];
    }
    panelCount = boxCount;
}

static void LookAtBox( s32 number )
{
    menuPanel_t *box = boxes[number];
    s32         opens = box->state == PANEL_OPENING || box->state == PANEL_FADE_IN;

    if ( !opens && box->state != PANEL_CLOSING && box->state != PANEL_FADE_OUT ) {
        between[number] = 0;
        return;
    }
    if ( ++between[number] < TOO_LONG ) {
        return;
    }
    if ( MayTell() ) {
        Watch_Print( "watch: box %d (%08X) has been %s for %d frames: state %d, brightness %d, flags %X; now it is %s", (int)number, (unsigned)box,
                     opens ? "opening" : "closing", TOO_LONG, box->state, box->bright, (u16)box->flags, opens ? "open" : "closed" );
        Watch_PrintGame();
    }
    between[number] = 0;
    box->bright = opens ? 0x80 : 0;             // as Menu_PanelFadeIn and Menu_PanelClosed leave it
    box->state = opens ? PANEL_OPEN : PANEL_CLOSED;
}

static void LookAtText( void )
{
    if ( !( runFlags & RUNF_TEXTBOX ) || !textBox.open || textBox.state != TEXTBOX_TYPING || textBox.lineCount > 0 ) {
        return;
    }
    if ( MayTell() ) {
        Watch_Print( "watch: the text box has %d lines, so its text can never come; now it has %d", textBox.lineCount, TEXT_LINES );
        Watch_PrintGame();
    }
    if ( lowerSaid ) {
        Menu_StartText( &textBox, (char *)lowerSaid, textBox.color, TEXT_LINES );
    } else {
        textBox.lineCount = TEXT_LINES;
    }
}

void Watch_Boxes( void )
{
    s32 i;

    if ( runFlags & ( RUNF_WIPE | RUNF_DEBUG_VIEW ) ) {
        return;
    }
    if ( !boxCount ) {
        KeepList();
        return;
    }
    LookAtList();
    for ( i = 0; i < boxCount; i++ ) {
        LookAtBox( i );
    }
    LookAtText();
}
