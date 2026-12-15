#include "Glitch.h"

#include <File.h>

#include <math.h>
#include <stdlib.h>

#include <algorithm>
#include <set>


static const int32 kSectorBytes = 2352;
static const int32 kContext = 75;		// a second either side


GlitchGrade
GradeDoubt(const BString& wav, const std::vector<int32>& doubtFrames,
	const std::map<int32, std::vector<Candidate> >& doubt)
{
	GlitchGrade grade;
	if (doubtFrames.empty())
		return grade;
	BFile file(wav.String(), B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK)
		return grade;
	const int32 sectors = (size - 44) / kSectorBytes;
	std::set<int32> inDoubt(doubtFrames.begin(), doubtFrames.end());
	double worstRatio = -1;
	int32 worstSector = 0;
	std::vector<int16> around;
	for (int32 sector : doubtFrames) {
		// the loudness of the music nearby, without the sectors in doubt
		const int32 from = std::max(0, sector - kContext);
		const int32 to = std::min(sectors, sector + kContext + 1);
		around.assign((size_t)(to - from) * kSectorBytes / 2, 0);
		if (file.ReadAt(44 + (off_t)from * kSectorBytes, around.data(),
				around.size() * sizeof(int16)) <= 0)
			continue;
		double sum = 0;
		int64 count = 0;
		for (int32 s = from; s < to; s++) {
			if (inDoubt.count(s))
				continue;
			const int16* data = around.data() + (size_t)(s - from) * kSectorBytes / 2;
			for (int32 i = 0; i < kSectorBytes / 2; i++)
				sum += (double)data[i] * data[i];
			count += kSectorBytes / 2;
		}
		const double level = std::max(count > 0 ? sqrt(sum / count) : 0.0, 30.0);

		// how far apart the two likeliest readings are; a sector nobody read is a dropout
		double difference = 0;
		const auto found = doubt.find(sector);
		if (found != doubt.end() && found->second.size() >= 2
				&& found->second[0].data.size() == (size_t)kSectorBytes
				&& found->second[1].data.size() == (size_t)kSectorBytes) {
			const int16* a = reinterpret_cast<const int16*>(found->second[0].data.data());
			const int16* b = reinterpret_cast<const int16*>(found->second[1].data.data());
			for (int32 i = 0; i < kSectorBytes / 2; i++)
				difference = std::max(difference, (double)abs((int)a[i] - (int)b[i]));
		} else
			difference = std::max(level * 3, 1000.0);
		const double ratio = difference / level;
		if (ratio < 0.03)
			grade.minor++;
		else if (ratio < 0.5)
			grade.noticeable++;
		else
			grade.severe++;
		if (ratio > worstRatio) {
			worstRatio = ratio;
			worstSector = sector;
		}
	}
	if (worstRatio < 0)
		return grade;
	const int32 seconds = worstSector / 75;
	grade.worst.SetToFormat("%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
	const int32 total = grade.minor + grade.noticeable + grade.severe;
	if (grade.severe > 0) {
		grade.text.SetToFormat("%d of %d sectors in doubt would likely sound as a click or "
			"gap, the worst near %s.", (int)grade.severe, (int)total, grade.worst.String());
	} else if (grade.noticeable > 0) {
		grade.text.SetToFormat("%d of %d sectors in doubt might be heard as a faint tick, "
			"the likeliest near %s.", (int)grade.noticeable, (int)total, grade.worst.String());
	} else {
		grade.text.SetToFormat("all %d sectors in doubt differ only slightly from the music "
			"around them; unlikely to be heard.", (int)total);
	}
	return grade;
}
