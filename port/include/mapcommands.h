// mapcommands.h -- the commands of a map's scripts and what follows each (reports/mapdata.md): for mapscript.c, which looks through the map in the console's
// memory, and language.c, which reads maps off two discs
#ifndef PORT_MAPCOMMANDS_H
#define PORT_MAPCOMMANDS_H

enum { OP_RETURN = 0x00, OP_CALL = 0x01, OP_END = 0x02, OP_TEXT_BOX = 0x03, OP_TEXT = 0x06, OP_LET = 0x08, OP_JUMP = 0x09, OP_BREAK = 0x0A, OP_IF = 0x0B,
       OP_WHILE = 0x0C, OP_GOTO = 0x0D, OP_WAIT = 0x0E, OP_SHOW = 0x0F, OP_HIDE = 0x10, OP_PLACE = 0x11, OP_SCREEN = 0x14, OP_MENU = 0x16, OP_CODE = 0x18,
       OP_TINT = 0x19, OP_TILES = 0x1A, OP_TINT_OPAQUE = 0x1D, OP_WINDOW = 0x1F, OP_TIMER = 0x20, OP_VEHICLE = 0x23, OP_ENDING = 0x24, OP_RESTART = 0x27,
       OP_COUNT = 0x29 };

// What follows each command: digits for so many bytes, o an address in the script, e an expression, t the target of Let and its
// value, s a text, m moves, b bytes up to 0xFF, and x what depends on the bytes before.
#define MAP_OPERANDS { \
    "", "o", "", "1x", "", "", "s", "", "t", "o", "o", "eo", "eo", "6x", "2x", "2", "2", "92", "5", "2m", "1x", "7", "1x", "1", "4", \
    "3x", "1x", "92", "3", "3x", "6", "3x", "82", "3", "3", "2x", "", "5", "", "", "2" }

#endif
