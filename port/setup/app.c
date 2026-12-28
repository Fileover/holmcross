// app.c -- Setup within the app for Android: a program without a window that builds the game and says how far it is, for the app's page to show (port/android/app/Kit.java)
//
//     libsetup.so --from=FOLDER --programs=FOLDER --work=FOLDER --to=FOLDER --disc=FILE [--jobs=N] [--halves=N] [--language=german]
//
// from: parts.txt and the two archives. programs: where Android has put the programs that came in the app; they are called lib*.so there, for only what is called so is unpacked
// and may be started. work, to: build.h says what lies there. The building is the same as everywhere (build.c), and no other program of ours is wanted for it.
//
// It says one line for each thing, its words apart by tabs:
//     at STAGE DONE TOTAL JOBS SECONDS WHAT       now and then, STAGE as in build.h
//     done SECONDS  |  stopped  |  failed LINE...     the last one: LINE... is for the player, and what the app shows
// It stops when its input ends, so also when the app is gone. When no last line comes, Android has ended it; the next one goes on where it was.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "build.h"
#include "system.h"
#include "words.h"

static build_t *building;

static void Listen( void *unused )
{
    char any;

    while ( read( STDIN_FILENO, &any, 1 ) > 0 ) {
    }
    Build_Stop( building );
}

static const char *Value( const char *word, const char *name )
{
    int length = strlen( name );

    return !strncmp( word, name, length ) ? word + length : NULL;
}

static int Follow( void )
{
    static progress_t   now;
    stage_t             stage = -1;
    int                 done = -1;
    char                *p;

    do {
        System_Sleep( 100 );
        Build_Look( building, &now );
        if ( now.stage != stage || now.done != done ) {
            stage = now.stage;
            done = now.done;
            printf( "at\t%d\t%d\t%d\t%d\t%.1f\t%s\n", now.stage, now.done, now.total, now.jobs, now.seconds, now.doing );
        }
        fflush( stdout );
    } while ( now.result == BUILD_RUNS );
    Build_Close( building );
    if ( now.result == BUILD_DONE ) {
        printf( "done\t%.1f\n", now.seconds );
    } else if ( now.result == BUILD_STOPPED ) {
        printf( "stopped\n" );
    } else {
        for ( p = now.message; ( p = strchr( p, '\n' ) ); ) {
            *p = '\t';
        }
        printf( "failed\t%s\n", now.message );
    }
    fflush( stdout );
    return now.result == BUILD_DONE ? 0 : now.result == BUILD_STOPPED ? 3 : 1;
}

int main( int argc, char **argv )
{
    order_t     order = {};
    const char  *value;
    int         i;

    for ( i = 1; i < argc; i++ ) {
        if ( ( value = Value( argv[i], "--from=" ) ) ) {
            order.download = value;
        } else if ( ( value = Value( argv[i], "--programs=" ) ) ) {
            order.programs = value;
        } else if ( ( value = Value( argv[i], "--work=" ) ) ) {
            order.work = value;
        } else if ( ( value = Value( argv[i], "--to=" ) ) ) {
            order.game = value;
        } else if ( ( value = Value( argv[i], "--disc=" ) ) ) {
            order.disc = value;
        } else if ( ( value = Value( argv[i], "--jobs=" ) ) ) {
            order.jobs = atoi( value );
        } else if ( ( value = Value( argv[i], "--language=" ) ) ) {
            Words_Choose( value );
        } else if ( ( value = Value( argv[i], "--halves=" ) ) ) {
            order.halves = atoi( value );
        } else {
            fprintf( stderr, "what is %s?\n", argv[i] );
            return 2;
        }
    }
    if ( !order.download || !order.programs || !order.work || !order.game || !order.disc ) {
        fprintf( stderr, "--from, --programs, --work, --to and --disc are wanted\n" );
        return 2;
    }
    signal( SIGPIPE, SIG_IGN );
    building = Build_Start( &order );
    System_StartThread( Listen, NULL );
    return Follow();
}
