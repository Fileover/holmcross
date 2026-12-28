// before.c -- for the 64-bit program, in place of port/sys/before.S: the port's own work in the middle of a frame of the game
//
// The game's calls of these functions come here first (WRAPPED in port/Makefile), and from here they go on to the function itself. Here they
// need no assembly: no function of the game reads what earlier calls have left on the stack, for in this program no variable starts with
// that (port/wasm.mk). What each of them is for stands in before.S.
#include "common.h"
#include "main/main.h"
#include "main/fld_script.h"
#include "main/menu_screen.h"
#include "../../game/lowerask.h"
#include "../../game/sides.h"

#define MARKS           256
#define FRAMES          12
#define WISH_KEPT       60              // frames

s32 Btl_StateRewards( btlCtx_t *ctx );             // the game knows it by a table only

#define REAL( name )    extern __typeof__( name ) __real_##name

REAL( Fld_AddLayers );
REAL( Fld_RunAnim );
REAL( Snd_Play );
REAL( Snd_PlayPanned );
REAL( Btl_DrawWipe );
REAL( Btl_UseItem );
REAL( Menu_EnterScreen );
REAL( Menu_SetDrawTarget );
REAL( Menu_WinDrawPanels );
REAL( Menu_DrawHelp );
REAL( Btl_DrawTargetCursor );
REAL( Fld_AddQuadLists );
REAL( Btl_AnimateObjs );
REAL( Btl_DrawObjs );
REAL( Btl_DrawLineSets );
REAL( Fld_StepEncounters );
REAL( Btl_StateRewards );
REAL( Game_RestoreSave );
void __real_ut0_Card_Save( void );
REAL( Menu_TypeText );
REAL( Menu_DrawText );
REAL( Menu_LoadText );
REAL( Menu_DrawTextLines );
REAL( Sys_VSprintf );
REAL( Menu_ReadChar );
REAL( Menu_GetGlyph );
REAL( Menu_DrawPanel );
REAL( Menu_OpenTextBox );
REAL( Menu_ScreenInput );
REAL( Fld_RunScript );

extern int      stageOn, windowsNoted, sidesRunning, wipeRunning, wipeQuick, itemFix, largeMap, mapAsked, idleInMenus, idleMoving, idleDrawing, wordsOn, translationOn;
extern int      encounterRate, expRate, gellaRate;
extern s32      *const windowFrames;
extern const menuPanel_t    *windowFrameOf[2][FRAMES];

void Sides_Frame( u_long **ot, s32 buf );
void Sides_FirstPicture( fldAnim_t *anim );
void Ground_Add( void );
void QuickWipe_Draw( u_long *ot, s32 buf );
s32  ItemFix_UseItem( btlCtx_t *ctx, btlUnit_t *unit );
void Idle_Step( btlCtx_t *ctx );
void Idle_BeforeFigures( u_long **ot, s32 buf );
void Idle_AfterFigures( void );
void Rates_StepEncounters( void );
void Rates_BeforeRewards( btlCtx_t *ctx );
void SaveNames_BeforeRestore( void );
void SaveNames_BeforeWrite( void );
void Words_TypeText( void );
s32  Words_DrawText( u8 *str, s32 x, s32 y, s32 max, s32 stop, s32 flags );
s32  Words_LoadText( u8 *str, s32 x, s32 y, s32 max, s32 stop, s32 flags );
s32  Words_DrawTextLines( s32 flags );
char *Words_VSprintf( char *dst, char *fmt, va_list args );
s32  Words_ReadChar( u8 *str, s32 *len, u16 *code );
u8   *Words_GetGlyph( u16 c );
s32  LowerMenu_MoveCursor( menuWindow_t *win, s32 count, s32 rows, s32 cols, s32 idx );

windowMark_t    windowMarks[MARKS];
int             windowMarkCount;
menuPanel_t     figureMark, helpMark;   // of these two only the addresses count
static int      pointing;               // the next Menu_SetDrawTarget is the one of a mark over a figure

void __wrap_Fld_AddLayers( u_long **ot, s32 buf )
{
    if ( stageOn && !sidesRunning ) {
        Sides_Frame( ot, buf );
    }
    __real_Fld_AddLayers( ot, buf );
}

