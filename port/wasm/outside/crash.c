// crash.c -- what happened when the 64-bit program faults: the place and the calls that led to it (the end that follows: stop.c)
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <unwind.h>
#ifdef __APPLE__
#include <sys/ucontext.h>
#else
#include <ucontext.h>
#endif
#include "outside.h"

#define CALLS_MOST      40

static void PrintPlace( void *place )
{
    Dl_info info;

    if ( dladdr( place, &info ) && info.dli_sname && !strncmp( info.dli_sname, INSIDE_PREFIX, strlen( INSIDE_PREFIX ) ) ) {
        fprintf( stderr, "    " );
        Crash_PrintName( info.dli_sname + strlen( INSIDE_PREFIX ) );
        fprintf( stderr, " + 0x%lX\n", (unsigned long)( (char *)place - (char *)info.dli_saddr ) );
    } else if ( place && dladdr( place, &info ) && info.dli_fname ) {
        const char *file = strrchr( info.dli_fname, '/' );              // ours outside, or a library of the system

        fprintf( stderr, "    %s (%s)\n", info.dli_sname ? info.dli_sname : "?", file ? file + 1 : info.dli_fname );
    }
}

typedef void take_t( void *place );                     // what is done with each place that is found

typedef struct {
    take_t  *take;
    int     count;
} calls_t;

static _Unwind_Reason_Code TakeCall( struct _Unwind_Context *context, void *data )
{
    calls_t *calls = data;

    calls->take( (void *)_Unwind_GetIP( context ) );
    return ++calls->count == CALLS_MOST ? _URC_END_OF_STACK : _URC_NO_REASON;
}

static _Thread_local const ucontext_t *faulted;         // the registers at a fault

// On a Mac the way back need not lead through a signal, but there every function keeps a frame: where its caller's is, and behind that the place to go back to.
static int TakeFrames( const ucontext_t *regs, take_t *take )
{
#ifdef __APPLE__
    uintptr_t   *frame, *next;
    int         count;

    if ( !regs ) {
        return 0;
    }
#ifdef __aarch64__
    take( (void *)__darwin_arm_thread_state64_get_pc( regs->uc_mcontext->__ss ) );
    frame = (uintptr_t *)__darwin_arm_thread_state64_get_fp( regs->uc_mcontext->__ss );
#else
    take( (void *)regs->uc_mcontext->__ss.__rip );
    frame = (uintptr_t *)regs->uc_mcontext->__ss.__rbp;
#endif
    for ( count = 1; count < CALLS_MOST && frame && (uintptr_t)frame % sizeof( *frame ) == 0; count++ ) {
        next = (uintptr_t *)frame[0];
        take( (void *)frame[1] );
        if ( next <= frame ) {
            break;
        }
        frame = next;
    }
    return 1;
#else
    return 0;
#endif
}

static void TakeCalls( const ucontext_t *regs, take_t *take )
{
    calls_t calls = { take, 0 };

    if ( !TakeFrames( regs, take ) ) {
        _Unwind_Backtrace( TakeCall, &calls );
    }
}

void Crash_PrintCalls( void )
{
    TakeCalls( faulted, PrintPlace );
    fflush( stderr );
}

void w2c_env_Host_PrintCalls( struct w2c_env *unused )
{
    Crash_PrintCalls();
}

/* ===== The calls of the game's thread, asked by another one (port/sys/watch.c) ===== */

#define ASKS            SIGURG              // nobody else uses it, neither here nor in Android's own part of an app, and one that comes late does no harm

static pthread_t        gameThread;
static int              hasGame;
static void             *asked[CALLS_MOST];
static int              askedCount;
static volatile int     hasAnswered;

static void Keep( void *place )
{
    if ( askedCount < CALLS_MOST ) {
        asked[askedCount++] = place;
    }
}

static void KeepNot( void *place )
{
}

// where the thread was, or NULL when this file does not know the processor's registers
static void *PlaceOf( const ucontext_t *regs )
{
#if defined( __linux__ ) && defined( __x86_64__ )
    return (void *)regs->uc_mcontext.gregs[REG_RIP];
#elif defined( __linux__ ) && defined( __aarch64__ )
    return (void *)regs->uc_mcontext.pc;
#else
    return NULL;
#endif
}

