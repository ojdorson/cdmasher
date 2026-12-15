#ifndef GLITCH_H
#define GLITCH_H


#include <String.h>

#include <map>
#include <vector>

#include "Recover.h"


// How bad the stretches still in doubt are likely to sound, judged from how much the competing
// readings of each sector differ and how loud the music is around it.
struct GlitchGrade {
	int32	minor = 0;			// differences far below the music: unlikely to be heard
	int32	noticeable = 0;		// a faint tick on a quiet passage or a small difference
	int32	severe = 0;			// a click or a dropout
	BString	worst;				// where the worst one is, as m:ss
	BString	text;				// the verdict in a sentence, empty if nothing is in doubt
};

GlitchGrade GradeDoubt(const BString& wav, const std::vector<int32>& doubtFrames,
	const std::map<int32, std::vector<Candidate> >& doubt);


#endif
