// build.h -- builds the game out of a download, on a machine that has no compiler: what a window or a terminal needs to know of it
//
// The building runs in a thread of its own. Whoever shows it asks now and then how far it is (Build_Look), and may stop it. Nothing here prints, and nothing asks the
// player anything: what goes wrong comes back as words that can be shown as they are. port/README.md, "Setup", has the whole of it.
#ifndef SETUP_BUILD_H
#define SETUP_BUILD_H

#include "../sys/anydisc.h"

typedef struct {
    const char  *download;                      // the folder with parts.txt and the two archives
    const char  *game;                          // the folder that the game goes to; it is made. What else is in it stays
    const char  *work;                          // where it is built; NULL: "setup-work" in the game's folder
    const char  *disc;                          // the disc image, or its .cue; NULL: the game is not tried out
    int         copyDisc;                       // the disc image is copied to the game's folder; else the game remembers where it lies
    int         portable;                       // the folder "portable" is made in the game's folder: the game keeps its saves, settings, states, mods and log in it
    int         jobs;                           // programs at a time; 0: as many as the machine has processors and memory for
    int         halves;                         // the number that is chosen for 0 is halved so many times: the system has ended an earlier building
    int         overNewer;                      // the player knows that a newer game is there, and wants this one all the same
    int         keep;                           // the folder where it was built stays as it is, for who looks for a fault
    const char  *programs;                      // NULL, but in the app for Android: the folder with the programs that came in it. See below
} order_t;

typedef enum {
    STAGE_CHECK,                                // the download, the folders, the room on the disk
    STAGE_DISC,                                 // the checksum of the disc image
    STAGE_UNPACK,
    STAGE_BUILD,                                // the only one of some length
    STAGE_TEST,                                 // the game plays without a window, and its pictures are compared
    STAGE_PLACE                                 // from here on a game that is there already is touched
} stage_t;

typedef enum { BUILD_RUNS, BUILD_DONE, BUILD_FAILED, BUILD_STOPPED } result_t;

#define MESSAGE_MOST    2000

typedef struct {
    result_t    result;
    stage_t     stage;
    int         done, total;                    // of the stage: MB, steps for STAGE_BUILD, pictures for STAGE_TEST. total 0: not known, or nothing to count
    int         jobs;                           // how many programs it runs at a time
    double      seconds;                        // since the start
    char        doing[200];                     // what it began last, such as "CC main src/main/btl_turn.c"
    char        message[MESSAGE_MOST];          // when it has failed: why, and what to do, in words for the player, in their language (words.h); several lines
    char        log[4096];                      // the path of the file with everything in it; empty when it could not be made
} progress_t;

typedef struct build build_t;

// In an app (port/setup/app.c) the system may end everything at any moment, may start only programs that came in the app, and an update of the app takes its older files away. So there:
// - "game" is a folder of our own with nothing in it but libgame-KIT.so, a game for each kit that has built one, KIT being the first letters of the checksum of parts.txt. A new one
//   gets its name in one move when it has been tried out; the older one stays, and whoever ordered this takes it away;
// - "work" stays when the building was stopped or ended from outside, and the next one with the same kit goes on where it was;
// - the log is GAME/setup-log.txt at the end, however it ended.

build_t     *Build_Start( const order_t *order );       // copies what it needs of the order
void        Build_Look( build_t *build, progress_t *to );
void        Build_Stop( build_t *build );               // may be called from anywhere, a signal too; it takes a moment until the result is BUILD_STOPPED
void        Build_Close( build_t *build );              // waits until it has ended

const char  *Build_StageName( stage_t stage );          // "Checking the disc image": for the log; Word makes it one for the player

// Whether a file can be the right disc image: the American release by its size, a European one by what it says of itself (../sys/anydisc.h). At once, for a player who has just
// chosen it. The checksums come with the building. 1, or 0 with why in "message".
int         Build_DiscLooksRight( const char *path, char *message, int size );
imageKind_t Build_LookAtDisc( const char *path, int *release, long long *bytes );       // the bytes are the disc's
void        Build_FindDisc( const char *path, char *to );               // the whole path of a disc image, or of the one that a .cue is about; to: PATH_MOST

// Whether the game may go to a folder: not to one of the system's, whoever Setup is run by. 1, or 0 with why in "message".
int         Build_FolderLooksRight( const char *path, char *message, int size );
int         Build_ReadVersion( const char *download, char *to, int size );     // of the game that this download builds

#define GAME_FOLDER     "Holmcross"                                     // what the folder of the game is called where the player leaves that to Setup

#endif
