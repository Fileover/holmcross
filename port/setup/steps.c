// steps.c -- runs the list of steps that steps.py has made of the makefiles, several at a time
//
// A step can begin when all that it reads is there. How many run together is for the processors and the memory to say: the number is chosen at the start, and none begins
// while there is little memory left. A step that fails is tried once more, alone, when all others have ended: too little memory, or a virus scanner that holds a file,
// are gone then.
//
// In an app everything may be ended at any moment, and goes on later. So each step that is done gets a line in DONE_FILE: how many bytes it has written, and the first file of them.
// Whoever goes on takes it for done only when all of its files are there and have as many: after the power has gone a file may be there and empty.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parts.h"

#define MOST_JOBS       16
#define MOST_VARIABLES  16
#define LITTLE_MEMORY   ( 600LL << 20 )
#define DONE_FILE       "done.txt"

typedef struct {
    char    **words;                            // the first says what it is: "run" or "list"; a NULL behind the last
    int     count;
} line_t;

typedef struct {
    const char  *says;
    line_t      reads, writes;
    int         firstLine, lineCount;           // of its commands
    int         *after;                         // the steps it waits for
    int         afterCount;
    enum { STEP_WAITS, STEP_RUNS, STEP_DONE } state;
    int         tries;
} step_t;

typedef struct {
    const char  *name;
    int         step;
} made_t;

typedef struct {
    char        *text;                          // of the file; everything else points into it
    line_t      *lines;
    int         lineCount;
    step_t      *steps;
    int         stepCount;
    made_t      *made;
    int         madeCount;
    line_t      *sets;
    int         setCount;
    const char  *variables[MOST_VARIABLES + 1];
    int         variableCount;
} list_t;

typedef struct {
    int         step, line;                     // which command of the step
    process_t   *process;
    double      begun;
    char        output[PATH_MOST];
} job_t;

/* ===== The list ===== */

static void Cut( char *line, line_t *to )
{
    int     count = 1;
    char    *p;

    for ( p = line; *p; p++ ) {
        count += *p == '\t';
    }
    to->words = malloc( ( count + 1 ) * sizeof( char * ) );
    to->count = count;
    to->words[count] = NULL;
    for ( count = 0; line; line = p ) {
        p = strchr( line, '\t' );
        if ( p ) {
            *p++ = 0;
        }
        to->words[count++] = line;
    }
}

static int CompareMade( const void *a, const void *b )
{
    return strcmp( ( (const made_t *)a )->name, ( (const made_t *)b )->name );
}

static void FreeList( list_t *list )
{
    int i;

    for ( i = 0; i < list->lineCount; i++ ) {
        free( list->lines[i].words );
    }
    for ( i = 0; i < list->stepCount; i++ ) {
        free( list->steps[i].after );
    }
    free( list->lines );
    free( list->steps );
    free( list->made );
    free( list->sets );
    free( list->text );
}

// The step waits for every other one that makes one of these files; "@3" stands for the files of the third set.
static void AddAfter( list_t *list, step_t *step, char **names, int count )
{
    int i, k;

    for ( i = 0; i < count; i++ ) {
        made_t  key = { .name = names[i] }, *from;
        int     set = *names[i] == '@' ? atoi( names[i] + 1 ) : 0;

        if ( set > 0 && set <= list->setCount ) {
            AddAfter( list, step, list->sets[set - 1].words + 2, list->sets[set - 1].count - 2 );
            continue;
        }
        from = bsearch( &key, list->made, list->madeCount, sizeof( made_t ), CompareMade );
        for ( k = 0; from && k < step->afterCount && step->after[k] != from->step; k++ ) {
        }
        if ( from && k == step->afterCount ) {
            step->after = realloc( step->after, ( step->afterCount + 1 ) * sizeof( int ) );
            step->after[step->afterCount++] = from->step;
        }
    }
}

