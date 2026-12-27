// rates.c -- how often monsters attack, and how much Exp and Gella a battle gives (options "Encounter rate", "Exp" and "Gella")
//
// At the original's rates nothing here runs (port/sys/before.S), so the game is the same to the last random number.
#include "common.h"
#include "main/main.h"
#include "state.h"

extern int  encounterRate, expRate, gellaRate;      // port/sys/settings.c: places in these lists
static const u8 quarters[] = { 0, 1, 2, 4, 6, 8 };  // off, 1/4, 1/2, 1, 3/2, 2
static const u8 halves[] = { 0, 1, 2, 3, 4, 6 };    // off, 1/2, 1, 3/2, 2, 3

/* ===== The monsters of the field and the world map ===== */

extern void __real_Fld_StepEncounters( void );

static s32  dotsDue = 0;                            // in quarters, walked and not yet handed on
static s32  framesDue = 0;                          // the same of frames

STATE_PART( 1, dotsDue, framesDue );

// The game counts the way walked, and from a certain length on each frame of walking brings a battle at 1 chance in 128. Both go as many
// times as fast here: at 1/4 the game's function sees every fourth frame, at 2 x each one twice, and with that the share of the way. So Curse,
// Invisible and what each place has of its own count as ever, and there are as many times the battles on the same way.
//
// Only random battles come from there. Off, no way is counted either: switched on again, a battle is as far off as after the last one.
void Rates_StepEncounters( void )
{
    fldPlayer_t *player = gameState.player;
    s32         x = player->stepX, z = player->stepZ, on = encountersOn, frames = 0, dots;

    if ( quarters[encounterRate] == 0 ) {
        fldEncounter.walkedX = fldEncounter.walkedZ = 0;
        dotsDue = framesDue = 0;
    } else if ( x != 0 || z != 0 ) {
        dotsDue += ( ( x < 0 ? -x : x ) + ( z < 0 ? -z : z ) ) * quarters[encounterRate];
        framesDue += quarters[encounterRate];
        frames = framesDue / 4;
        framesDue %= 4;
    }
    if ( frames == 0 ) {
        encountersOn = 0;                           // the rest of the function's work has to be done
        __real_Fld_StepEncounters();
        encountersOn = on;
        return;
    }
    for ( ; frames != 0; frames-- ) {
        dots = dotsDue / 4 / frames;
        dotsDue -= dots * 4;
        player->stepX = dots;
        player->stepZ = 0;
        __real_Fld_StepEncounters();
    }
    player->stepX = x;
    player->stepZ = z;
}

/* ===== The end of a battle ===== */

// A half counts as a whole, so what is something never becomes nothing but when it is off.
static s32 Times( s32 amount, s32 rate )
{
    return ( amount * halves[rate] + 1 ) / 2;
}

// Before each frame of Btl_StateRewards, which shares the Exp in its step 0 and pays the Gella in step 8, each once. It tells what it gives, so
// only what it begins with is changed: the Exp so that everybody's share is exactly so many times as large. The Lucky Card and what doubles the Gella
// come after that, in the function. Of nothing the game says nothing, as after the battles that never gave any.
//
// ctx->extraGella stays as it is: it is the party's own money, which "Gella Eater!" had taken.
void Rates_BeforeRewards( btlCtx_t *ctx )
{
    s32 share, count;

    if ( ctx->step == 0 && ctx->exp != 0 && halves[expRate] != 2 ) {
        count = Btl_CountStandingParty( ctx );
        if ( count != 0 ) {
            share = ctx->exp / count;
            ctx->exp = Times( share != 0 ? share : 1, expRate ) * count;
        }
    } else if ( ctx->step == 8 ) {
        ctx->gella = Times( ctx->gella, gellaRate );
    }
}
