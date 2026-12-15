#include "DriveOffsets.h"

#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>

#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "Disc.h"
#include "Process.h"
#include "Reader.h"
#include "Version.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DriveOffsets"


static const char* kListAddress = "http://www.accuraterip.com/driveoffsets.htm";


// the list names some makers differently from what their drives report
static BString
ListVendor(const BString& vendor)
{
	if (vendor == "HL-DT-ST")
		return "LG Electronics";
	if (vendor == "MATSHITA")
		return "Panasonic";
	return vendor;
}


static BString
CellText(const BString& cell)
{
	BString text;
	bool inTag = false;
	for (int32 i = 0; i < cell.Length(); i++) {
		if (cell[i] == '<')
			inTag = true;
		else if (cell[i] == '>')
			inTag = false;
		else if (!inTag)
			text.Append(cell[i], 1);
	}
	text.ReplaceAll("&nbsp;", " ");
	text.ReplaceAll("&amp;", "&");
	return text.Trim();
}


// "DVDRAM GUD0N", or the same followed by a single letter for a variant
static bool
SameModel(const BString& listed, const BString& model)
{
	if (listed.ICompare(model) == 0)
		return true;
	if (listed.Length() < model.Length() + 2 || listed.ICompare(model, model.Length()) != 0)
		return false;
	BString rest(listed.String() + model.Length());
	if (rest[0] != ' ')
		return false;
	rest.Trim();
	return rest.Length() == 1;
}


void
MatchOffsets(const BString& page, const DriveInfo& drive, std::vector<OffsetEntry>& matches)
{
	matches.clear();
	std::vector<OffsetEntry> otherMakers;
	BString vendor = ListVendor(drive.vendor);

	int32 row = page.IFindFirst("<tr");
	while (row >= 0) {
		int32 next = page.IFindFirst("<tr", row + 3);
		int32 end = next >= 0 ? next : page.Length();

		std::vector<BString> cells;
		int32 cell = page.IFindFirst("<td", row);
		while (cell >= 0 && cell < end && cells.size() < 4) {
			int32 close = page.IFindFirst("</td>", cell);
			if (close < 0 || close > end)
				break;
			BString raw;
			page.CopyInto(raw, cell, close - cell);
			cells.push_back(CellText(raw));
			cell = page.IFindFirst("<td", close);
		}
		row = next;
		if (cells.size() < 4)
			continue;

		int32 split = cells[0].FindFirst(" - ");
		if (split < 0)
			continue;
		BString maker, model;
		cells[0].CopyInto(maker, 0, split);
		model = cells[0].String() + split + 3;
		maker.Trim();
		model.Trim();
		if (!SameModel(model, drive.model))
			continue;

		// withdrawn entries have words where the offset belongs
		char* rest = NULL;
		long offset = strtol(cells[1].String(), &rest, 10);
		if (rest == cells[1].String() || *rest != '\0' || labs(offset) > 3000)
			continue;

		OffsetEntry entry;
		entry.name = cells[0];
		entry.offset = offset;
		entry.submissions = atoi(cells[2].String());
		entry.agreement = cells[3];
		if (maker.ICompare(vendor) == 0)
			matches.push_back(entry);
		else
			otherMakers.push_back(entry);
	}

	// another maker's entry is only offered, never taken as this drive's
	if (matches.empty())
		matches = otherMakers;
	std::sort(matches.begin(), matches.end(),
		[](const OffsetEntry& a, const OffsetEntry& b) { return a.submissions > b.submissions; });
}


status_t
LookUpOffsets(const DriveInfo& drive, std::vector<OffsetEntry>& matches)
{
	BString page;
	BString errors;
	status_t status = RunProcess({ "curl", "--silent", "--show-error", "--fail", "--location",
		"--max-time", "60", "--user-agent", CDMASHER_AGENT, kListAddress },
		[&](const void* data, size_t size) {
			page.Append(static_cast<const char*>(data), size);
		}, &errors, NULL);
	if (status != B_OK)
		return B_IO_ERROR;
	// a page without a table isn't the list
	if (page.IFindFirst("<td") < 0)
		return B_BAD_DATA;
	MatchOffsets(page, drive, matches);
	return B_OK;
}


static status_t
ReadSection(const Disc& disc, const Track& track, int32 frames, int32 offset,
	const BString& file, std::vector<uint8>& samples)
{
	int32 audioStart, audioEnd;
	AudioRange(disc.info.tracks, audioStart, audioEnd);
	std::atomic<bool> cancel(false);
	ReadProblems problems;
	samples.clear();
	return ReadTrackDirect(disc.device, track.startFrame, frames, offset,
		audioStart, audioEnd, file, cancel,
		[&](const void* data, size_t size, float) {
			const uint8* bytes = static_cast<const uint8*>(data);
			samples.insert(samples.end(), bytes, bytes + size);
		}, problems);
}