static int ReadList( build_t *build, const char *path, list_t *list )
{
    char    *line, *next;
    int     i, k, count = 1;

    memset( list, 0, sizeof( *list ) );
    list->text = Build_ReadText( build, path );
    if ( !list->text ) {
        return 0;
    }
    for ( line = list->text; *line; line++ ) {
        count += *line == '\n';
    }
    list->lines = calloc( count, sizeof( line_t ) );
    list->steps = calloc( count, sizeof( step_t ) );
    list->sets = calloc( count, sizeof( line_t ) );
    for ( line = list->text; *line; line = next ) {
        line_t  *to = &list->lines[list->lineCount];
        step_t  *step = list->stepCount ? &list->steps[list->stepCount - 1] : NULL;

        next = line + strcspn( line, "\n" );
        if ( *next ) {
            *next++ = 0;
        }
        if ( !*line || *line == '#' ) {
            continue;
        }
        Cut( line, to );
        list->lineCount++;
        if ( !strcmp( to->words[0], "step" ) && to->count == 2 ) {
            list->steps[list->stepCount].says = to->words[1];
            list->steps[list->stepCount++].firstLine = list->lineCount + 2;     // behind what it reads and writes
        } else if ( !strcmp( to->words[0], "longest" ) ) {                  // parts.txt has it too, for before the archives are unpacked
        } else if ( !strcmp( to->words[0], "variable" ) && to->count == 2 && list->variableCount < MOST_VARIABLES ) {
            list->variables[list->variableCount++] = to->words[1];
        } else if ( !strcmp( to->words[0], "set" ) && atoi( to->words[1] ) == list->setCount + 1 ) {
            list->sets[list->setCount++] = *to;
        } else if ( step && !strcmp( to->words[0], "reads" ) ) {
            step->reads = *to;
        } else if ( step && !strcmp( to->words[0], "writes" ) ) {
            step->writes = *to;
            list->madeCount += to->count - 1;
        } else if ( step && ( !strcmp( to->words[0], "run" ) || !strcmp( to->words[0], "list" ) ) && to->count > 1 ) {
            step->lineCount++;
        } else {
            FreeList( list );
            return Build_FailDownload( build, "The download is damaged (\"%.100s\" in its list of steps). Please load it once more.", to->words[0] );
        }
    }

    list->made = malloc( ( list->madeCount + 1 ) * sizeof( made_t ) );
    list->madeCount = 0;
    for ( i = 0; i < list->stepCount; i++ ) {
        for ( k = 1; k < list->steps[i].writes.count; k++ ) {
            list->made[list->madeCount++] = (made_t){ list->steps[i].writes.words[k], i };
        }
    }
    qsort( list->made, list->madeCount, sizeof( made_t ), CompareMade );
    for ( i = 0; i < list->stepCount; i++ ) {
        step_t *step = &list->steps[i];

        AddAfter( list, step, step->reads.words + 1, step->reads.count - 1 );
    }
    return 1;
}

// Whether all of the source is there that a step reads and no other makes.
static int HasSource( build_t *build, list_t *list, const char *work )
{
    int i, k;

    for ( i = 0; i < list->stepCount + list->setCount; i++ ) {
        line_t *line = i < list->stepCount ? &list->steps[i].reads : &list->sets[i - list->stepCount];

        for ( k = 1; k < line->count; k++ ) {
            made_t  key = { .name = line->words[k] };
            char    whole[PATH_MOST];

            snprintf( whole, sizeof( whole ), "%s/%s", work, line->words[k] );
            if ( *key.name != '@' && ( i < list->stepCount || k > 1 ) && !bsearch( &key, list->made, list->madeCount, sizeof( made_t ), CompareMade )
                 && System_Look( whole, NULL ) != THERE_FILE ) {
                return Build_FailDownload( build, "The download is not complete: \"%s\" is missing. Please load it once more.", key.name );
            }
        }
    }
    return 1;
}

/* ===== Running it ===== */

static int CanBegin( const list_t *list, const step_t *step )
{
    int i;

    for ( i = 0; i < step->afterCount && list->steps[step->after[i]].state == STEP_DONE; i++ ) {
    }
    return i == step->afterCount;
}

