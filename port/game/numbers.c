// numbers.c -- with "Battle Speed" the numbers of a hit stay in the picture for twice as long
//
// The game shows a number, or "MISS!", for 32 of its pictures: a second. At 4 x that is a quarter of one, too short to be read. The game must not have it
// for longer: it lets nobody fall as long as any number is there (Btl_CountNums), and it has room for eleven. So its numbers come and go as
// ever, and the port goes on drawing what the game has just ended, for the picture alone. Nothing of that is in the game's memory: ours come into its list
// when that is drawn (DrawOTag), and are taken out again.
//
// How long: once more as long as the game had it, but never longer in all than at the game's own speed. Counted is the time for the player, not
// the game's pictures: when a menu opens, or a message comes that is to be read, the pictures take longer, and what is left goes by in as many fewer
// of them. At 1 x nothing is left when the game ends a number, and so everything is as it was.
//
// Where: at its fighter, which may move, or the camera does. The game's own Btl_StackNums says where the numbers of a fighter begin; it runs once more
// here, and what it writes is put back. The ones the game has are where it put them, and ours stand above those of the same fighter, the older the
// higher. When a monster falls, or a fighter is gone, its number stays at that place in the world. A number that a newer one would
// push out of the picture, or behind a message, ends.
#include "common.h"
#include "main/main.h"
#include "main/btl_local.h"
#include "main/btl_main.h"
#include "main/btl_unit.h"
#include "gte.h"
#include "../psyq/between.h"
#include "../include/battlepace.h"
#include "scene.h"
#include "numbers.h"

#define RECORDS         11              // btlCtx_t.nums
#define FRAMES          32              // of a number (Btl_ShowNum)
#define SPRITES         5               // of one
#define MOST            16              // ours at once
#define SCREEN_ENTRIES  3               // of rootOts: what lies on the screen
#define FIRST_ROW       8               // what is above is not shown on a screen

// Time for the player: a picture at the game's own speed has PICTURE of it, and one at 2, 3 or 4 x a whole number of it too.
#define PICTURE         12

extern int      BattleSpeed_OfFights( void );       // port/sys/battlespeed.c

typedef struct {
    btlNum_t    num;                    // as the game had it at the end
    s32         clut, tpage;
    s32         left;                   // time
    s32         isStacked;              // the game puts it over and under others. Of the party's numbers it forgets some
    s32         offset;                 // where it begins, for one that is not stacked
    const u8    *model;                 // of its fighter
    s32         isBehind;               // the fighter has fallen or is gone
    s32         isKnown;                // place is
    double      place[3];               // in the world, in the last picture that had it
    s32         isPlaced;               // x, y and depth are of the last picture, or of this one after Place
    s32         x, y, depth;            // on the screen, y with the offset
    s32         went[2], hasBefore;
} stay_t;

static stay_t   stays[MOST];            // the oldest first
static s32      count;
static s32      placed;                 // Place has been, for the picture that the game has put together

static struct {
    s32         frames;                 // that the game had left for it, after the last picture; 0: it was free
    s32         shown;                  // time
} seen[RECORDS];

static POLY_FT4 prims[MOST][SPRITES];
static u_long   *entry, entryWas;       // of the ordering table; NULL: ours are not in the list

void Numbers_Forget( void )
{
    count = placed = 0;
    memset( seen, 0, sizeof( seen ) );
}

static s32 IsStacked( s32 i )
{
    s32 k;

    for ( k = 0; k < partySize; k++ ) {
        if ( partyList.ids[k] == i ) {
            return 1;
        }
    }
    return btlCtx->nums[i].objId >= PARTY_MOST;
}

static s32 IsOfHit( const btlNum_t *num )
{
    return num->kind >= BTLNUM_DAMAGE && num->kind <= BTLNUM_MISS;
}

// The game has drawn this record into its picture. It may have ended it just then.
static s32 IsDrawn( s32 i )
{
    const btlNum_t *num = &btlCtx->nums[i];

    return IsOfHit( num ) && ( num->state != 0 || seen[i].frames == 1 );
}

// How long this picture stays, for the player.
static s32 TimeOfPicture( void )
{
    return BattleSpeed_OfFights() > 1 && BattlePace_Now() == PACE_FASTER ? PICTURE / BattleSpeed_OfFights() : PICTURE;
}

/* ===== The fighters ===== */

