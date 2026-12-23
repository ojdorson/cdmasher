#include "Record.h"
#include "Process.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>

#include <string.h>

#include <algorithm>


static const char kMagic[8] = { 'C', 'D', 'M', 'R', 'E', 'C', '0', '1' };
static const int32 kSector = 2352;
static const uint32 kMostDoubt = 20000;


BString
RecordFolder()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	path.Append("CDMasher/unverified");
	return BString(path.Path());
}


static BString
RecordPath(const BString& discID, int32 trackNumber)
{
	BString name(discID);
	name.ReplaceAll("/", "_");
	BString path(RecordFolder());
	path << "/" << name << "/t" << trackNumber << ".rec";
	return path;
}


bool
SaveRecord(const TrackRecord& record)
{
	// a record with no sectors says only that the track didn't verify, and which drives tried
	if (record.discID.IsEmpty() || (record.state.sectors != 0 && !record.state.Valid()))
		return false;
	const BString path = RecordPath(record.discID, record.trackNumber);
	BPath parent(path.String());
	parent.GetParent(&parent);
	create_directory(parent.Path(), 0755);
	// written beside the others and moved into place, so a crash or a full disk half way
	// through leaves the record as it was: the readings can take hours to gather again
	BString name(record.discID);
	name.ReplaceAll("/", "_");
	BString temporary(RecordFolder());
	temporary << "/." << name << "-t" << record.trackNumber << ".tmp";
	BFile file(temporary.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() != B_OK)
		return false;
	bool ok = true;
	auto put = [&](const void* data, size_t size) {
		ok = ok && file.Write(data, size) == (ssize_t)size;
	};
	auto putNumber = [&](int64 value) {
		put(&value, sizeof(value));
	};
	auto putText = [&](const BString& text) {
		uint32 length = text.Length();
		put(&length, sizeof(length));
		put(text.String(), length);
	};
	put(kMagic, 8);
	putText(record.discID);
	putText(record.album);
	putText(record.title);
	putNumber(record.trackNumber);
	putNumber(record.firstTrack);
	putNumber((record.firstOnDisc ? 1 : 0) | (record.lastOnDisc ? 2 : 0));
	putNumber(record.copy);
	putNumber(record.created);
	putNumber(record.updated);
	putNumber(record.checked);
	putNumber(record.toc.size());
	for (uint32 offset : record.toc)
		putNumber(offset);
	putNumber(record.drives.size());
	for (const BString& drive : record.drives)
		putText(drive);
	putNumber(record.files.size());
	for (const auto& entry : record.files) {
		putText(entry.first);
		putText(entry.second);
	}
	const SectorSigs& state = record.state;
	putNumber(state.sectors);
	put(state.votes.data(), state.sectors);
	put(state.crc.data(), (size_t)state.sectors * 4);
	put(state.v1.data(), (size_t)state.sectors * 4);
	put(state.v2.data(), (size_t)state.sectors * 4);
	putNumber(state.doubt.size());
	for (const auto& entry : state.doubt) {
		putNumber(entry.first);
		putNumber(entry.second.size());
		for (const Candidate& candidate : entry.second) {
			putNumber(candidate.count);
			put(candidate.data.data(), kSector);
		}
	}
	// after everything else, so records written before it was kept still load
	putText(record.audibility);
	file.Unset();
	if (ok)
		SyncFile(temporary.String());
	if (!ok || BEntry(temporary.String()).Rename(path.String(), true) != B_OK) {
		BEntry(temporary.String()).Remove();
		return false;
	}
	return true;
}


static bool LoadRecordFile(const BString& path, TrackRecord& record);


bool
LoadRecord(const BString& discID, int32 trackNumber, TrackRecord& record)
{
	return LoadRecordFile(RecordPath(discID, trackNumber), record);
}