static int MakeFolderOf( build_t *build, const char *work, const char *name )
{
    char whole[PATH_MOST];

    snprintf( whole, sizeof( whole ), "%s/%s", work, name );
    *strrchr( whole, '/' ) = 0;
    return System_Look( whole, NULL ) == THERE_FOLDER || System_MakeFolders( whole ) || Build_FailFile( build, "cannot be made", whole );
}

// "list FILE WORD...": a word on each line
static int WriteList( build_t *build, const char *work, const line_t *line )
{
    char        whole[PATH_MOST];
    file_t      *file;
    int         i, good = 1;

    snprintf( whole, sizeof( whole ), "%s/%s", work, line->words[1] );
    file = System_Open( whole, 1, 0 );
    for ( i = 2; file && good && i < line->count; i++ ) {
        good = System_Write( file, line->words[i], strlen( line->words[i] ) ) && System_Write( file, "\n", 1 );
    }
    return ( file && System_Close( file ) && good ) || Build_FailFile( build, "cannot be written", whole );
}

// Begins the next command of the job's step, or says that there is none any more (process is NULL then). 0: failed for good
static int Next( build_t *build, const list_t *list, const char *work, job_t *job )
{
    const step_t *step = &list->steps[job->step];

    job->process = NULL;
    while ( job->line < step->lineCount ) {
        const line_t    *line = &list->lines[step->firstLine + job->line++];
        char            program[PATH_MOST];
        const char      **words;

        if ( !strcmp( line->words[0], "list" ) ) {
            if ( !WriteList( build, work, line ) ) {
                return 0;
            }
            continue;
        }
        snprintf( program, sizeof( program ), "%s/%s", work, line->words[1] );
        words = malloc( line->count * sizeof( char * ) );
        memcpy( words, line->words + 1, line->count * sizeof( char * ) );
        words[0] = program;
        job->process = System_Start( words, work, list->variables, job->output );
        free( words );
        if ( !job->process && System_WhyKind() == WHY_DENIED && Build_IsInApp( build ) ) {
            return Build_Fail( build, "This device lets the app start no program (%s), so the game cannot be built on it.", System_Why() );
        }
        if ( !job->process && System_WhyKind() == WHY_DENIED ) {
            return Build_Fail( build, "The system lets no program start in this folder (%s). It may be on a card or a disk that is for files only, or a virus scanner may "
                               "have stopped it. Please choose another folder:\n%s", System_Why(), work );
        }
        return job->process || Build_FailFile( build, "cannot be started", program );
    }
    return 1;
}

static int BeginStep( build_t *build, list_t *list, const char *work, job_t *job, int number, int which )
{
    step_t  *step = &list->steps[number];
    int     i;

    job->step = number;
    job->line = 0;
    job->begun = System_Now();
    snprintf( job->output, sizeof( job->output ), "%s/said-%d.txt", work, which );
    step->state = STEP_RUNS;
    step->tries++;
    Build_Doing( build, step->says );
    for ( i = 1; i < step->writes.count; i++ ) {
        if ( ( i == 1 || strncmp( step->writes.words[i], step->writes.words[1], strrchr( step->writes.words[1], '/' ) + 1 - step->writes.words[1] ) )
             && !MakeFolderOf( build, work, step->writes.words[i] ) ) {
            return 0;
        }
    }
    return Next( build, list, work, job );
}

// How many bytes a step has written; -1: some of its files are not there
static long long SizeOf( const step_t *step, const char *work )
{
    long long   all = 0, size;
    int         i;

    for ( i = 1; i < step->writes.count; i++ ) {
        char whole[PATH_MOST];

        snprintf( whole, sizeof( whole ), "%s/%s", work, step->writes.words[i] );
        if ( System_Look( whole, &size ) != THERE_FILE ) {
            return -1;
        }
        all += size;
    }
    return all;
}