static const btlUnit_t *UnitOf( s32 fighter )
{
    const btlGroups_t   *groups = &btlCtx->groups;
    s32                 i, j;

    for ( i = -1; i < groups->count; i++ ) {
        const btlGroup_t *group = &groups->group[i < 0 ? GROUP_PARTY : groups->ids[i]];

        for ( j = 0; j < group->count; j++ ) {
            if ( group->unit[group->ids[j]].objId == fighter ) {
                return &group->unit[group->ids[j]];
            }
        }
    }
    return NULL;
}

// One of the party who falls is still there, and the number of what saves them may come next.
static s32 IsGone( const stay_t *stay )
{
    const btlObj_t  *obj = &btlObjs[stay->num.objId];
    const btlUnit_t *unit = UnitOf( stay->num.objId );

    return !unit || !( obj->flags & OBJF_LIVE ) || obj->mesh.data != stay->model
           || ( !unit->chr && unit->handler == UNITH_DOWN && unit->step > 0 );
}

/* ===== Places in the world ===== */

// The eye, and what turns the world to it. Btl_Draw has the eye in the world's units, and in 256th of them again afterwards.
static void Camera( double eye[3], double turn[3][3] )
{
    const VECTOR    *at = &btlCtx->cam.moves[CAM_EYE].pos;
    s32             i, j;

    eye[0] = at->vx / 256;
    eye[1] = at->vy / 256;
    eye[2] = at->vz / 256;
    for ( i = 0; i < 3; i++ ) {
        for ( j = 0; j < 3; j++ ) {
            turn[i][j] = btlCtx->cam.matrix.m[i][j] / 4096.0;
        }
    }
}

// The matrix is rounded, so its inverse is worked out: with a still camera the number must not move by a dot.
static void ToWorld( stay_t *stay )
{
    double  eye[3], m[3][3], at[3], size = 0;
    s32     i, j;

    if ( !stay->isPlaced || stay->isBehind ) {
        return;
    }
    stay->isKnown = 1;
    Camera( eye, m );
    at[2] = stay->depth * 4;
    at[0] = ( stay->x - btlCtx->offsetX ) * at[2] / btlCtx->projDist;
    at[1] = ( stay->y - btlCtx->offsetY ) * at[2] / btlCtx->projDist;
    for ( i = 0; i < 3; i++ ) {
        size += m[0][i] * ( m[1][( i + 1 ) % 3] * m[2][( i + 2 ) % 3] - m[1][( i + 2 ) % 3] * m[2][( i + 1 ) % 3] );
    }
    for ( i = 0; i < 3; i++ ) {
        stay->place[i] = eye[i];
        for ( j = 0; j < 3 && size != 0; j++ ) {
            stay->place[i] += at[j] / size * ( m[( j + 1 ) % 3][( i + 1 ) % 3] * m[( j + 2 ) % 3][( i + 2 ) % 3]
                                               - m[( j + 1 ) % 3][( i + 2 ) % 3] * m[( j + 2 ) % 3][( i + 1 ) % 3] );
        }
    }
}

static s32 Rounded( double value )
{
    return value < 0 ? -(s32)( 0.5 - value ) : (s32)( value + 0.5 );
}

static s32 FromWorld( stay_t *stay )
{
    double  eye[3], m[3][3], at[3];
    s32     i, j;

    Camera( eye, m );
    for ( i = 0; i < 3; i++ ) {
        at[i] = 0;
        for ( j = 0; j < 3; j++ ) {
            at[i] += m[i][j] * ( stay->place[j] - eye[j] );
        }
    }
    if ( at[2] < btlCtx->projDist / 2 || at[2] >= 4 * BTL_OT_LEN ) {
        return 0;                       // as the game: too near, or too far
    }
    stay->x = btlCtx->offsetX + Rounded( at[0] * btlCtx->projDist / at[2] );
    stay->y = btlCtx->offsetY + Rounded( at[1] * btlCtx->projDist / at[2] );
    stay->depth = at[2] / 4;
    return 1;
}

/* ===== Where the numbers are ===== */

static s32 ScaleAt( s32 depth )
{
    s32 scale = 0x4000 / depth;

    return scale < 0x40 ? 0x40 : scale > 0x80 ? 0x80 : scale;
}

typedef struct {
    s32     x, y, depth;                // 0: it is not in the picture
    s32     offset;                     // where the numbers of this fighter begin
    s32     above;                      // how many are there already
} feet_t;

