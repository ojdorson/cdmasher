#include "GenreChoice.h"

#include <string>

#include "Genres.h"
#include "Suite.h"


static bool sUsed = true;


void
SetGenreListUsed(bool used)
{
	sUsed = used;
}


bool
GenreListUsed()
{
	return sUsed;
}


void
ChooseGenre(Album& album, const std::vector<BString>& sourced)
{
	std::vector<std::string> words;
	BString said;
	for (const BString& piece : sourced) {
		if (piece.IsEmpty())
			continue;
		words.push_back(piece.String());
		if (!said.IsEmpty())
			said << "; ";
		said << piece;
	}
	if (words.empty())
		return;
	album.sourcedGenre = said;
	if (!sUsed) {
		album.genre = sourced.front();
		return;
	}
	album.genre = GenreList::Make(UserGenres()).Choose(words).c_str();
}
