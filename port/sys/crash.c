// crash.c -- what happened when the program faults: the place and the calls that led to it, by name
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <dlfcn.h>
#include <elf.h>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include "port.h"
#include "callers.h"
#include "../include/portwords.h"

static const Elf32_Sym  *symbols;
static int              symbolCount;
static const char       *symbolNames;

// the program's own symbol table, from its file
static void LoadSymbols( void )
{
    struct stat     st;
    const char      *file;
    const Elf32_Shdr *sections;
    int             i, fd = open( "/proc/self/exe", O_RDONLY );

    if ( fd < 0 || fstat( fd, &st ) < 0 ) {
        return;
    }
    file = mmap( NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0 );
    close( fd );
    if ( file == MAP_FAILED ) {
        return;
    }
    sections = (const Elf32_Shdr *)( file + ( (const Elf32_Ehdr *)file )->e_shoff );
    for ( i = 0; i < ( (const Elf32_Ehdr *)file )->e_shnum; i++ ) {
        if ( sections[i].sh_type == SHT_SYMTAB ) {
            symbols = (const Elf32_Sym *)( file + sections[i].sh_offset );
            symbolCount = sections[i].sh_size / sizeof( Elf32_Sym );
            symbolNames = file + sections[sections[i].sh_link].sh_offset;
        }
    }
}

void Crash_PrintPlace( unsigned addr )
{
    const Elf32_Sym *best = NULL;
    const char      *name = Module_FunctionAt( addr );
    int             i;

    if ( !symbols ) {
        LoadSymbols();
    }
    if ( name ) {
        fprintf( stderr, "    0x%08X  %s (the MIPS function, no native version)\n", addr, name );
        return;
    }
    for ( i = 0; i < symbolCount; i++ ) {
        const Elf32_Sym *s = &symbols[i];

        if ( ELF32_ST_TYPE( s->st_info ) == STT_FUNC && s->st_value <= addr && addr < s->st_value + s->st_size ) {
            best = s;
        }
    }
    if ( best ) {
        fprintf( stderr, "    0x%08X  %s + 0x%X\n", addr, symbolNames + best->st_name, addr - best->st_value );
    } else {
        fprintf( stderr, "    0x%08X\n", addr );
    }
}

// Follows the frame pointers: everything of the port and the game keeps them.
static void PrintFrames( const unsigned *frame )
{
    int depth;

    for ( depth = 0; depth < 32; depth++ ) {
        const unsigned *next;

        // the frames are in the program (the game's stack) or on the host's stack
        if ( (unsigned)frame < 0x400000 || ( (unsigned)frame & 3 ) || frame[1] < 0x400000 ) {
            break;
        }
        Crash_PrintPlace( frame[1] );
        next = (const unsigned *)frame[0];
        if ( next <= frame || (unsigned)next - (unsigned)frame > 0x100000 ) {
            break;
        }
        frame = next;
    }
}

void Crash_PrintCalls( void )
{
    PrintFrames( __builtin_frame_address( 0 ) );
}

/* ===== The calls of the game's thread, asked by another one (watch.c) ===== */

#define ASKS            SIGURG              // nobody else uses it, and a program that does not know it is not ended by it

extern const char       __executable_start[], etext[], low_from[], _end[];     // of the linker, and of layout.ld: where the variables begin

static pthread_t        gameThread;
static int              hasGame;
static const char       *stackFrom, *stackTo;       // the thread's own; the game's and the port's are in the program
static unsigned         asked[CALLERS_MOST];
static volatile int     askedCount;                 // 0: no answer yet

static int IsCode( unsigned place )
{
    return place >= (unsigned)__executable_start && place < (unsigned)etext;
}

static int IsStack( const unsigned *word )
{
    const char *at = (const char *)word;

    return ( at >= stackFrom && at < stackTo ) || ( at >= low_from && at < _end );
}

static void OnAsked( int number, siginfo_t *info, void *context )
{
    static const callersOf_t    program = { IsCode, IsStack };
    const greg_t                *regs = ( (ucontext_t *)context )->uc_mcontext.gregs;

    if ( pthread_equal( pthread_self(), gameThread ) && !askedCount ) {
        askedCount = Callers_Collect( &program, regs[REG_EIP], (const unsigned *)regs[REG_ESP], (const unsigned *)regs[REG_EBP], asked );
    }
}

