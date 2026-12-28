// crash.c -- for the 64-bit program: a fault of the processor comes to the outside (port/wasm/outside/crash.c), which knows the calls
#include <pthread.h>
#include <stdio.h>
#include "host.h"
#include "port.h"
#include "../../include/portwords.h"

void Crash_PrintPlace( unsigned addr )
{
    const char *name = Module_FunctionAt( addr );

    fprintf( stderr, "    0x%08X  %s\n", addr, name ? name : "" );
}

void Crash_PrintCalls( void )
{
    fflush( stderr );
    Host_PrintCalls();
}

void Crash_PrintGame( void )
{
    fflush( stderr );
    Host_PrintGame();
}

// What the outside calls when it has written down a fault, on whichever thread that was.
__attribute__(( export_name( "Inside_Stopped" ) )) void Inside_Stopped( void )
{
    Package_SayStop( PORT_WORD( "The program has stopped because of a fault in it." ) );
}

void Crash_InitThread( void )
{
    Host_NameGame();                // the rest is done out there for every thread
}

void Crash_Init( void )
{
}

/* ===== Told to end ===== */

// As port/sys/crash.c has it: a thread of its own waits for the signals.
static void *WaitForSignal( void *unused )
{
    char name[60];

    Host_WaitForSignal( name, sizeof( name ) );
    Log_Always( "told to end: %s", name );
    Port_Exit( 0 );
}

void Crash_EndOnSignal( void )
{
    pthread_t thread;

    Host_HoldSignals();
    pthread_create( &thread, NULL, WaitForSignal, NULL );
}