static struct {
    DVECTOR xy;
    s32     depth;
} was[FIGHTERS];

// The game's own reckoning for the fighters that have numbers of ours, together with those that have the game's: kind 0 is the party, 1 the monsters.
static void FindFeet( feet_t feet[FIGHTERS], s32 kind )
{
    btlCtx_t        *ctx = btlCtx;
    s32             ids[RECORDS], offsets[RECORDS], i, n = 0, records = 0;
    btlNumCount_t   counts[RECORDS];
    s8              recordOf[FIGHTERS];
    u8              list[RECORDS + MOST];

    memset( recordOf, -1, sizeof( recordOf ) );
    for ( i = 0; i < RECORDS; i++ ) {
        ids[i] = ctx->nums[i].objId;
        offsets[i] = numOffsets[i];
        counts[i] = numCounts[i];
    }
    for ( i = 0; i < RECORDS + count; i++ ) {
        const stay_t    *stay = i < RECORDS ? NULL : &stays[i - RECORDS];
        s32             fighter = stay ? stay->num.objId : ids[i];

        if ( ( stay ? stay->isBehind || !stay->isStacked : !IsDrawn( i ) || !IsStacked( i ) ) || ( fighter < PARTY_MOST ) != ( kind == 0 ) || fighter >= RECORDS
             || btlObjs[fighter].depth <= 0 || ( recordOf[fighter] < 0 && records == RECORDS ) ) {
            continue;
        }
        if ( recordOf[fighter] < 0 ) {
            numCounts[fighter].count = numCounts[fighter].placed = 0;
            recordOf[fighter] = records++;
        }
        numCounts[fighter].count++;
        list[n++] = recordOf[fighter];
    }
    for ( i = 0; i < FIGHTERS; i++ ) {
        if ( recordOf[i] >= 0 ) {
            ctx->nums[recordOf[i]].objId = i;
        }
    }
    if ( n > 0 ) {
        Btl_StackNums( ctx, list, n, kind );
    }
    for ( i = 0; i < FIGHTERS; i++ ) {
        if ( recordOf[i] >= 0 ) {
            feet[i].x = btlObjs[i].screen.xy.vx;
            feet[i].y = btlObjs[i].screen.xy.vy;
            feet[i].depth = btlObjs[i].depth;
            feet[i].offset = numOffsets[recordOf[i]];   // of the last one of its own: no other is below that
        }
    }
    for ( i = 0; i < RECORDS; i++ ) {
        ctx->nums[i].objId = ids[i];
        numOffsets[i] = offsets[i];
        numCounts[i] = counts[i];
    }
}

static void AllFeet( feet_t feet[FIGHTERS] )
{
    gteState_t  unit = gte;
    gteNotes_t  notes = gteNotes;
    s32         between = betweenOn, i, isAny = 0;

    memset( feet, 0, FIGHTERS * sizeof( *feet ) );
    for ( i = 0; i < FIGHTERS; i++ ) {
        was[i].xy = btlObjs[i].screen.xy;
        was[i].depth = btlObjs[i].depth;
        feet[i].x = was[i].xy.vx;
        feet[i].y = was[i].xy.vy;
        feet[i].depth = was[i].depth;
    }
    for ( i = 0; i < count; i++ ) {
        isAny |= stays[i].isBehind || !stays[i].isStacked ? 0 : stays[i].num.objId < PARTY_MOST ? 1 : 2;
    }
    betweenOn = 0;                      // what is reckoned here is no corner of the picture
    SetGeomOffset( btlCtx->offsetX, btlCtx->offsetY );
    SetGeomScreen( btlCtx->projDist );
    if ( isAny & 1 ) {
        FindFeet( feet, 0 );
    }
    if ( isAny & 2 ) {
        FindFeet( feet, 1 );
    }
    for ( i = 0; i < FIGHTERS; i++ ) {
        btlObjs[i].screen.xy = was[i].xy;
        btlObjs[i].depth = was[i].depth;
    }
    betweenOn = between;
    gte = unit;
    gteNotes = notes;
    for ( i = 0; i < RECORDS; i++ ) {   // where the game has numbers of its own they are where it put them
        s32 fighter = btlCtx->nums[i].objId;

        if ( IsDrawn( i ) && fighter < FIGHTERS && feet[fighter].depth > 0 ) {
            if ( feet[fighter].above++ == 0 || numOffsets[i] > feet[fighter].offset ) {
                feet[fighter].offset = numOffsets[i];
            }
        }
    }
}

