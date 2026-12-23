#include "LibraryCheck.h"

#include <Directory.h>
#include <Entry.h>
#include <Node.h>
#include <Path.h>
#include <Query.h>
#include <Volume.h>
#include <VolumeRoster.h>

#include <algorithm>


static BString
TextOf(BNode& node, const char* name)
{
	BString value;
	node.ReadAttrString(name, &value);
	return value;
}


static bool
IsAudio(const BString& name)
{
	static const char* kExtensions[] = { ".m4a", ".mp3", ".flac", ".ogg", ".opus", ".wav",
		".aiff" };
	BString lower(name);
	lower.ToLower();
	for (const char* extension : kExtensions) {
		if (lower.EndsWith(extension))
			return true;
	}
	return false;
}


// the file's extension, in lower case, without the dot
static BString
FormatOf(const BString& name)
{
	BString lower(name);
	lower.ToLower();
	int32 dot = lower.FindLast('.');
	return BString(dot >= 0 ? lower.String() + dot + 1 : "");
}


LibraryReport
CheckLibrary(const BString& discID, const std::vector<BString>& albumFolders)
{
	LibraryReport report;
	std::set<BString> seen;
	// looks at one file: it counts if it is of this disc, or sits in the album's own folder and
	// no other disc claims it
	auto consider = [&](const entry_ref& ref, bool inFolder) {
		BPath path(&ref);
		// a file in the Trash is not in the library, though it keeps its attributes
		BString where(path.Path());
		where.ToLower();
		if (where.FindFirst("/trash/") >= 0 || where.FindFirst("/.trash") >= 0)
			return;
		if (!IsAudio(BString(path.Leaf())) || !seen.insert(BString(path.Path())).second)
			return;
		BNode node(&ref);
		if (node.InitCheck() != B_OK)
			return;
		const BString disc = TextOf(node, "Rip:DiscID");
		if (disc != discID && !(inFolder && disc.IsEmpty()))
			return;
		int32 number = 0;
		node.ReadAttr("Audio:Track", B_INT32_TYPE, 0, &number, sizeof(number));
		if (number <= 0)
			return;
		// a power cut can leave a file under its finished name with little or none of its
		// contents (names and attributes are journaled, data is not): an empty file, or one
		// far too small for its length, is missing, not done
		off_t size = 0;
		int64 length = 0;
		if (node.GetSize(&size) != B_OK || size <= 0)
			return;
		if (node.ReadAttr("Media:Length", B_INT64_TYPE, 0, &length, sizeof(length))
				== (ssize_t)sizeof(length) && length > 0
				&& size < (off_t)(length / 1000000) * 1000)
			return;
		const BString extension = FormatOf(BString(path.Leaf()));
		const bool vouched = TextOf(node, "Rip:AccurateRip") == "Verified"
			|| TextOf(node, "Rip:CTDB") == "Verified" || TextOf(node, "Rip:Check") == "Drives agree"
			|| TextOf(node, "Rip:Check") == "Verified later";
		report.tracks.insert(number);
		report.inFormat[extension].insert(number);
		if (vouched) {
			report.verified.insert(number);
			report.goodInFormat[extension].insert(number);
		}
		report.formats.insert(extension);
		if (report.folder.IsEmpty()) {
			BPath parent;
			path.GetParent(&parent);
			report.folder = parent.Path();
		}
	};

	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		if (!volume.KnowsQuery() || discID.IsEmpty())
			continue;
		BQuery query;
		query.SetVolume(&volume);
		query.PushAttr("Rip:DiscID");
		query.PushString(discID.String());
		query.PushOp(B_EQ);
		if (query.Fetch() != B_OK)
			continue;
		entry_ref ref;
		while (query.GetNextRef(&ref) == B_OK)
			consider(ref, false);
	}
	for (const BString& folder : albumFolders) {
		BDirectory directory(folder.String());
		if (directory.InitCheck() != B_OK)
			continue;
		entry_ref ref;
		while (directory.GetNextRef(&ref) == B_OK)
			consider(ref, true);
	}
	return report;
}
