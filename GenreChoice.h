#ifndef GENRE_CHOICE_H
#define GENRE_CHOICE_H


#include <String.h>

#include <vector>

#include "Album.h"


// Gives the album the genre its sources' words come to. What a source said stays in
// album.sourcedGenre, to be shown beside the field; it is never written to a file.
void ChooseGenre(Album& album, const std::vector<BString>& sourced);


#endif