void Ground_Run( void )
{
    Ground_Add();
}

s32 __wrap_Fld_RunAnim( fldAnim_t *anim, s32 y, s32 fixedDepth, view_t *view )
{
    if ( sidesRunning ) {
        Sides_FirstPicture( anim );
    }
    return __real_Fld_RunAnim( anim, y, fixedDepth, view );
}

void __wrap_Snd_Play( s32 id )
{
    if ( !sidesRunning ) {
        __real_Snd_Play( id );
    }
}

void __wrap_Snd_PlayPanned( s32 id, s32 pan )
{
    if ( !sidesRunning ) {
        __real_Snd_PlayPanned( id, pan );
    }
}

void __wrap_Btl_DrawWipe( u_long *ot, s32 buf )
{
    wipeRunning = 1;
    if ( wipeQuick ) {
        QuickWipe_Draw( ot, buf );
    } else {
        __real_Btl_DrawWipe( ot, buf );
    }
}

s32 __wrap_Btl_UseItem( btlCtx_t *ctx, btlUnit_t *unit )
{
    return itemFix ? ItemFix_UseItem( ctx, unit ) : __real_Btl_UseItem( ctx, unit );
}

void __wrap_Menu_EnterScreen( s16 id, u8 arg1, u8 arg2 )
{
    if ( largeMap && id == MSCREEN_MAGIC_MAP ) {
        mapAsked = WISH_KEPT;
    } else {
        __real_Menu_EnterScreen( id, arg1, arg2 );
    }
}

/* ===== The fighters of a battle (port/game/idle.c) ===== */

s32 __wrap_Btl_AnimateObjs( btlCtx_t *ctx )
{
    if ( idleInMenus ) {
        Idle_Step( ctx );
    }
    return __real_Btl_AnimateObjs( ctx );
}

void __wrap_Btl_DrawObjs( u_long **ot, s32 buf, SVECTOR *v, VECTOR *out )
{
    if ( idleMoving ) {
        Idle_BeforeFigures( ot, buf );
    }
    __real_Btl_DrawObjs( ot, buf, v, out );
}

void __wrap_Btl_DrawLineSets( u_long **ot, s32 buf, SVECTOR *v, VECTOR *out )
{
    if ( idleDrawing ) {
        Idle_AfterFigures();
    }
    __real_Btl_DrawLineSets( ot, buf, v, out );
}

/* ===== How many battles come, and what they give (port/game/rates.c) ===== */

#define USUAL_ENCOUNTERS    3           // the original's rates, as places in the lists of settings.c
#define USUAL_REWARD        2

void __wrap_Fld_StepEncounters( void )
{
    if ( encounterRate != USUAL_ENCOUNTERS ) {
        Rates_StepEncounters();
    } else {
        __real_Fld_StepEncounters();
    }
}

s32 __wrap_Btl_StateRewards( btlCtx_t *ctx )
{
    if ( expRate != USUAL_REWARD || gellaRate != USUAL_REWARD ) {
        Rates_BeforeRewards( ctx );
    }
    return __real_Btl_StateRewards( ctx );
}

void __wrap_Game_RestoreSave( void )
{
    SaveNames_BeforeRestore();
    __real_Game_RestoreSave();
}

#define CARD_STEP       ( *(s16 *)0x801BFA1E )      // cardStep of UT0.OVR
#define STEP_WRITE      7

void __wrap_ut0_Card_Save( void )
{
    if ( CARD_STEP == STEP_WRITE ) {
        SaveNames_BeforeWrite();
    }
    __real_ut0_Card_Save();
}

/* ===== Which window the game draws now (port/game/windows.c) ===== */

static void Note( u_long *ot, menuPanel_t *panel )
{
    windowMark_t *mark;

    if ( windowsNoted && windowMarkCount < MARKS ) {
        mark = &windowMarks[windowMarkCount++];
        mark->ot = ot;
        mark->front = *ot;
        mark->panel = panel;
        mark->frames = *windowFrames;
    }
}

void __wrap_Menu_SetDrawTarget( u_long *ot, menuPanel_t *panel )
{
    Note( ot, pointing ? &figureMark : panel );
    pointing = 0;
    __real_Menu_SetDrawTarget( ot, panel );
}

