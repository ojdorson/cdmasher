#include "Substitute.h"

#include <Entry.h>
#include <Node.h>
#include <Path.h>
#include <Query.h>
#include <Volume.h>
#include <VolumeRoster.h>

#include <algorithm>
#include <set>


static BString
TextOf(BNode& node, const char* name)
{
	BString value;
	node.ReadAttrString(name, &value);
	return value;
}


static int32
NumberOf(BNode& node, const char* name)
{
	int32 value = 0;
	if (node.ReadAttr(name, B_INT32_TYPE, 0, &value, sizeof(value)) != (ssize_t)sizeof(value))
		return 0;
	return value;
}


std::vector<SubstituteSource>
FindSubstituteSources(const BString& recordingID, const BString& title,
	const BString& excludeReleaseID, const BString& excludeDiscID)
{
	std::vector<SubstituteSource> sources;
	if (recordingID.IsEmpty())
		return sources;
	std::set<BString> seen;
	// looks at a file a query found, and keeps it if it holds the recording and is vouched for
	auto consider = [&](const entry_ref& ref) {
		BNode node(&ref);
		if (node.InitCheck() != B_OK || TextOf(node, "MusicBrainz:RecordingID") != recordingID)
			return;
		BPath path(&ref);
		if (!seen.insert(BString(path.Path())).second)
			return;
		const BString release = TextOf(node, "MusicBrainz:ReleaseID");
		if ((!excludeReleaseID.IsEmpty() && release == excludeReleaseID)
				|| (!excludeDiscID.IsEmpty() && TextOf(node, "Rip:DiscID") == excludeDiscID))
			return;
		if (TextOf(node, "Rip:Method") == "Substituted")
			return;
		SubstituteSource source;
		if (TextOf(node, "Rip:AccurateRip") == "Verified") {
			source.vouchedBy = "AccurateRip";
			source.confidence = NumberOf(node, "Rip:AccurateRipConfidence");
		} else if (TextOf(node, "Rip:CTDB") == "Verified") {
			source.vouchedBy = "CTDB";
			source.confidence = NumberOf(node, "Rip:CTDBConfidence");
		} else if (TextOf(node, "Rip:Check") == "Drives agree") {
			source.vouchedBy = "drives agreeing";
			source.confidence = NumberOf(node, "Rip:DrivesAgree");
		} else
			return;
		source.path = path.Path();
		source.album = TextOf(node, "Audio:Album");
		source.releaseID = release;
		// a lossy file carries its encoder setting; the lossless formats have none
		BString extension(source.path);
		extension.ToLower();
		source.lossless = TextOf(node, "Rip:Quality").IsEmpty()
			&& (extension.EndsWith(".flac") || extension.EndsWith(".m4a")
				|| extension.EndsWith(".wav"));
		sources.push_back(source);
	};
	auto search = [&](BVolume& volume, const char* attribute, const BString& value) {
		BQuery query;
		query.SetVolume(&volume);
		query.PushAttr(attribute);
		query.PushString(value.String());
		query.PushOp(B_EQ);
		if (query.Fetch() != B_OK)
			return;
		entry_ref ref;
		while (query.GetNextRef(&ref) == B_OK)
			consider(ref);
	};
	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		if (!volume.KnowsQuery())
			continue;
		// the ID's own index may not exist on this drive: then the title, which always has one
		search(volume, "MusicBrainz:RecordingID", recordingID);
		if (!title.IsEmpty()) {
			search(volume, "Media:Title", title);
			search(volume, "Audio:Title", title);
		}
	}
	std::stable_sort(sources.begin(), sources.end(),
		[](const SubstituteSource& a, const SubstituteSource& b) {
			if (a.lossless != b.lossless)
				return a.lossless;
			return a.confidence > b.confidence;
		});
	return sources;
}
