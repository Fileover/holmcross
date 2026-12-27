// languagedisc.h -- the European disc that lies beside the American one (languagedisc.c)
#ifndef SYS_LANGUAGEDISC_H
#define SYS_LANGUAGEDISC_H

#include "othermusic.h"

#define LANGUAGE_ANY    -1

// The image of a release, a place in languageReleases: beside the American one, where the port looks for that one, or in the folder of the mods. to: PATH_MAX
int LanguageDisc_Find( const char *american, int release, char *to );

otherDisc_t *LanguageDisc_Open( const char *path, char *why, int size );        // NULL, and why, also when it is packed or not complete

// How many sectors do not have the sum that is written in them, of these bytes of a file, or of all of it (bytes 0). An .iso has no sums: none.
int LanguageDisc_CountDamaged( otherDisc_t *disc, const char *name, unsigned from, unsigned bytes );

#endif
