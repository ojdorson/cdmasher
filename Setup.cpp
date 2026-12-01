#include "Setup.h"

#include <Alignment.h>
#include <Catalog.h>
#include <InterfaceDefs.h>
#include <MimeType.h>

#include <stdlib.h>
#include <unistd.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Setup"


const Tool kTools[] = {
	{ "lame", "lame" },				// MP3
	{ "flac", "flac_tools" },		// FLAC
	// ALAC, AAC, Ogg Vorbis, Opus, and checking every file
	{ "ffmpeg", "ffmpeg8_tools" },
	{ "curl", "curl" }				// disc lookup
};
const int32 kToolCount = sizeof(kTools) / sizeof(kTools[0]);

static const char* kAudioType = "audio";


struct Attribute {
	const char*	name;
	const char*	label;
	type_code	type;
	int32		width;
};


static const Attribute kAttributes[] = {
	{ "Audio:AlbumArtist", B_TRANSLATE_MARK("Album artist"), B_STRING_TYPE, 120 },
	{ "Audio:Composer", B_TRANSLATE_MARK("Composer"), B_STRING_TYPE, 120 },
	{ "Audio:Disc", B_TRANSLATE_MARK("Disc"), B_INT32_TYPE, 40 },
	{ "Audio:ReleaseDate", B_TRANSLATE_MARK("Release date"), B_STRING_TYPE, 80 },
	{ "Audio:ISRC", "ISRC", B_STRING_TYPE, 100 }
};


bool
IsInstalled(const char* command)
{
	BString path(getenv("PATH"));
	int32 start = 0;
	while (start <= path.Length()) {
		int32 end = path.FindFirst(':', start);
		if (end < 0)
			end = path.Length();
		BString candidate;
		path.CopyInto(candidate, start, end - start);
		candidate << "/" << command;
		if (access(candidate.String(), X_OK) == 0)
			return true;
		start = end + 1;
	}
	return false;
}


static void
Append(BString& list, const char* name)
{
	if (!list.IsEmpty())
		list << ", ";
	list << name;
}


// The list is stored as parallel fields, so every field an existing entry can
// have needs one value per entry.
AttributeStatus
UpdateAttributeList(BMessage& info)
{
	AttributeStatus status;
	for (const Attribute& attribute : kAttributes) {
		const char* label = B_TRANSLATE_NOCOLLECT(attribute.label);
		int32 found = -1;
		const char* name;
		for (int32 i = 0; found < 0 && info.FindString("attr:name", i, &name) == B_OK; i++) {
			if (strcmp(name, attribute.name) == 0)
				found = i;
		}
		if (found >= 0) {
			if (strcmp(info.GetString("attr:public_name", found, ""), label) == 0
				&& info.GetInt32("attr:type", found, 0) == (int32)attribute.type) {
				status.current++;
			} else {
				info.ReplaceString("attr:public_name", found, label);
				info.ReplaceInt32("attr:type", found, attribute.type);
				status.different++;
				Append(status.differentNames, label);
			}
			continue;
		}
		info.AddString("attr:name", attribute.name);
		info.AddString("attr:public_name", label);
		info.AddInt32("attr:type", attribute.type);
		info.AddBool("attr:viewable", true);
		info.AddBool("attr:editable", true);
		info.AddInt32("attr:width", attribute.width);
		info.AddInt32("attr:alignment", B_ALIGN_LEFT);
		info.AddString("attr:display_as", "");
		status.missing++;
		Append(status.missingNames, label);
	}
	return status;
}


status_t
CheckAttributes(AttributeStatus& status)
{
	BMimeType type(kAudioType);
	BMessage info;
	status_t result = type.GetAttrInfo(&info);
	if (result == B_OK)
		status = UpdateAttributeList(info);
	return result;
}


status_t
RegisterAttributes()
{
	BMimeType type(kAudioType);
	BMessage info;
	status_t result = type.GetAttrInfo(&info);
	if (result != B_OK)
		return result;
	AttributeStatus status = UpdateAttributeList(info);
	if (status.missing == 0 && status.different == 0)
		return B_OK;
	return type.SetAttrInfo(&info);
}
