// accents.h -- letters that a European disc's font lacks, made from others that it has (accents.c)
#ifndef SYS_ACCENTS_H
#define SYS_ACCENTS_H

// Both write the letters into the font given, and set the bit of each one made in "made" (32 bytes, a bit for each code; it may be NULL). How many they made.
int Accents_MendFont( unsigned char *letters, int count, unsigned char *made );                 // 16 bytes a letter, a bit for a dot, from the code 0x20 on
// The menus' picture, a colour for each dot, 32 letters of 8 x 16 in a row from the code 0 on. "wanted": codes for which it may have another sign, which gives way; or NULL
int Accents_MendPicture( unsigned char (*dots)[256], const unsigned char *wanted );

int Accents_IsIn( const unsigned char *set, int code );

#endif