// What a newer number pushes higher than this could not be read any more.
static s32 FirstRow( void )
{
    return btlMsgBox.state ? gameSettings.screenY + btlMsgBox.panel.rect.y + btlMsgBox.panel.rect.h : FIRST_ROW;
}

static void End( s32 i )
{
    for ( count--; i < count; i++ ) {
        stays[i] = stays[i + 1];
    }
}

// Once for each picture, when the first one asks: the bars do so before it is drawn.
static void Place( void )
{
    feet_t  feet[FIGHTERS];
    s32     i;

    if ( placed ) {
        return;
    }
    placed = 1;
    if ( count == 0 ) {
        return;
    }
    if ( !Scene_IsFighting() ) {
        Numbers_Forget();
        return;
    }
    for ( i = count - 1; i >= 0; i-- ) {
        if ( !stays[i].isBehind && IsGone( &stays[i] ) ) {
            stays[i].isBehind = 1;
            if ( !stays[i].isKnown ) {
                End( i );
            }
        }
    }
    AllFeet( feet );
    for ( i = count - 1; i >= 0; i-- ) {        // the youngest first: it stands lowest
        stay_t  *stay = &stays[i];
        feet_t  *foot = &feet[stay->num.objId];
        s32     x = stay->x, y = stay->y;

        stay->hasBefore = stay->isPlaced;
        if ( stay->isBehind ) {
            stay->isPlaced = FromWorld( stay );
        } else if ( ( stay->isPlaced = foot->depth > 0 ) != 0 ) {
            s32 scale = ScaleAt( foot->depth );

            stay->depth = foot->depth;
            stay->x = foot->x;
            if ( !stay->isStacked && !foot->above ) {
                foot->offset = stay->offset;
            }
            stay->y = foot->y + foot->offset - scale / 5 * foot->above;
            if ( foot->above++ && stay->y + stay->num.y[0] * scale / 64 < FirstRow() ) {
                End( i );
                continue;
            }
        }
        stay->went[0] = x - stay->x;
        stay->went[1] = y - stay->y;
    }
}

/* ===== In the picture ===== */

// The same as Btl_DrawNums for a number that has come to rest.
static void Draw( stay_t *stay, POLY_FT4 *prim )
{
    s32 scale = ScaleAt( stay->depth ), i;

    for ( i = 0; i < stay->num.count && i < SPRITES; i++, prim++ ) {
        s32 x = stay->x + stay->num.x[i] * scale / 64, y = stay->y + stay->num.y[i] * scale / 64;
        s32 w = stay->num.rects[i].w * scale / 64 / 2 * 2, h = stay->num.rects[i].h * scale / 64;

        Btl_SetNumSprite( &stay->num, i, prim );
        setXY4( prim, x, y, x + w, y, x, y + h, x + w, y + h );
        prim->clut = stay->clut;
        prim->tpage = stay->tpage;
        addPrim( entry, prim );
    }
}

// The game opens a menu when its numbers have gone, but one of ours may still be there.
static s32 IsWindowOpen( void )
{
    s32 i;

    for ( i = 0; i < windowCount; i++ ) {
        if ( ( windowList[i]->flags & WINF_SHOWN ) && windowList[i]->panel.state != PANEL_CLOSED ) {
            return 1;
        }
    }
    return 0;
}

// The game's numbers and messages are in the last entry of its table. Ours come in front of them there, which is under them; and
// under the windows of a menu, in the first of the entries that these are in.
void Numbers_PutIn( void )
{
    s32 i;

    if ( !( runFlags & RUNF_BATTLE ) || btlLoadState != -1 ) {
        Numbers_Forget();
        return;
    }
    Place();
    if ( count == 0 ) {
        return;
    }
    entry = rootOts[displayState.buffer] + ( IsWindowOpen() ? SCREEN_ENTRIES - 1 : 0 );
    entryWas = *entry;
    for ( i = count - 1; i >= 0; i-- ) {
        if ( stays[i].isPlaced ) {
            Draw( &stays[i], prims[i] );
        }
    }
}

