// modules.h -- what lies where in the programs and overlays of the disc, for who changes something there (modules.c, modcheck.c)
#ifndef SYS_MODULES_H
#define SYS_MODULES_H

// What is not in the list of a module is data that the port reads from the disc.
enum {
    RANGE_CODE = 1,                             // machine code: the port has its own (port/tools/modtool.c writes these numbers)
    RANGE_JUMPS,                                // the tables of a switch: a part of the code
    RANGE_FIXED                                 // texts and numbers that the port has compiled in, and data of the libraries
};

typedef struct {
    unsigned    from, to;                       // addresses
    int         kind;                           // 0 ends the list, and "from" is the end of the module
} moduleRange_t;

typedef struct {
    const char          *name, *file;
    unsigned            offset, base, end;      // it begins there in the file, and has these addresses
    int                 isProgram;              // not an overlay: its file has a header
    unsigned            entry, clearTo;         // of a program, that of a map too: where it starts, and the end of its variables. 0: an overlay
    unsigned            records;                // of a map: its list of effects, which main reads too
    const moduleRange_t *ranges;                // in the order of their addresses
} modulePlace_t;

int  Module_Place( int number, modulePlace_t *to );                     // 0 after the last
int  Module_IsStart( int number, unsigned addr );                       // whether a function that this module can call begins there
const char *Module_FunctionNear( int number, unsigned addr );           // the one at an address or before it

// The next stretch of machine code from "after" on, that no jump to a native function is written into: nobody reads what is there. 0: there is no more.
int  Module_NextRoom( int number, unsigned after, unsigned *from, unsigned *to );

#endif