// What an earlier building has done: how many steps
static int ReadDone( build_t *build, list_t *list, const char *work )
{
    char    path[PATH_MOST], *text, *line, *next;
    int     count = 0;

    snprintf( path, sizeof( path ), "%s/" DONE_FILE, work );
    text = System_Look( path, NULL ) == THERE_FILE ? Build_ReadText( build, path ) : NULL;
    for ( line = text; line && *line; line = next ) {
        made_t  key, *made;
        char    *name = strchr( line, ' ' );

        next = line + strcspn( line, "\n" );
        if ( !*next || !name || name > next ) {
            break;                              // the last one is not whole
        }
        *next++ = 0;
        key.name = name + 1;
        made = bsearch( &key, list->made, list->madeCount, sizeof( made_t ), CompareMade );
        if ( made && list->steps[made->step].state == STEP_WAITS && SizeOf( &list->steps[made->step], work ) == atoll( line ) ) {
            list->steps[made->step].state = STEP_DONE;
            count++;
        }
    }
    free( text );
    if ( count ) {
        Build_Log( build, "%d of %d steps are done already\n", count, list->stepCount );
    }
    return count;
}

static void SayDone( file_t *done, const step_t *step, long long size )
{
    char line[PATH_MOST + 40];

    if ( done ) {                               // without the line it is done once more, and that is all
        snprintf( line, sizeof( line ), "%lld %s\n", size, step->writes.words[1] );
        System_Write( done, line, strlen( line ) );
    }
}

// A command has ended and says something else than 0, twice, or has not made what it should.
static int FailStep( build_t *build, const step_t *step, int code, const char *work, const char *log )
{
    long long room = System_FreeDisk( work ), memory = System_FreeMemory();

    if ( room >= 0 && room < 64 << 20 ) {
        return Build_Fail( build, "The disk is full. Please make some room, about 1 GB, and try again. An older game is as it was." );
    }
    if ( memory >= 0 && memory < 256 << 20 ) {
        return Build_Fail( build, "There is too little memory. Please close other %s and try again. An older game is as it was.", Build_IsInApp( build ) ? "apps" : "programs" );
    }
    if ( Build_IsInApp( build ) ) {
        return Build_Fail( build, "Building the game has failed at \"%s\" (%d). An older game is as it was.\n\nThis should not happen. Please try again; if that does not help, "
                           "share the log with us.", step->says, code );
    }
    return Build_Fail( build, "Building the game has failed at \"%s\" (%d). An older game is as it was.\n\nThis should not happen. Please send us the file with all that was said:\n%s",
                       step->says, code, log );
}

static int ChooseJobs( build_t *build, int halves )
{
    int         processors = System_Processors(), jobs = processors - processors / 4, most = MOST_JOBS;
    long long   memory = System_FreeMemory(), spare = 1LL << 30;

    if ( Build_IsInApp( build ) ) {
        most = 8;                                                                   // Android ends the programs of apps when there are more than 32, and one here may be two or three
        spare >>= 1;                                                                // it does not count what the apps have that nobody looks at, and ends those first
    }
    if ( memory >= 0 && ( memory - spare ) / ( 350 << 20 ) < jobs ) {               // so much one takes at most, and some stays free
        jobs = ( memory - spare ) / ( 350 << 20 );
    }
    jobs = ( jobs > most ? most : jobs < 1 ? 1 : jobs ) >> halves;
    jobs = jobs < 1 ? 1 : jobs;
    Build_Log( build, "%d processors, %lld MB of memory, %lld free: %d at a time\n", processors, System_Memory() >> 20, memory >> 20, jobs );
    return jobs;
}