static void Stay( s32 i, s32 left )
{
    const btlNum_t  *num = &btlCtx->nums[i];
    const btlObj_t  *obj = &btlObjs[num->objId];
    stay_t          *stay;

    if ( count == MOST ) {
        End( 0 );
    }
    stay = &stays[count++];
    memset( stay, 0, sizeof( *stay ) );
    stay->num = *num;
    // the colours as in Btl_DrawNums
    if ( num->kind == BTLNUM_MISS ) {
        stay->clut = GetClut( 0x3C0, fontClutRows[textColour] + 0x100 );
        stay->tpage = GetTPage( 0, 1, 0x3C0, 0x100 );
    } else {
        stay->clut = GetClut( 0x3E0, ( num->kind == BTLNUM_HEAL ? 14 : 13 ) + 0x100 );
        stay->tpage = GetTPage( 0, 1, 0x380, 0x100 );
    }
    stay->left = left;
    stay->isStacked = IsStacked( i );
    stay->offset = numOffsets[i];
    stay->model = obj->mesh.data;
    stay->isPlaced = obj->depth > 0;
    stay->x = obj->screen.xy.vx;
    stay->y = obj->screen.xy.vy + numOffsets[i];
    stay->depth = obj->depth;
    ToWorld( stay );
}

// Once more as long as the game had it, and in all no longer than at the game's own speed.
static s32 LeftOf( s32 shown )
{
    return shown < FRAMES * PICTURE - shown ? shown : FRAMES * PICTURE - shown;
}

void Numbers_TakeOut( void )
{
    s32 time, i;

    if ( entry ) {
        *entry = entryWas;
        entry = NULL;
    }
    placed = 0;
    if ( !( runFlags & RUNF_BATTLE ) || btlLoadState != -1 || !Scene_IsFighting() ) {
        Numbers_Forget();
        return;
    }
    time = TimeOfPicture();
    for ( i = count - 1; i >= 0; i-- ) {
        ToWorld( &stays[i] );
        if ( ( stays[i].left -= time ) <= 0 ) {
            End( i );
        }
    }
    for ( i = 0; i < RECORDS; i++ ) {
        const btlNum_t *num = &btlCtx->nums[i];

        if ( !IsDrawn( i ) ) {
            seen[i].frames = 0;
        } else if ( num->state == 0 ) {
            seen[i].frames = 0;
            if ( LeftOf( seen[i].shown + time ) > 0 ) {
                Stay( i, LeftOf( seen[i].shown + time ) );
            }
        } else if ( num->frames != seen[i].frames ) {
            // a new one, or one of a save state
            seen[i].shown = num->frames == seen[i].frames - 1 ? seen[i].shown + time : ( FRAMES - num->frames ) * time;
            seen[i].frames = num->frames;
        }
    }
}

/* ===== For others ===== */

int Numbers_Has( const unsigned long *word )
{
    return (u32)word - (u32)prims < sizeof( prims );
}

int Numbers_Went( const unsigned long *word, int went[2] )
{
    const stay_t *stay = &stays[( (u32)word - (u32)prims ) / sizeof( prims[0] )];

    if ( !Numbers_Has( word ) || !stay->hasBefore ) {
        return 0;
    }
    went[0] = stay->went[0];
    went[1] = stay->went[1];
    return 1;
}

int Numbers_StaysOn( int i )
{
    return btlCtx->nums[i].state == 0 && IsDrawn( i ) && LeftOf( seen[i].shown + TimeOfPicture() ) > 0;
}

cover_t *Numbers_Covers( cover_t *to, const cover_t *end )
{
    s32 i, k;

    Place();
    for ( i = 0; i < count && to < end; i++ ) {
        const btlNum_t  *num = &stays[i].num;
        s32             scale, left = num->x[0], right = left;

        if ( !stays[i].isPlaced || num->count == 0 ) {
            continue;
        }
        for ( k = 0; k < num->count; k++ ) {
            right = num->x[k] + num->rects[k].w > right ? num->x[k] + num->rects[k].w : right;
        }
        scale = ScaleAt( stays[i].depth );
        to->x0 = stays[i].x + left * scale / 64 - 1;
        to->y0 = stays[i].y + num->y[0] * scale / 64 - 1;
        to->x1 = to->x0 + ( right - left ) * scale / 64 + 2;
        to->y1 = to->y0 + num->rects[0].h * scale / 64 + 2;
        to++;
    }
    return to;
}
