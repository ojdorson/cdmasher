#ifndef TRACK_SELECTION_H
#define TRACK_SELECTION_H


#include <SupportDefs.h>

#include <algorithm>
#include <vector>


enum ClickKind {
	CLICK_PLAIN,
	CLICK_TOGGLE,	// Command or Control
	CLICK_RANGE		// Shift
};


// A list of tracks to rip. While byDefault is set every track is chosen without anyone having
// chosen it, and the first click picks just that track. Choosing nothing returns to that.
inline void
ApplyTrackClick(std::vector<bool>& chosen, bool& byDefault, int32& anchor, int32 index,
	ClickKind kind)
{
	const int32 count = chosen.size();
	if (index < 0 || index >= count)
		return;
	if (kind == CLICK_RANGE) {
		const int32 from = byDefault || anchor < 0 || anchor >= count ? 0 : anchor;
		if (byDefault)
			std::fill(chosen.begin(), chosen.end(), false);
		for (int32 i = std::min(from, index); i <= std::max(from, index); i++)
			chosen[i] = true;
		byDefault = false;
		if (!byDefault && anchor < 0)
			anchor = from;
		return;
	}
	if (byDefault) {
		if (kind == CLICK_PLAIN) {
			std::fill(chosen.begin(), chosen.end(), false);
			chosen[index] = true;
		} else
			chosen[index] = false;
		byDefault = false;
	} else
		chosen[index] = !chosen[index];
	anchor = index;
	if (std::none_of(chosen.begin(), chosen.end(), [](bool on) { return on; })) {
		std::fill(chosen.begin(), chosen.end(), true);
		byDefault = true;
		anchor = -1;
	}
}


#endif