int Steps_Run( build_t *build, const char *path, const char *work, int jobs, int halves )
{
    list_t      list;
    job_t       running[MOST_JOBS] = {};
    process_t   *processes[MOST_JOBS];
    int         i, k, count = 0, done = 0, again = -1, good;
    char        log[PATH_MOST];
    file_t      *said = NULL;                   // DONE_FILE
    long long   size, memory, least = -1;       // of free memory, for the log

    if ( !ReadList( build, path, &list ) ) {
        return 0;
    }
    snprintf( log, sizeof( log ), "%s/log.txt", work );
    jobs = jobs > 0 ? jobs < MOST_JOBS ? jobs : MOST_JOBS : ChooseJobs( build, halves );
    Build_Jobs( build, jobs );
    good = HasSource( build, &list, work );
    if ( good && Build_IsInApp( build ) ) {
        char name[PATH_MOST];

        done = ReadDone( build, &list, work );
        snprintf( name, sizeof( name ), "%s/" DONE_FILE, work );
        said = System_Open( name, OPEN_MORE, 0 );
    }
    Build_Count( build, done, list.stepCount );
    while ( good && done < list.stepCount && !Build_IsStopped( build ) ) {
        // new ones, in the order of the list; the one that is tried again comes alone
        for ( i = 0; good && i < list.stepCount && count < jobs; i++ ) {
            int next = again >= 0 ? again : i;

            if ( ( again >= 0 && count ) || ( count && System_FreeMemory() >= 0 && System_FreeMemory() < LITTLE_MEMORY ) ) {
                break;
            }
            if ( list.steps[next].state == STEP_WAITS && CanBegin( &list, &list.steps[next] ) ) {
                for ( k = 0; running[k].process; k++ ) {
                }
                good = BeginStep( build, &list, work, &running[k], next, k );
                count += running[k].process != NULL;
                if ( good && !running[k].process ) {                // it had only a list to write
                    list.steps[next].state = STEP_DONE;
                    Build_Count( build, ++done, list.stepCount );
                }
            }
            if ( again >= 0 ) {
                break;
            }
        }
        if ( !good || !count ) {
            if ( good && done < list.stepCount && again < 0 ) {
                good = Build_Fail( build, "The download is damaged: no step can begin. Please load it once more." );
            }
            continue;
        }

        for ( i = k = 0; i < MOST_JOBS; i++ ) {
            if ( running[i].process ) {
                processes[k++] = running[i].process;
            }
        }
        System_Wait( processes, k, 100 );
        memory = System_FreeMemory();
        least = least < 0 || memory < least ? memory : least;
        for ( i = 0; good && i < MOST_JOBS; i++ ) {
            job_t   *job = &running[i];
            step_t  *step = &list.steps[job->step];
            int     code;

            if ( !job->process || !System_Ended( job->process, &code ) ) {
                continue;
            }
            job->process = NULL;
            if ( !code ) {
                good = Next( build, &list, work, job );
                if ( !good || job->process ) {
                    count -= !good;
                    continue;
                }
            }
            count--;
            size = code ? -1 : SizeOf( step, work );
            if ( size >= 0 ) {
                step->state = STEP_DONE;
                SayDone( said, step, size );
                Build_Log( build, "%7.2f s  %s\n", System_Now() - job->begun, step->says );
                Build_LogFile( build, job->output );
                Build_Count( build, ++done, list.stepCount );
                again = again == job->step ? -1 : again;
                continue;
            }
            Build_Log( build, "%s: command %d ends with %d%s\n", step->says, job->line, code, step->tries == 1 ? "; it is tried once more" : "" );
            Build_LogFile( build, job->output );
            step->state = STEP_WAITS;
            if ( again < 0 && step->tries == 1 ) {
                again = job->step;
            } else if ( step->tries > 1 ) {
                good = FailStep( build, step, code, work, log );
            }
        }
        // one more that has failed while another one waits for its second time
        for ( i = 0; again < 0 && i < list.stepCount; i++ ) {
            if ( list.steps[i].state == STEP_WAITS && list.steps[i].tries == 1 ) {
                again = i;
            }
        }
    }
    for ( i = 0; i < MOST_JOBS; i++ ) {
        if ( running[i].process ) {
            System_End( running[i].process );
        }
    }
    good = good && done == list.stepCount;
    if ( said ) {
        System_Close( said );
    }
    Build_Log( build, "at the least %lld MB of memory were free; now %lld MB of the disk are\n", least >> 20, System_FreeDisk( work ) >> 20 );
    FreeList( &list );
    return good;
}