void __wrap_Btl_DrawTargetCursor( u_long *ot, menuPanel_t *panel, s32 id, s32 arg3 )
{
    pointing = 1;
    __real_Btl_DrawTargetCursor( ot, panel, id, arg3 );
}

void __wrap_Menu_WinDrawPanels( menuWindow_t *win, u_long *ot, s32 arg2, menuPanel_t *panels, RECT *rects, s32 count )
{
    Note( ot, (menuPanel_t *)win );             // a window begins with its panel
    __real_Menu_WinDrawPanels( win, ot, arg2, panels, rects, count );
}

void __wrap_Menu_DrawHelp( u_long *ot, s32 arg1 )
{
    Note( ot, &helpMark );
    __real_Menu_DrawHelp( ot, arg1 );
}

void __wrap_Fld_AddQuadLists( u_long **ot, s32 buf )
{
    if ( windowMarkCount ) {
        Note( windowMarks[windowMarkCount - 1].ot, NULL );
    }
    __real_Fld_AddQuadLists( ot, buf );
}

/* ===== Other words and another language in the texts (port/game/words.c) ===== */

void __wrap_Menu_TypeText( void )
{
    if ( lowerTakes ) {
        LowerAsk_BeforeText();
    }
    if ( wordsOn || translationOn ) {
        Words_TypeText();
    } else {
        __real_Menu_TypeText();
    }
}

s32 __wrap_Menu_DrawText( u8 *str, s32 x, s32 y, s32 max, s32 stop, s32 flags )
{
    return wordsOn || translationOn ? Words_DrawText( str, x, y, max, stop, flags ) : __real_Menu_DrawText( str, x, y, max, stop, flags );
}

s32 __wrap_Menu_LoadText( u8 *str, s32 x, s32 y, s32 max, s32 stop, s32 flags )
{
    return wordsOn || translationOn ? Words_LoadText( str, x, y, max, stop, flags ) : __real_Menu_LoadText( str, x, y, max, stop, flags );
}

s32 __wrap_Menu_DrawTextLines( s32 flags )
{
    return wordsOn || translationOn ? Words_DrawTextLines( flags ) : __real_Menu_DrawTextLines( flags );
}

char *__wrap_Sys_VSprintf( char *dst, char *fmt, va_list args )
{
    return wordsOn || translationOn ? Words_VSprintf( dst, fmt, args ) : __real_Sys_VSprintf( dst, fmt, args );
}

s32 __wrap_Menu_ReadChar( u8 *str, s32 *len, u16 *code )
{
    return translationOn ? Words_ReadChar( str, len, code ) : __real_Menu_ReadChar( str, len, code );
}

u8 *__wrap_Menu_GetGlyph( u16 c )
{
    return translationOn ? Words_GetGlyph( c ) : __real_Menu_GetGlyph( c );
}

/* ===== What the game asks, on the second screen (port/game/lowerask.c) ===== */

void __wrap_Menu_DrawPanel( menuPanel_t *panel, u_long *ot, s32 buf, s32 depth )
{
    if ( *windowFrames < FRAMES ) {
        windowFrameOf[buf][*windowFrames] = panel;
    }
    __real_Menu_DrawPanel( panel, ot, buf, depth );
}

void __wrap_Menu_OpenTextBox( menuTextBox_t *box, char *str, RECT *rect, s32 color )
{
    lowerSaid = str;
    __real_Menu_OpenTextBox( box, str, rect, color );
}

s32 __wrap_Menu_ScreenInput( s32 pad )
{
    return lowerTakes && LowerAsk_BeforeInput() ? LowerAsk_ScreenInput( pad ) : __real_Menu_ScreenInput( pad );
}

s32 __wrap_Fld_RunScript( s32 pad )
{
    return lowerTakes && LowerAsk_BeforeScript() ? LowerAsk_RunScript( pad ) : __real_Fld_RunScript( pad );
}

s32 __wrap_Menu_MoveCursor( menuWindow_t *win, s32 count, s32 rows, s32 cols, s32 idx )
{
    if ( lowerHasLine ) {
        moveArgs_t of = { win, count, rows, cols };

        LowerAsk_BeforeCursor( &of );
    }
    return LowerMenu_MoveCursor( win, count, rows, cols, idx );
}