status_t
CheckOffset(const DriveInfo& drive, int32 offset, bool& consistent, bool& applied)
{
	consistent = applied = false;
	if (!ClaimDrive(drive.device))
		return B_BUSY;
	struct Claim {
		BString device;
		~Claim() { ReleaseDrive(device); }
	} claim{ drive.device };
	Disc disc;
	if (FindDisc(disc, drive.device) != B_OK)
		return B_ENTRY_NOT_FOUND;

	// ten seconds from the middle of the disc
	const Track& track = disc.info.tracks[disc.info.tracks.size() / 2];
	int32 frames = std::min((int32)750, track.frames);

	BPath folder;
	find_directory(B_USER_CACHE_DIRECTORY, &folder);
	folder.Append("CDMasher");
	create_directory(folder.Path(), 0755);
	BString file(folder.Path());
	file << "/offset-check.wav";

	std::vector<uint8> first, second, shifted;
	status_t status = ReadSection(disc, track, frames, 0, file, first);
	if (status == B_OK)
		status = ReadSection(disc, track, frames, offset, file, shifted);
	if (status == B_OK)
		status = ReadSection(disc, track, frames, 0, file, second);
	BEntry(file.String()).Remove();
	if (status != B_OK)
		return status;

	consistent = first == second;
	long bytes = offset * 4L;
	if (shifted.size() == first.size() && (size_t)labs(bytes) < first.size()) {
		size_t common = first.size() - labs(bytes);
		applied = bytes >= 0
			? memcmp(shifted.data(), first.data() + bytes, common) == 0
			: memcmp(shifted.data() - bytes, first.data(), common) == 0;
	}
	return B_OK;
}


struct LookUpRequest {
	DriveInfo	drive;
	BMessenger	target;
	uint32		what;
};


static int32
LookUpThread(void* data)
{
	LookUpRequest* request = static_cast<LookUpRequest*>(data);
	std::vector<OffsetEntry> matches;
	status_t status = LookUpOffsets(request->drive, matches);

	BMessage message(request->what);
	message.AddString("drive", request->drive.Name());
	message.AddInt32("status", status);
	bool oneAnswer = !matches.empty();
	for (const OffsetEntry& entry : matches) {
		oneAnswer = oneAnswer && entry.offset == matches[0].offset;
		message.AddString("name", entry.name);
		message.AddInt32("offset", entry.offset);
		message.AddInt32("submissions", entry.submissions);
		message.AddString("agreement", entry.agreement);
	}
	// only entries under this drive's own maker are applied without asking
	bool ownMaker = !matches.empty() && matches[0].name.IFindFirst(
		ListVendor(request->drive.vendor)) == 0;
	message.AddBool("apply", status == B_OK && oneAnswer && ownMaker);

	if (status == B_OK && oneAnswer && ownMaker) {
		bool consistent = false, applied = false;
		status_t check = CheckOffset(request->drive, matches[0].offset, consistent, applied);
		message.AddInt32("check", check);
		message.AddBool("consistent", consistent);
		message.AddBool("applied", applied);
	}
	request->target.SendMessage(&message);
	delete request;
	return 0;
}


void
StartOffsetLookup(const DriveInfo& drive, const BMessenger& target, uint32 what)
{
	LookUpRequest* request = new LookUpRequest{ drive, target, what };
	resume_thread(spawn_thread(LookUpThread, "offset lookup", B_NORMAL_PRIORITY, request));
}


LookupOutcome
DescribeLookup(const BMessage& reply)
{
	LookupOutcome outcome;
	outcome.drive = reply.GetString("drive", "");
	status_t status = reply.GetInt32("status", B_ERROR);
	if (status != B_OK) {
		outcome.text = status == B_BAD_DATA
			? B_TRANSLATE("The page didn't look like the drive list. Nothing changed.")
			: B_TRANSLATE("Couldn't fetch the list. Nothing changed.");
		return outcome;
	}
	if (!reply.GetBool("apply", false)) {
		const char* listed;
		for (int32 i = 0; reply.FindString("name", i, &listed) == B_OK; i++) {
			BString line;
			line.SetToFormat(B_TRANSLATE("%s: %+d (%d submissions, %s agree)"), listed,
				(int)reply.GetInt32("offset", i, 0), (int)reply.GetInt32("submissions", i, 0),
				reply.GetString("agreement", i, ""));
			outcome.candidates << "\n" << line;
		}
		outcome.text = outcome.candidates.IsEmpty()
			? B_TRANSLATE("This drive isn't in the list. Nothing changed.")
			: B_TRANSLATE("No single answer for this drive. Nothing changed.");
		return outcome;
	}

	outcome.apply = true;
	outcome.offset = reply.GetInt32("offset", 0, 0);
	outcome.source.SetToFormat(B_TRANSLATE("from AccurateRip's list (%d submissions, "
		"%s agree)"), (int)reply.GetInt32("submissions", 0, 0),
		reply.GetString("agreement", 0, ""));

	status_t check = reply.GetInt32("check", B_ERROR);
	if (check == B_BUSY)
		outcome.text = B_TRANSLATE("Applied. Drive check skipped: the drive is busy.");
	else if (check == B_ENTRY_NOT_FOUND)
		outcome.text = B_TRANSLATE("Applied. Drive check skipped: no audio CD in this drive.");
	else if (check != B_OK)
		outcome.text = B_TRANSLATE("Applied, but the drive check couldn't read the disc.");
	else if (!reply.GetBool("consistent", false))
		outcome.text = B_TRANSLATE("Applied. Warning: two reads of the same audio differed.");
	else if (!reply.GetBool("applied", false))
		outcome.text = B_TRANSLATE("Applied. Warning: the samples didn't move as expected.");
	else {
		outcome.text = B_TRANSLATE("Drive check passed. This doesn't prove the offset is "
			"right.");
	}
	return outcome;
}