void Crash_PrintGame( void )
{
    struct sigaction    action = { .sa_sigaction = OnAsked, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART };
    int                 i;

    askedCount = 0;
    if ( hasGame && !sigaction( ASKS, &action, NULL ) && !pthread_kill( gameThread, ASKS ) ) {
        for ( i = 0; i < 1000 && !askedCount; i++ ) {
            Clock_Pause();
        }
    }
    if ( !askedCount ) {
        fprintf( stderr, "    (its thread does not answer)\n" );
    }
    for ( i = 0; i < askedCount; i++ ) {
        Dl_info info;

        if ( !IsCode( asked[i] ) && dladdr( (void *)asked[i], &info ) && info.dli_fname ) {
            const char *file = strrchr( info.dli_fname, '/' );

            fprintf( stderr, "    0x%08X  %s (%s)\n", asked[i], info.dli_sname ? info.dli_sname : "?", file ? file + 1 : info.dli_fname );
        } else {
            Crash_PrintPlace( asked[i] );
        }
    }
}

static void OnSignal( int number, siginfo_t *info, void *context )
{
    const greg_t    *regs = ( (ucontext_t *)context )->uc_mcontext.gregs;
    unsigned        eip = regs[REG_EIP];

    if ( Cover_OnSignal( number, context ) || Twins_OnSignal( number, context ) || SoundTwins_OnSignal( number, context )
            || LowMem_OnSignal( number, (unsigned)info->si_addr, context ) ) {
        return;
    }
    signal( SIGSEGV, SIG_DFL );
    signal( SIGBUS, SIG_DFL );
    fprintf( stderr, "[%5d] STOP %s", frameCount, strsignal( number ) );
    if ( number == SIGSEGV || number == SIGBUS ) {
        fprintf( stderr, " at address 0x%08X", (unsigned)info->si_addr );
    }
    fprintf( stderr, ", in\n" );
    Crash_PrintPlace( eip );
    // a jump to an address that is no code: the caller's address is on top of the stack
    if ( eip < 0x400000 || eip > 0x1000000 ) {
        Crash_PrintPlace( *(unsigned *)regs[REG_ESP] );
    }
    PrintFrames( (const unsigned *)regs[REG_EBP] );
    Cover_Write();
    if ( number != SIGTERM ) {
        Package_SayStop( PORT_WORD( "The program has stopped because of a fault in it." ) );
    }
    _exit( 3 );
}

void Crash_InitThread( void )
{
    static char     stack[65536];
    stack_t         alternate = { .ss_sp = stack, .ss_size = sizeof( stack ) };
    pthread_attr_t  its;
    void            *from;
    size_t          size;

    sigaltstack( &alternate, NULL );
    if ( !pthread_getattr_np( pthread_self(), &its ) ) {
        pthread_attr_getstack( &its, &from, &size );
        pthread_attr_destroy( &its );
        stackFrom = from;
        stackTo = stackFrom + size;
        gameThread = pthread_self();
        hasGame = 1;
    }
}

// With a window the program ends the same way whether the player closes it, Steam stops it or its terminal goes away.
// A thread of its own waits for those signals: a handler could come in the middle of anything.
static void *WaitForSignal( void *wanted )
{
    int number;

    sigwait( wanted, &number );
    Log_Always( "told to end: %s", strsignal( number ) );
    Port_Exit( 0 );
}

void Crash_EndOnSignal( void )
{
    static sigset_t wanted;
    pthread_t       thread;

    sigemptyset( &wanted );
    sigaddset( &wanted, SIGTERM );
    sigaddset( &wanted, SIGINT );
    sigaddset( &wanted, SIGHUP );
    pthread_sigmask( SIG_BLOCK, &wanted, NULL );            // in this thread and all that it starts
    pthread_create( &thread, NULL, WaitForSignal, &wanted );
}

void Crash_Init( void )
{
    struct sigaction action = { .sa_sigaction = OnSignal, .sa_flags = SA_SIGINFO | SA_ONSTACK };
    static const int numbers[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP, SIGTERM };
    unsigned        i;

    for ( i = 0; i < sizeof( numbers ) / sizeof( numbers[0] ); i++ ) {
        sigaction( numbers[i], &action, NULL );
    }
}