static bool
LoadRecordFile(const BString& path, TrackRecord& record)
{
	BFile file(path.String(), B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return false;
	bool ok = true;
	auto get = [&](void* data, size_t size) {
		ok = ok && file.Read(data, size) == (ssize_t)size;
	};
	auto getNumber = [&]() {
		int64 value = 0;
		get(&value, sizeof(value));
		return value;
	};
	auto getText = [&]() {
		uint32 length = 0;
		get(&length, sizeof(length));
		BString text;
		if (!ok || length > (1u << 20))
			return ok = false, text;
		char* buffer = text.LockBuffer(length);
		get(buffer, length);
		text.UnlockBuffer(length);
		return text;
	};
	char magic[8];
	get(magic, 8);
	if (!ok || memcmp(magic, kMagic, 8) != 0)
		return false;
	TrackRecord loaded;
	loaded.discID = getText();
	loaded.album = getText();
	loaded.title = getText();
	loaded.trackNumber = getNumber();
	loaded.firstTrack = getNumber();
	const int64 flags = getNumber();
	loaded.firstOnDisc = (flags & 1) != 0;
	loaded.lastOnDisc = (flags & 2) != 0;
	loaded.copy = getNumber();
	loaded.created = getNumber();
	loaded.updated = getNumber();
	loaded.checked = getNumber();
	int64 count = getNumber();
	if (!ok || count < 0 || count > 200)
		return false;
	for (int64 i = 0; i < count; i++)
		loaded.toc.push_back((uint32)getNumber());
	count = getNumber();
	if (!ok || count < 0 || count > 100)
		return false;
	for (int64 i = 0; i < count; i++)
		loaded.drives.push_back(getText());
	count = getNumber();
	if (!ok || count < 0 || count > 20)
		return false;
	for (int64 i = 0; i < count; i++) {
		BString format = getText();
		BString path = getText();
		loaded.files.push_back({ format, path });
	}
	SectorSigs& state = loaded.state;
	state.sectors = getNumber();
	if (!ok || state.sectors < 0 || state.sectors > 1000000)
		return false;
	state.votes.resize(state.sectors);
	state.crc.resize(state.sectors);
	state.v1.resize(state.sectors);
	state.v2.resize(state.sectors);
	get(state.votes.data(), state.sectors);
	get(state.crc.data(), (size_t)state.sectors * 4);
	get(state.v1.data(), (size_t)state.sectors * 4);
	get(state.v2.data(), (size_t)state.sectors * 4);
	count = getNumber();
	if (!ok || count < 0 || count > (int64)kMostDoubt)
		return false;
	for (int64 i = 0; i < count; i++) {
		const int32 sector = getNumber();
		const int64 candidates = getNumber();
		if (!ok || sector < 0 || sector >= state.sectors || candidates < 0 || candidates > 64)
			return false;
		std::vector<Candidate> list(candidates);
		for (Candidate& candidate : list) {
			candidate.count = getNumber();
			candidate.data.resize(kSector);
			get(candidate.data.data(), kSector);
		}
		state.doubt[sector] = list;
	}
	if (!ok)
		return false;
	uint32 length = 0;
	if (file.Read(&length, sizeof(length)) == (ssize_t)sizeof(length) && length <= 4096) {
		char* buffer = loaded.audibility.LockBuffer(length);
		const ssize_t got = buffer != NULL ? file.Read(buffer, length) : -1;
		loaded.audibility.UnlockBuffer(got == (ssize_t)length ? length : 0);
	}
	record = loaded;
	return true;
}


void
RemoveRecord(const BString& discID, int32 trackNumber)
{
	const BString path = RecordPath(discID, trackNumber);
	BEntry(path.String()).Remove();
	// the disc's folder goes with its last record
	BPath parent(path.String());
	parent.GetParent(&parent);
	BEntry(parent.Path()).Remove();
}


bool
PoolFromRecord(const TrackRecord& record, const std::vector<uint8>& audio, AlignedPool& pool)
{
	const SectorSigs& state = record.state;
	if (!state.Valid() || audio.size() != (size_t)state.sectors * kSector)
		return false;
	pool = AlignedPool();
	pool.blocks = state.sectors;
	pool.have.assign(state.sectors, 0);
	pool.data = audio;
	pool.votes = state.votes;
	for (int32 b = 0; b < state.sectors; b++)
		pool.have[b] = state.votes[b] > 0;
	pool.many = state.doubt;
	for (const auto& entry : state.doubt)
		pool.have[entry.first] = 1;
	return true;
}


std::vector<uint32>
TrimToc(const std::vector<uint32>& offsets, int32 firstTrack)
{
	std::vector<uint32> trimmed;
	if (offsets.empty() || firstTrack < 1 || firstTrack >= (int32)offsets.size())
		return trimmed;
	trimmed.push_back(offsets[0]);
	for (size_t i = firstTrack; i < offsets.size() && offsets[i] != 0; i++)
		trimmed.push_back(offsets[i]);
	return trimmed;
}


std::vector<uint32>
FullOffsets(const TrackRecord& record)
{
	std::vector<uint32> offsets(100, 0);
	if (record.toc.empty() || record.firstTrack < 1)
		return offsets;
	offsets[0] = record.toc[0];
	for (size_t i = 1; i < record.toc.size() && record.firstTrack + (int32)i - 1 < 100; i++)
		offsets[record.firstTrack + i - 1] = record.toc[i];
	return offsets;
}


uint32
CddbIdOf(const std::vector<uint32>& offsets, int32 firstTrack, int32 lastTrack)
{
	uint32 sum = 0;
	for (int32 i = firstTrack; i <= lastTrack; i++) {
		for (uint32 seconds = offsets[i] / 75; seconds > 0; seconds /= 10)
			sum += seconds % 10;
	}
	return (sum % 255) << 24 | (offsets[0] / 75 - offsets[firstTrack] / 75) << 8
		| (lastTrack - firstTrack + 1);
}


std::vector<TrackRecord>
AllRecords()
{
	std::vector<TrackRecord> records;
	BDirectory folder(RecordFolder().String());
	BEntry disc;
	while (folder.GetNextEntry(&disc) == B_OK) {
		BDirectory inside(&disc);
		BEntry file;
		while (inside.GetNextEntry(&file) == B_OK) {
			BPath path;
			file.GetPath(&path);
			TrackRecord record;
			if (LoadRecordFile(path.Path(), record))
				records.push_back(record);
		}
	}
	std::sort(records.begin(), records.end(), [](const TrackRecord& a, const TrackRecord& b) {
		return a.updated > b.updated;
	});
	return records;
}


int64
RecordBytes(const TrackRecord& record)
{
	BEntry entry(RecordPath(record.discID, record.trackNumber).String());
	off_t size = 0;
	entry.GetSize(&size);
	return size;
}


void
RemoveDiscRecords(const BString& discID)
{
	BString name(discID);
	name.ReplaceAll("/", "_");
	BString path(RecordFolder());
	path << "/" << name;
	BDirectory folder(path.String());
	BEntry file;
	while (folder.GetNextEntry(&file) == B_OK)
		file.Remove();
	BEntry(path.String()).Remove();
}
