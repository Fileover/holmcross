// callers.h -- for the two crash.c of the 32-bit program: in which functions another thread is, from its registers
//
// Everything of the port and the game keeps a frame: where its caller's is, and behind that the place to go back to. A library of the system
// need not, and most waits are in one. So from there the stack is searched for the first place of ours that something can go back to, and for the
// first frame; one or the other can be left over from an earlier call, which the reader of a log has to know.
//
// Only collects: the thread is held meanwhile, perhaps with a lock that printing needs.
#ifndef PORT_CALLERS_H
#define PORT_CALLERS_H

#define CALLERS_MOST    40
#define SEARCH_WORDS    2048
#define STACKS_MOST     3

typedef struct {
    int (*isCode)( unsigned place );                    // in the program, not in a library
    int (*isStack)( const unsigned *word );             // can be read, and is one of the thread's stacks
} callersOf_t;

// whether there is a call right before it
static int IsBehindCall( const callersOf_t *of, unsigned place )
{
    const unsigned char *code = (const unsigned char *)place;

    return of->isCode( place - 7 ) && of->isCode( place )
           && ( code[-5] == 0xE8 || code[-2] == 0xFF || code[-3] == 0xFF || code[-4] == 0xFF || code[-6] == 0xFF || code[-7] == 0xFF );
}

static int IsFrame( const callersOf_t *of, const unsigned *word )
{
    return !( (unsigned)word & 3 ) && of->isStack( word ) && of->isStack( word + 1 ) && IsBehindCall( of, word[1] );
}

// The places, the innermost first; how many.
static int Callers_Collect( const callersOf_t *of, unsigned eip, const unsigned *esp, const unsigned *ebp, unsigned to[CALLERS_MOST] )
{
    int count = 0, i;

    to[count++] = eip;
    if ( !of->isCode( eip ) ) {
        for ( i = 0; i < SEARCH_WORDS && of->isStack( esp + i ) && !IsBehindCall( of, esp[i] ); i++ ) {
        }
        if ( i == SEARCH_WORDS || !of->isStack( esp + i ) ) {
            return count;
        }
        to[count++] = esp[i];
        if ( !IsFrame( of, ebp ) || ebp <= esp + i ) {
            for ( i++, ebp = esp; i < SEARCH_WORDS && of->isStack( esp + i ); i++ ) {
                if ( IsFrame( of, esp + i ) && IsFrame( of, (const unsigned *)esp[i] ) ) {
                    ebp = esp + i;
                    break;
                }
            }
        }
    }
    // Each stack grows downwards, so a caller's frame lies above; but the port's own (Port_Apart, port/sys/before.S) may lie above the game's.
    for ( i = 0; count < CALLERS_MOST && IsFrame( of, ebp ); ebp = (const unsigned *)ebp[0] ) {
        to[count++] = ebp[1];
        if ( ebp[0] <= (unsigned)ebp && ++i > STACKS_MOST ) {
            break;
        }
    }
    return count;
}

#endif