// The way back begins in the handler itself: that is of no use to anybody.
static void LeaveOutHandler( const void *place )
{
    int i;

    for ( i = 0; i < askedCount && asked[i] != place; i++ ) {
    }
    if ( i < askedCount ) {
        askedCount -= i;
        memmove( asked, asked + i, askedCount * sizeof( *asked ) );
    }
}

// Only collects: the thread may have been stopped with a lock that printing needs.
static void OnAsked( int number, siginfo_t *info, void *context )
{
    if ( pthread_equal( pthread_self(), gameThread ) && !hasAnswered ) {
        TakeCalls( context, Keep );
        LeaveOutHandler( PlaceOf( context ) );
        hasAnswered = 1;
    }
}

void w2c_env_Host_NameGame( struct w2c_env *unused )
{
    gameThread = pthread_self();
    hasGame = 1;
    TakeCalls( NULL, KeepNot );             // the first time it may load something, which a handler must not
}

void w2c_env_Host_PrintGame( struct w2c_env *unused )
{
    struct sigaction    action = { .sa_sigaction = OnAsked, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART };
    struct timespec     pause = { .tv_nsec = 1000000 };
    int                 i;

    hasAnswered = askedCount = 0;
    sigemptyset( &action.sa_mask );
    if ( hasGame && !sigaction( ASKS, &action, NULL ) && !pthread_kill( gameThread, ASKS ) ) {
        for ( i = 0; i < 1000 && !hasAnswered; i++ ) {
            nanosleep( &pause, NULL );
        }
    }
    if ( !hasAnswered ) {
        fprintf( stderr, "    (its thread does not answer)\n" );
    }
    for ( i = 0; hasAnswered && i < askedCount; i++ ) {
        PrintPlace( asked[i] );
    }
    fflush( stderr );
}

static void OnSignal( int number, siginfo_t *info, void *context )
{
    u32 address;

    signal( number, SIG_DFL );
    faulted = context;
    if ( number == SIGTERM ) {
        Crash_StopQuietly( "%s", strsignal( number ) );       // "timeout" ends a test that hangs: this says where
    }
    if ( ( number == SIGSEGV || number == SIGBUS ) && Block_Has( info->si_addr, &address ) ) {
        Crash_Stop( "%s at address 0x%08X", strsignal( number ), address );
    }
    Crash_Stop( "%s", strsignal( number ) );
}

// room for the handler, for a fault can be that the stack is full
void Crash_InitThread( void )
{
    stack_t alternate = { .ss_size = 65536 };

    alternate.ss_sp = malloc( alternate.ss_size );
    sigaltstack( &alternate, NULL );
}

void Crash_Init( void )
{
    struct sigaction    action = { .sa_sigaction = OnSignal, .sa_flags = SA_SIGINFO | SA_ONSTACK };
    static const int    numbers[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP, SIGABRT, SIGTERM };
    unsigned            i;

    Crash_InitThread();
    for ( i = 0; i < sizeof( numbers ) / sizeof( numbers[0] ); i++ ) {
        sigaction( numbers[i], &action, NULL );
    }
}

/* ===== Told to end: port/wasm/inside/crash.c ===== */

static void Endings( sigset_t *to )
{
    sigemptyset( to );
    sigaddset( to, SIGTERM );
    sigaddset( to, SIGINT );
    sigaddset( to, SIGHUP );
}

void w2c_env_Host_HoldSignals( struct w2c_env *unused )
{
    sigset_t wanted;

    Endings( &wanted );
    pthread_sigmask( SIG_BLOCK, &wanted, NULL );
}

void w2c_env_Host_WaitForSignal( struct w2c_env *unused, u32 name, u32 size )
{
    sigset_t    wanted;
    int         number = 0;

    Endings( &wanted );
    sigwait( &wanted, &number );
    snprintf( At( name ), size, "%s", strsignal( number ) );
}
