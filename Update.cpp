#include "Update.h"

#include <Message.h>

#include <stdlib.h>
#include <string.h>

#include <private/shared/Json.h>

#include <vector>

#include "Process.h"
#include "Version.h"


namespace {

// "v1.0-beta1" or "1.0": numbers, then how final the release is (alpha < beta < rc < release)
struct Version {
	int	numbers[3] = { 0, 0, 0 };
	int	stage = 3;
	int	stageNumber = 0;
};


Version
ParseVersion(const char* text)
{
	Version version;
	if (*text == 'v')
		text++;
	for (int i = 0; i < 3; i++) {
		version.numbers[i] = atoi(text);
		while (*text != '\0' && *text != '.' && *text != '-')
			text++;
		if (*text != '.')
			break;
		text++;
	}
	const char* stage = strchr(text, '-');
	if (stage != NULL) {
		stage++;
		if (strncmp(stage, "alpha", 5) == 0) {
			version.stage = 0;
			version.stageNumber = atoi(stage + 5);
		} else if (strncmp(stage, "beta", 4) == 0) {
			version.stage = 1;
			version.stageNumber = atoi(stage + 4);
		} else if (strncmp(stage, "rc", 2) == 0) {
			version.stage = 2;
			version.stageNumber = atoi(stage + 2);
		}
	}
	return version;
}


bool
IsNewer(const Version& a, const Version& b)
{
	for (int i = 0; i < 3; i++) {
		if (a.numbers[i] != b.numbers[i])
			return a.numbers[i] > b.numbers[i];
	}
	if (a.stage != b.stage)
		return a.stage > b.stage;
	return a.stageNumber > b.stageNumber;
}

}	// namespace


status_t
CheckForUpdate(BString& tag, BString& url, bool& newer)
{
	std::vector<BString> arguments = { "curl", "--silent", "--location", "--max-time", "20",
		"--user-agent", CDMASHER_AGENT, "--header", "Accept: application/vnd.github+json",
		"https://api.github.com/repos/ojdorson/cdmasher/releases?per_page=20" };
	BString body;
	status_t status = RunProcess(arguments, [&](const void* data, size_t size) {
		body.Append((const char*)data, size);
	}, NULL, NULL);
	if (status != B_OK)
		return status;

	BMessage list;
	if (BPrivate::BJson::Parse(body, list) != B_OK)
		return B_BAD_DATA;

	// a testing switch: pretend to be an older version
	Version current = ParseVersion(getenv("CDMASHER_UPDATE_TEST") != NULL ? "0.1" : CDMASHER_VERSION);
	Version best = current;
	newer = false;
	for (int32 i = 0;; i++) {
		BString key;
		key << i;
		BMessage release;
		if (list.FindMessage(key.String(), &release) != B_OK)
			break;
		if (release.GetBool("draft", false))
			continue;
		BString name(release.GetString("tag_name", ""));
		if (name.IsEmpty())
			continue;
		Version candidate = ParseVersion(name.String());
		if (IsNewer(candidate, best)) {
			best = candidate;
			tag = name;
			url = release.GetString("html_url", "");
			newer = true;
		}
	}
	return B_OK;
}
