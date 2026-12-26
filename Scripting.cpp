// Scripting for `hey`: read what CD Masher is doing, choose tracks and folders, and
// start, stop or eject. Meant for testing and for shell scripts. Everything is on the main
// window, e.g. `hey CDMasher GET State of Window 0` (the main window is Window 0); run
// `hey CDMasher getsuites of Window 0` for the list.

#include "MainWindow.h"
#include "WrappedText.h"
#include "NamesPage.h"
#include "PreferencesWindow.h"

#include <Application.h>
#include <CheckBox.h>
#include <ColumnListView.h>
#include <Entry.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Path.h>
#include <PropertyInfo.h>
#include <StatusBar.h>
#include <StringView.h>

#include <stdlib.h>
#include <utility>
#include <string.h>

#include <algorithm>
#include <stdio.h>
#include <set>
#include <vector>


static property_info sProperties[] = {
	{ "State", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"no disc, ready, ripping, stopping or the last rip's result: done, stopped, problems" },
	{ "Disc", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the album shown, or \"no disc\"" },
	{ "Status", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the status line under the progress bar" },
	{ "Stats", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 }, "the line of rip statistics" },
	{ "Progress", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"how far the rip is, 0 to 100" },
	{ "Tracks", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"one line per track: number, [x] if chosen, title, length, status" },
	{ "Selection", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the tracks to rip, by number: all, none, 6 or 1-3,5" },
	{ "Last", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the last rip: result, files saved, failed, skipped, uncertain, AccurateRip, seconds" },
	{ "Image", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"whether the whole-disc image is saved too" },
	{ "Lossy", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"save lossy files (true or false)" },
	{ "Lossless", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"save lossless files (true or false)" },
	{ "Wav", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"whether uncompressed WAV files are saved too (true or false)" },
	{ "WavFolder", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the folder for WAV files; setting it to nothing forgets it" },
	{ "ImageFolder", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the folder for whole-disc images; setting it to nothing forgets it" },
	{ "LossyFolder", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the folder for lossy files; it must exist" },
	{ "LosslessFolder", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the folder for lossless files; it must exist" },
	{ "Careful", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"careful reading (true or false)" },
	{ "EjectWhenDone", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"eject after a rip with no problems (true or false)" },
	{ "Replace", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"whether a scripted rip replaces files that exist; otherwise it skips them" },
	{ "LookupOn", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the lookup sources turned on, as words: musicbrainz cdtext haiku gnudb" },
	{ "AutoRip", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"rip a disc when it is inserted (true or false)" },
	{ "ExtraTags", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"write the additional MusicBrainz tags and attributes (true or false)" },
	{ "CueSheet", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"save a cue sheet in each album folder (true or false)" },
	{ "AlbumLog", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"save a short rip log in each album folder (true or false)" },
	{ "AccurateRip", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"check rips against AccurateRip (true or false)" },
	{ "CTDBRepair", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"repair damaged tracks with the CUETools Database's recovery data (true or false)" },
	{ "CTDB", { B_GET_PROPERTY, B_SET_PROPERTY, 0 },  { B_DIRECT_SPECIFIER, 0 },
		"check rips against the CUETools Database (true or false)" },
	{ "ID3v1", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"add ID3v1 to MP3 tags (true or false)" },
	{ "SaveCover", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"save the original cover in the album folder (true or false)" },
	{ "CoverName", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"file name of the saved cover, without the extension" },
	{ "CoverQuality", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"JPEG quality in percent, 30 to 100" },
	{ "CoverMaxKB", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"largest embedded cover in KB; 0 for no limit" },
	{ "LosslessCover", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"embedded cover size for lossless files: 0 original, 1200, 1000, 600, or -1 none" },
	{ "LossyCover", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"embedded cover size for lossy files, as LosslessCover" },
	{ "CoverSources", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"cover sources turned on, as words: caa itunes deezer" },
	{ "PreferredCover", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the cover source shown first: caa, itunes or deezer" },
	{ "LosslessFormat", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"FLAC or ALAC" },
	{ "LossyFormat", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"MP3, AAC, Ogg Vorbis or Opus" },
	{ "Quality", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"index of the lossy quality choice, 0 is the best" },
	{ "PreferredSource", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the lookup source shown first: musicbrainz, cdtext, haiku or gnudb" },
	{ "GnudbEmail", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the email address gnudb is given" },
	{ "DiscogsToken", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the personal Discogs token (reading says only whether one is set)" },
	{ "CoverList", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the labels of every cover on offer" },
	{ "AlbumPattern", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"file name pattern for albums" },
	{ "CompilationPattern", { B_GET_PROPERTY, B_SET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"file name pattern for compilations" },
	{ "SizeLimits", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the window's frame and smallest size" },
	{ "Sources", { B_GET_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"the entries of the Source menu, the shown one first" },
	{ "Rip", { B_EXECUTE_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"rips the chosen tracks; never asks questions" },
	{ "Stop", { B_EXECUTE_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 }, "stops the rip" },
	{ "Eject", { B_EXECUTE_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 }, "ejects the disc" },
	{ "Retry", { B_EXECUTE_PROPERTY, 0 }, { B_DIRECT_SPECIFIER, 0 },
		"encodes the failed files again from the kept audio" },
	{ 0 }
};


static const char* kSuite = "suite/vnd.OJDorson-CDMasher";


static void
AddScriptingSuite(BMessage* data)
{
	data->AddString("suites", kSuite);
	BPropertyInfo info(sProperties);
	data->AddFlat("messages", &info);
}


static bool
IsScriptingProperty(BMessage* message, int32 index, BMessage* specifier, int32 what,
	const char* property)
{
	BPropertyInfo info(sProperties);
	return info.FindMatch(message, index, specifier, what, property) >= 0;
}


status_t
MainWindow::GetSupportedSuites(BMessage* data)
{
	AddScriptingSuite(data);
	return BWindow::GetSupportedSuites(data);
}


BHandler*
MainWindow::ResolveSpecifier(BMessage* message, int32 index, BMessage* specifier, int32 what,
	const char* property)
{
	if (IsScriptingProperty(message, index, specifier, what, property))
		return _Current();
	return BWindow::ResolveSpecifier(message, index, specifier, what, property);
}


status_t
DiscPanel::GetSupportedSuites(BMessage* data)
{
	AddScriptingSuite(data);
	return BView::GetSupportedSuites(data);
}


BHandler*
DiscPanel::ResolveSpecifier(BMessage* message, int32 index, BMessage* specifier, int32 what,
	const char* property)
{
	if (IsScriptingProperty(message, index, specifier, what, property))
		return this;
	return BView::ResolveSpecifier(message, index, specifier, what, property);
}


static bool
ParseBool(const char* text, bool& value)
{
	if (strcasecmp(text, "true") == 0 || strcmp(text, "1") == 0 || strcasecmp(text, "on") == 0) {
		value = true;
		return true;
	}
	if (strcasecmp(text, "false") == 0 || strcmp(text, "0") == 0
		|| strcasecmp(text, "off") == 0) {
		value = false;
		return true;
	}
	return false;
}


// "all", "none", or numbers and ranges such as 1-3,5
static bool
ParseSelection(const BString& text, const std::vector<int32>& numbers, std::set<int32>& chosen)
{
	chosen.clear();
	if (text == "none")
		return true;
	if (text == "all") {
		chosen.insert(numbers.begin(), numbers.end());
		return true;
	}
	const char* at = text.String();
	while (*at != '\0') {
		char* end;
		long first = strtol(at, &end, 10);
		if (end == at)
			return false;
		long last = first;
		if (*end == '-') {
			at = end + 1;
			last = strtol(at, &end, 10);
			if (end == at)
				return false;
		}
		for (long n = first; n <= last; n++)
			chosen.insert((int32)n);
		if (*end == ',')
			end++;
		else if (*end != '\0')
			return false;
		at = end;
	}
	for (int32 n : chosen) {
		bool exists = false;
		for (int32 number : numbers)
			exists = exists || number == n;
		if (!exists)
			return false;
	}
	return true;
}


bool
DiscPanel::_HandleScript(BMessage* message)
{
	int32 index;
	BMessage specifier;
	int32 what;
	const char* property;
	if (message->GetCurrentSpecifier(&index, &specifier, &what, &property) != B_OK
		|| !IsScriptingProperty(message, index, &specifier, what, property))
		return false;

	BMessage reply(B_REPLY);
	status_t error = B_OK;
	BString result;
	bool hasResult = false;
	const bool get = message->what == B_GET_PROPERTY;
	const bool set = message->what == B_SET_PROPERTY;
	const BString name(property);
	const bool ripping = fRipThread >= 0;

	auto fail = [&](status_t code, const char* text) {
		error = code;
		reply.AddString("message", text);
	};
	auto answer = [&](const BString& text) {
		result = text;
		hasResult = true;
	};
	// the value of a SET, as text
	BString value;
	if (set) {
		const char* text;
		if (message->FindString("data", &text) == B_OK)
			value = text;
		else if (message->HasBool("data"))
			value = message->GetBool("data", false) ? "true" : "false";
		else if (message->HasInt32("data"))
			value << message->GetInt32("data", 0);
		else
			fail(B_BAD_VALUE, "no value given");
	}
	auto boolOf = [&](bool& flag) {
		if (!ParseBool(value.String(), flag))
			fail(B_BAD_VALUE, "expected true or false");
	};
	auto yesNo = [](bool flag) { return BString(flag ? "true" : "false"); };

	if (error != B_OK) {
		// the value was missing
	} else if (name == "State") {
		BString state;
		if (ripping)
			state = fCancel ? "stopping" : "ripping";
		else if (fAlbum.tracks.empty())
			state = "no disc";
		else if (!fLastRip.IsEmpty() && fLastRipDisc == fDisc.id && fOutcomeCurrent) {
			// how the last rip on this disc ended: done, stopped or problems
			int32 space = fLastRip.FindFirst(' ');
			fLastRip.CopyInto(state, 0, space > 0 ? space : fLastRip.Length());
		} else
			state = "ready";
		answer(state);
	} else if (name == "Disc") {
		BString text("no disc");
		if (!fAlbum.tracks.empty()) {
			text.SetToFormat("%s - %s (%d tracks)", fAlbum.artist.String(),
				fAlbum.title.String(), (int)fAlbum.tracks.size());
		}
		answer(text);
	} else if (name == "Status") {
		answer(fStatus->Text());
	} else if (name == "Stats") {
		answer(fStats->Text());
	} else if (name == "Progress") {
		BString text;
		text.SetToFormat("%.0f", fProgress->CurrentValue() / std::max(1.0f,
			fProgress->MaxValue()) * 100);
		answer(text);
	} else if (name == "Tracks") {
		BString text;
		for (size_t i = 0; i < fAlbum.tracks.size(); i++) {
			const Track& track = fAlbum.tracks[i];
			int32 seconds = (int32)(track.length / 1000000);
			BString line;
			line.SetToFormat("%2d %s %s (%d:%02d) %s\n", (int)track.number,
				track.selected ? "[x]" : "[ ]", track.title.String(), (int)(seconds / 60),
				(int)(seconds % 60), i < fStatuses.size() ? fStatuses[i].String() : "");
			text << line;
		}
		answer(text);
	} else if (name == "LookupOn") {
		if (get) {
			BString on;
			for (const auto& one : { std::make_pair("musicbrainz", fSettings.useMusicBrainz),
					std::make_pair("cdtext", fSettings.useCDText),
					std::make_pair("haiku", fSettings.useHaiku),
					std::make_pair("gnudb", fSettings.useGnudb) }) {
				if (one.second)
					on << (on.IsEmpty() ? "" : " ") << one.first;
			}
			answer(on.IsEmpty() ? BString("none") : on);
		} else {
			fSettings.useMusicBrainz = value.FindFirst("musicbrainz") >= 0;
			fSettings.useCDText = value.FindFirst("cdtext") >= 0;
			fSettings.useHaiku = value.FindFirst("haiku") >= 0;
			fSettings.useGnudb = value.FindFirst("gnudb") >= 0;
			_SaveSettings();
			_UpdateSources();
		}
	} else if (name == "SizeLimits") {
		float minWidth, maxWidth, minHeight, maxHeight;
		Window()->GetSizeLimits(&minWidth, &maxWidth, &minHeight, &maxHeight);
		BString text;
		text.SetToFormat("frame %.0f x %.0f, smallest %.0f x %.0f (without the title bar)",
			Window()->Frame().Width() + 1, Window()->Frame().Height() + 1, minWidth + 1, minHeight + 1);
		answer(text);
	} else if (name == "Sources") {
		BString list;
		BMenu* menu = fSourceMenu->Menu();
		for (int32 i = 0; i < menu->CountItems(); i++) {
			list << (i > 0 ? "\n" : "") << (menu->ItemAt(i)->IsMarked() ? "* " : "  ")
				<< menu->ItemAt(i)->Label();
		}
		answer(list);
	} else if (name == "Last") {
		answer(fLastRip.IsEmpty() ? BString("no rip yet") : fLastRip);
	} else if (name == "Selection") {
		std::vector<int32> numbers;
		for (const Track& track : fAlbum.tracks)
			numbers.push_back(track.number);
		if (get) {
			BString text;
			for (const Track& track : fAlbum.tracks) {
				if (!track.selected)
					continue;
				if (!text.IsEmpty())
					text << ",";
				text << (int32)track.number;
			}
			answer(text.IsEmpty() ? BString("none") : text);
		} else if (ripping) {
			fail(B_BUSY, "a rip is in progress");
		} else if (fAlbum.tracks.empty()) {
			fail(B_NO_INIT, "no disc");
		} else {
			std::set<int32> chosen;
			if (!ParseSelection(value, numbers, chosen)) {
				fail(B_BAD_VALUE, "use all, none, or track numbers such as 6 or 1-3,5");
			} else {
				// a choice made by hand, even when it is every track
				std::vector<bool> picked;
				for (const Track& track : fAlbum.tracks)
					picked.push_back(chosen.count(track.number) > 0);
				_ChooseTracks(picked, false);
				_UpdatePreview();
				_UpdateControls();
			}
		}
	} else if (name == "Lossy" || name == "Lossless" || name == "Careful"
		|| name == "EjectWhenDone" || name == "Image" || name == "Wav") {
		BCheckBox* box = name == "Lossy" ? fEnabled[0] : name == "Lossless" ? fEnabled[1]
			: name == "Careful" ? fCareful : name == "Image" ? fImage : name == "Wav" ? fWav
			: fEject;
		if (get) {
			answer(yesNo(box->Value() == B_CONTROL_ON));
		} else if (ripping) {
			fail(B_BUSY, "a rip is in progress");
		} else {
			bool flag = false;
			boolOf(flag);
			if (error == B_OK) {
				box->SetValue(flag ? B_CONTROL_ON : B_CONTROL_OFF);
				box->Invoke();	// as if it had been clicked
			}
		}
	} else if (name == "AutoRip" || name == "ExtraTags" || name == "CueSheet"
		|| name == "AlbumLog" || name == "AccurateRip" || name == "CTDB" || name == "CTDBRepair" || name == "ID3v1"
		|| name == "SaveCover") {
		struct { const char* name; const char* key; bool current; } flags[] = {
			{ "AutoRip", "autorip", fAutoRip->Value() == B_CONTROL_ON },
			{ "ExtraTags", "extra tags", fSettings.extraTags },
			{ "CueSheet", "cue sheet", fSettings.cueSheet },
			{ "AlbumLog", "album log", fSettings.albumLog },
			{ "AccurateRip", "accuraterip", fSettings.checkAccurateRip },
			{ "CTDB", "ctdb", fSettings.checkCTDB },
			{ "CTDBRepair", "ctdb repair", fSettings.repairCTDB },
			{ "ID3v1", "id3v1", fSettings.id3v1 },
			{ "SaveCover", "save cover", fSettings.saveCover } };
		for (const auto& flag : flags) {
			if (name != flag.name)
				continue;
			if (get) {
				answer(yesNo(flag.current));
			} else if (ripping) {
				fail(B_BUSY, "a rip is in progress");
			} else {
				bool on = false;
				boolOf(on);
				if (error == B_OK) {
					BMessage change(kMsgPrefsSet);
					change.AddBool(flag.key, on);
					MessageReceived(&change);
				}
			}
		}
	} else if (name == "CoverName" || name == "CoverQuality" || name == "CoverMaxKB"
		|| name == "LosslessCover" || name == "LossyCover" || name == "Quality") {
		if (get) {
			BString text;
			if (name == "CoverName") text = fSettings.coverName;
			else if (name == "CoverQuality") text << fSettings.coverQuality;
			else if (name == "CoverMaxKB") text << fSettings.coverMaxKB;
			else if (name == "LosslessCover") text << fSettings.losslessCoverEdge;
			else if (name == "LossyCover") text << fSettings.mp3CoverEdge;
			else {
				BMenuItem* marked = fQuality->Menu()->FindMarked();
				text << (marked != NULL ? fQuality->Menu()->IndexOf(marked) : 0);
			}
			answer(text);
		} else if (ripping) {
			fail(B_BUSY, "a rip is in progress");
		} else {
			BMessage change(kMsgPrefsSet);
			if (name == "CoverName") {
				change.AddString("cover name", value);
			} else {
				char* end = NULL;
				long number = strtol(value.String(), &end, 10);
				if (end == value.String() || *end != '\0') {
					fail(B_BAD_VALUE, "expected a number");
				} else {
					const char* key = name == "CoverQuality" ? "cover quality"
						: name == "CoverMaxKB" ? "cover max kb"
						: name == "LosslessCover" ? "lossless cover"
						: name == "LossyCover" ? "mp3 cover" : "quality";
					change.AddInt32(key, (int32)number);
				}
			}
			if (error == B_OK)
				MessageReceived(&change);
		}
	} else if (name == "CoverSources") {
		if (get) {
			BString text;
			if (fSettings.useCAA) text << "caa ";
			if (fSettings.useITunes) text << "itunes ";
			if (fSettings.useDeezer) text << "deezer";
			text.Trim();
			answer(text);
		} else {
			BMessage change(kMsgPrefsSet);
			change.AddBool("use caa", value.IFindFirst("caa") >= 0);
			change.AddBool("use itunes", value.IFindFirst("itunes") >= 0);
			change.AddBool("use deezer", value.IFindFirst("deezer") >= 0);
			MessageReceived(&change);
		}
	} else if (name == "PreferredCover") {
		static const char* kCoverNames[] = { "caa", "itunes", "deezer" };
		if (get) {
			answer(kCoverNames[std::max((int32)0, std::min((int32)2, fSettings.preferredCover))]);
		} else {
			int32 index = -1;
			for (int32 i = 0; i < 3; i++) {
				if (value.ICompare(kCoverNames[i]) == 0)
					index = i;
			}
			if (index < 0) {
				fail(B_BAD_VALUE, "use caa, itunes or deezer");
			} else {
				BMessage change(kMsgPrefsSet);
				change.AddInt32("preferred cover", index);
				MessageReceived(&change);
			}
		}
	} else if (name == "LosslessFormat" || name == "LossyFormat") {
		const bool lossy = name == "LossyFormat";
		if (get) {
			answer(FormatName(lossy ? fSettings.lossyFormat : fSettings.losslessFormat));
		} else if (ripping) {
			fail(B_BUSY, "a rip is in progress");
		} else {
			int32 found = -1;
			for (int32 f = 0; f < FORMAT_COUNT; f++) {
				if (IsLossy((Format)f) == lossy && f != FORMAT_IMAGE
						&& value.ICompare(FormatName((Format)f)) == 0)
					found = f;
			}
			if (found < 0 && !lossy && value.ICompare("ALAC") == 0)
				found = FORMAT_ALAC;
			if (found < 0) {
				fail(B_BAD_VALUE, lossy ? "use MP3, AAC, Ogg Vorbis or Opus"
					: "use FLAC or ALAC");
			} else {
				BMessage change(kMsgPrefsSet);
				change.AddInt32(lossy ? "lossy format" : "lossless format", found);
				MessageReceived(&change);
			}
		}
	} else if (name == "PreferredSource" || name == "GnudbEmail") {
		if (get) {
			if (name == "GnudbEmail") {
				answer(fSettings.gnudbEmail);
			} else {
				static const char* kNames[] = { "musicbrainz", "gnudb", "cdtext", "haiku", "discogs" };
				int32 index = std::max((int32)0, std::min((int32)SOURCE_COUNT - 1, fSettings.preferredSource));
				answer(kNames[index]);
			}
		} else {
			BMessage change(kMsgPrefsLookup);
			int32 preferred = fSettings.preferredSource;
			BString email = fSettings.gnudbEmail;
			if (name == "GnudbEmail") {
				email = value;
			} else {
				static const char* kNames[] = { "musicbrainz", "gnudb", "cdtext", "haiku", "discogs" };
				preferred = -1;
				for (int32 i = 0; i < SOURCE_COUNT; i++) {
					if (value.ICompare(kNames[i]) == 0)
						preferred = i;
				}
			}
			if (preferred < 0) {
				fail(B_BAD_VALUE, "use musicbrainz, gnudb, cdtext, haiku or discogs");
			} else {
				change.AddInt32("preferred", preferred);
				change.AddBool("gnudb", fSettings.useGnudb);
				change.AddBool("musicbrainz", fSettings.useMusicBrainz);
				change.AddBool("cdtext", fSettings.useCDText);
				change.AddBool("haiku", fSettings.useHaiku);
				change.AddString("email", email);
				MessageReceived(&change);
			}
		}
	} else if (name == "DiscogsToken") {
		if (get)
			answer(fSettings.discogsToken.IsEmpty() ? "not set" : "set");
		else {
			BMessage change(kMsgPrefsSet);
			change.AddString("discogs token", value);
			MessageReceived(&change);
		}
	} else if (name == "CoverList") {
		BString list;
		for (auto& entry : fCoverLabels)
			list << entry.second << "\n";
		answer(list);
	} else if (name == "AlbumPattern" || name == "CompilationPattern") {
		const bool album = name == "AlbumPattern";
		if (get) {
			answer(album ? fSettings.names.album : fSettings.names.compilation);
		} else {
			BMessage change(kMsgPrefsNames);
			change.AddString(album ? "album pattern" : "compilation pattern", value);
			MessageReceived(&change);
		}
	} else if (name == "Replace") {
		if (get) {
			answer(yesNo(fScriptReplace));
		} else {
			bool flag = false;
			boolOf(flag);
			if (error == B_OK)
				fScriptReplace = flag;
		}
	} else if (name == "LossyFolder" || name == "LosslessFolder" || name == "ImageFolder"
		|| name == "WavFolder") {
		const int32 row = name == "LossyFolder" ? 0 : 1;
		const Format format = name == "ImageFolder" ? FORMAT_IMAGE : name == "WavFolder"
			? FORMAT_WAV : _RowFormat(row);
		if (get) {
			answer(fSettings.formats[format].folder);
		} else if (ripping) {
			fail(B_BUSY, "a rip is in progress");
		} else if (value.IsEmpty() || value == "none") {
			// forgets the folder, as it was before one was chosen
			fSettings.formats[format].folder = "";
			fSettings.formats[format].volume = "";
			_UpdateFolders();
			_SendPreferences();
			_SaveSettings();
		} else {
			entry_ref ref;
			BEntry entry(value.String(), true);
			if (entry.GetRef(&ref) != B_OK || !entry.IsDirectory())
				fail(B_ENTRY_NOT_FOUND, "that folder doesn't exist");
			else
				_SetFolder(format, ref);
		}
	} else if (name == "Rip") {
		if (ripping) {
			fail(B_BUSY, "a rip is in progress");
		} else if (fAlbum.tracks.empty()) {
			fail(B_NO_INIT, "no disc");
		} else {
			bool any = (fImage->Value() == B_CONTROL_ON || fWav->Value() == B_CONTROL_ON)
				&& fEnabled[0]->Value() != B_CONTROL_ON && fEnabled[1]->Value() != B_CONTROL_ON;
			for (const Track& track : fAlbum.tracks)
				any = any || track.selected;
			if (!any) {
				fail(B_BAD_VALUE, "no tracks are chosen");
			} else if (fEnabled[0]->Value() != B_CONTROL_ON
				&& fEnabled[1]->Value() != B_CONTROL_ON && fImage->Value() != B_CONTROL_ON
				&& fWav->Value() != B_CONTROL_ON) {
				fail(B_BAD_VALUE, "no format is turned on");
			} else {
				fScripted = true;
				_PauseAutoRip();
				_StartRip();
				fScripted = false;
				if (fRipThread < 0)
					fail(B_ERROR, "the rip didn't start (see the status line)");
				else
					answer("started");
			}
		}
	} else if (name == "Stop") {
		if (!ripping) {
			fail(B_BAD_VALUE, "no rip is running");
		} else {
			fCancel = true;
			fStatus->SetText("Stopping\xe2\x80\xa6");
			answer("stopping");
		}
	} else if (name == "Retry") {
		if (ripping) {
			fail(B_BUSY, "a rip is in progress");
		} else if (fRetry.empty() || fRetryDisc != fDisc.id) {
			fail(B_BAD_VALUE, "no failed encodes to retry");
		} else {
			fScripted = true;
			fRetrying = true;
			_StartRip();
			if (fRipThread < 0)
				fRetrying = false;
			fScripted = false;
			if (fRipThread < 0)
				fail(B_ERROR, "the retry didn't start (see the status line)");
			else
				answer("started");
		}
	} else if (name == "Eject") {
		if (ripping)
			fail(B_BUSY, "a rip is in progress");
		else {
			_Eject();
			answer("ejecting");
		}
	} else {
		return false;
	}

	if (get && !hasResult && error == B_OK)
		error = B_ERROR;
	if (hasResult && (get || message->what == B_EXECUTE_PROPERTY))
		reply.AddString("result", result);
	reply.AddInt32("error", error);
	message->SendReply(&reply);
	return true;
}
