// parts.h -- the parts of the building that are of use only to build.c
#ifndef SETUP_PARTS_H
#define SETUP_PARTS_H

#include "build.h"
#include "system.h"

/* ===== build.c: for all of them ===== */

int         Build_IsStopped( build_t *build );
void        Build_Count( build_t *build, int done, int total );
void        Build_Doing( build_t *build, const char *text );
void        Build_Jobs( build_t *build, int jobs );
void        Build_Log( build_t *build, const char *fmt, ... ) __attribute__(( format( printf, 2, 3 ) ));
void        Build_LogFile( build_t *build, const char *path );                          // what a program has said, and the file goes
// Each gives 0, to be handed on. Only the first message stays. The words are English here: the player gets them in their language (words.h), and the log as they are.
int         Build_Fail( build_t *build, const char *fmt, ... ) __attribute__(( format( printf, 2, 3 ) ));
int         Build_FailFile( build_t *build, const char *what, const char *path );       // after a function of system.h has: WORD( "This cannot be written" )
int         Build_FailDownload( build_t *build, const char *fmt, ... ) __attribute__(( format( printf, 2, 3 ) ));       // it is not whole; for an app there are other words
int         Build_IsInApp( const build_t *build );                                      // build.h
char        *Build_ReadText( build_t *build, const char *path );                        // with a 0 behind it, and without returns; NULL: failed, and said

/* ===== unpack.c ===== */

// Unpacks a .tar.xz into a folder, and what it has in "game/" into another one. before, whole: MB of all archives, for the count
int         Unpack( build_t *build, const char *archive, const char *folder, const char *game, int before, int whole );

/* ===== steps.c ===== */

// Runs the steps of a list (steps.py says how it looks) in the folder "work", at most "jobs" at a time. In an app those that an earlier building has done are not done again.
int         Steps_Run( build_t *build, const char *list, const char *work, int jobs, int halves );

/* ===== trial.c ===== */

// isAmerican: the disc; of another one only some pictures are known. loader: NULL, or the program that starts the game, which is a library then (trial_load.c)
int         Trial_Run( build_t *build, const char *loader, const char *program, const char *work, const char *disc, int isAmerican, const char *pictures );

#endif
