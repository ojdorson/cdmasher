#include "CarefulReader.h"

#include <File.h>
#include <device/scsi.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>

#include "DriveCalibration.h"
#include "Reader.h"

#include <cdio/paranoia/paranoia.h>


static const int kParanoiaRetries = 20;
static const long kMargin = 2;				// spare sectors, room to move the result
static const long kAnchorSectors = 4;
static const int kAnchorAgree = 3;
static const int kAnchorReads = 12;
static const long kLargestShift = 600;		// samples
static const long kAwaySectors = 27;
static const long kCompareSectors = 27;
static const size_t kMostDisputed = 8;		// enough to know a track is in doubt


class DriveAudio : public AudioSource {
public:
	DriveAudio(int device, const BString& path)
		:
		fDevice(device),
		fPath(path),
		fLast(0)
	{
	}

	bool Slowed() const
	{
		return fSlowed;
	}

	bool GaveUpSlow() const
	{
		return fSlowFailures >= kGiveUpSlow;
	}

	virtual long Read(int16* buffer, long sector, long count)
	{
		bigtime_t start = system_time();
		bool read = ReadFrames(fDevice, sector + 150, count,
			reinterpret_cast<uint8*>(buffer));
		int error = errno;
		fLast = (system_time() - start) / 1000;
		// a damaged spot is read more cleanly slowly: from the first trouble on, for this track
		if ((!read || fLast > kSlowRead) && !fSlowed) {
			fSlowed = true;
			SetReadSpeed(fPath.String(), kSlowSpeed);
		}
		if (read) {
			fFailures = 0;
			return count;
		}
		// a drive that takes seconds to give up on each bad sector makes careful reading
		// hopeless: paranoia asks again and again
		if (fLast > 3000 && ++fSlowFailures >= kGiveUpSlow) {
			errno = ENODEV;
			return -1;
		}
		// a drive that fails read after read has gone: paranoia would go on retrying for ever
		errno = error == B_DEV_NO_MEDIA || error == B_DEV_MEDIA_CHANGED
			|| ++fFailures >= kGiveUpAfter ? ENODEV : EIO;
		return -1;
	}

	virtual int LastMilliseconds() const
	{
		return fLast;
	}

private:
	static const int kGiveUpAfter = 25;		// failed reads in a row
	static const int kSlowRead = 1500;		// ms
	static const int kGiveUpSlow = 6;		// failed reads that each took over 3 s
	static const int kSlowSpeed = 4;

	int		fDevice;
	BString	fPath;
	bool	fSlowed = false;
	int		fLast;
	int		fFailures = 0;
	int		fSlowFailures = 0;
};


// nothing new for this long is worth saying
static const bigtime_t kDifficultAfter = 5000000;

// paranoia's callback carries no pointer of its own
static thread_local CarefulResult* sResult;
static thread_local const CarefulProgress* sProgress;
static thread_local float sShare;
static thread_local bigtime_t sLastSector;


static void
Watch(long position, paranoia_cb_mode_t what)
{
	// paranoia calls often while it struggles with one place
	if (what == PARANOIA_CB_SKIP || what == PARANOIA_CB_READERR
		|| system_time() - sLastSector > kDifficultAfter)
		(*sProgress)(sShare, CAREFUL_DIFFICULT);
	if (what == PARANOIA_CB_SKIP)
		sResult->skipped.insert(position / kSectorValues);
	else if (what == PARANOIA_CB_READERR)
		sResult->readErrors++;
}


// What several separate reads agree is at this position. Each begins a different
// number of sectors early, after a read elsewhere, so they aren't one request
// repeated.
static bool
FindAnchor(AudioSource& source, const AudioLayout& layout, long sector,
	std::vector<int16>& anchor, const std::atomic<bool>& cancel)
{
	const long start = layout.trackStarts.front();
	const long span = std::max(1L, layout.end - start - kAwaySectors);
	std::vector<int16> away(kAwaySectors * kSectorValues);
	std::vector<std::pair<std::vector<int16>, int>> seen;

	for (int attempt = 0; attempt < kAnchorReads && !cancel; attempt++) {
		source.Read(away.data(), start + (sector - start + span / 2) % span,
			std::min(kAwaySectors, layout.end - start));
		long early = std::min((long)(attempt % 4), sector - start);
		long count = early + kAnchorSectors;
		std::vector<int16> data(count * kSectorValues);
		if (source.Read(data.data(), sector - early, count) != count)
			continue;
		std::vector<int16> part(data.begin() + early * kSectorValues, data.end());
		size_t i = 0;
		while (i < seen.size() && seen[i].first != part)
			i++;
		if (i == seen.size())
			seen.push_back({ part, 0 });
		seen[i].second++;

		// enough agreement, and clearly more than for anything else
		int best = 0, second = 0;
		size_t winner = 0;
		for (size_t k = 0; k < seen.size(); k++) {
			if (seen[k].second > best) {
				second = best;
				best = seen[k].second;
				winner = k;
			} else
				second = std::max(second, seen[k].second);
		}
		if (best >= kAnchorAgree && best >= second + 2) {
			anchor = seen[winner].first;
			return true;
		}
	}
	return false;
}


// Silence and steady tones match in more than one place, so they say nothing
// about position.
static bool
IsDistinctive(const std::vector<int16>& audio, long index)
{
	const long length = kAnchorSectors * kSectorValues;
	for (long samples = 1; samples <= kLargestShift; samples++) {
		long other = index + samples * 2;
		if (other + length > (long)audio.size())
			other = index - samples * 2;
		if (other >= 0 && memcmp(&audio[index], &audio[other], length * 2) == 0)
			return false;
	}
	return true;
}


// How far, in samples, the audio must move to match the anchor at index.
static bool
AnchorShift(const std::vector<int16>& audio, long index, const std::vector<int16>& anchor,
	long& shift)
{
	for (long distance = 0; distance <= kLargestShift; distance++) {
		for (long samples : { distance, -distance }) {
			long at = index + samples * 2;
			if (at < 0 || at + (long)anchor.size() > (long)audio.size())
				continue;
			if (std::equal(anchor.begin(), anchor.end(), audio.begin() + at)) {
				shift = samples;
				return true;
			}
		}
	}
	return false;
}


// audio starts "before" sectors ahead of the sector "first". Finds how far it is
// off at both ends, which must agree.
static bool
ConfirmPosition(AudioSource& source, const AudioLayout& layout, long first, long count,
	long before, const std::vector<int16>& audio, const std::atomic<bool>& cancel,
	long& shift)
{
	if (count < kAnchorSectors)
		return false;
	const long last = count - kAnchorSectors;
	auto index = [&](long sector) { return (before + sector) * kSectorValues; };

	// the distinctive places nearest the start and the end
	long head = -1, tail = -1;
	for (long at = 0; at <= last && head < 0; at += kAnchorSectors) {
		if (IsDistinctive(audio, index(at)))
			head = at;
	}
	for (long at = last; at >= 0 && head >= 0 && tail < 0; at -= kAnchorSectors) {
		if (IsDistinctive(audio, index(at)))
			tail = at;
	}

	std::vector<int16> anchor;
	if (head < 0) {
		// nothing to measure by; the audio must at least match where it is
		shift = 0;
		return FindAnchor(source, layout, first, anchor, cancel)
			&& std::equal(anchor.begin(), anchor.end(), audio.begin() + index(0));
	}
	long headShift, tailShift;
	if (!FindAnchor(source, layout, first + head, anchor, cancel)
		|| !AnchorShift(audio, index(head), anchor, headShift)
		|| !FindAnchor(source, layout, first + tail, anchor, cancel)
		|| !AnchorShift(audio, index(tail), anchor, tailShift))
		return false;
	shift = headShift;
	return headShift == tailShift;
}


// Reads the whole track again without paranoia. Where that differs, several
// more reads decide whether the audio stands.
static void
Compare(AudioSource& source, const AudioLayout& layout, long first, long count,
	const std::vector<int16>& audio, const std::atomic<bool>& cancel,
	const std::function<void(float, CarefulStage)>& progress, CarefulResult& result)
{
	std::vector<int16> again(kCompareSectors * kSectorValues);
	std::vector<int16> agreed;
	for (long done = 0; done < count && !cancel; done += kCompareSectors) {
		long step = std::min(kCompareSectors, count - done);
		bool read = source.Read(again.data(), first + done, step) == step;
		for (long at = done; at < done + step && !cancel; at += kAnchorSectors) {
			long length = std::min(kAnchorSectors, done + step - at);
			if (read && std::equal(audio.begin() + at * kSectorValues,
					audio.begin() + (at + length) * kSectorValues,
					again.begin() + (at - done) * kSectorValues))
				continue;
			long block = std::max(0L, std::min(at, count - kAnchorSectors));
			progress((float)done / count, CAREFUL_REREADING);
			if (!FindAnchor(source, layout, first + block, agreed, cancel)
				|| !std::equal(agreed.begin(), agreed.end(),
					audio.begin() + block * kSectorValues)) {
				result.disputed.insert(block);
				if (result.disputed.size() >= kMostDisputed)
					return;
			}
		}
		progress((float)(done + step) / count, CAREFUL_COMPARING);
	}
}


status_t
CarefulReadSectors(AudioSource& source, const AudioLayout& layout, long first, long count,
	std::vector<int16>& audio, const std::atomic<bool>& cancel,
	const CarefulProgress& progress, CarefulResult& result)
{
	result = CarefulResult();
	sResult = &result;
	sProgress = &progress;
	sShare = 0;
	sLastSector = system_time();
	const long before = std::min(kMargin, first - layout.trackStarts.front());
	const long after = std::min(kMargin, layout.end - first - count);
	if (count <= 0 || before < 0 || after < 0)
		return B_BAD_VALUE;
	const long wanted = before + count + after;

	cdrom_drive_t* drive = OpenParanoiaDrive(source, layout, cancel);
	if (drive == NULL)
		return B_ERROR;
	cdrom_paranoia_t* paranoia = paranoia_init(drive);
	// "never skip" would retry a bad sector for ever; skips are reported instead
	paranoia_modeset(paranoia, PARANOIA_MODE_FULL ^ PARANOIA_MODE_NEVERSKIP);
	paranoia_seek(paranoia, first - before, SEEK_SET);
	std::vector<int16> all;
	all.reserve(wanted * kSectorValues);
	for (long done = 0; done < wanted && !cancel; done++) {
		int16* sector = paranoia_read_limited(paranoia, Watch, kParanoiaRetries);
		if (sector == NULL)
			break;
		all.insert(all.end(), sector, sector + kSectorValues);
		sShare = kParanoiaShare * (done + 1) / wanted;
		sLastSector = system_time();
		progress(sShare, CAREFUL_READING);
	}
	paranoia_free(paranoia);
	CloseParanoiaDrive(drive);

	if (cancel)
		return B_CANCELED;
	if ((long)all.size() != wanted * kSectorValues)
		return B_IO_ERROR;

	long shift = 0;
	long start = before * kSectorValues;
	progress(kParanoiaShare, CAREFUL_POSITION);
	result.positionConfirmed = ConfirmPosition(source, layout, first, count, before, all,
		cancel, shift);
	if (cancel)
		return B_CANCELED;
	if (result.positionConfirmed) {
		long moved = start + shift * 2;
		if (moved >= 0 && moved + count * kSectorValues <= (long)all.size()) {
			start = moved;
			result.shift = shift;
		} else
			result.positionConfirmed = false;
	}
	audio.assign(all.begin() + start, all.begin() + start + count * kSectorValues);
	// a track already in doubt isn't worth the time
	if (result.Certain() && count >= kAnchorSectors) {
		progress(kParanoiaShare, CAREFUL_COMPARING);
		Compare(source, layout, first, count, audio, cancel,
			[&](float part, CarefulStage stage) {
				progress(kParanoiaShare + (1 - kParanoiaShare) * part, stage);
			}, result);
	}
	return cancel ? B_CANCELED : B_OK;
}


status_t
ReadTrackCareful(const BString& devicePath, int32 startFrame, int32 frameCount, int32 offset,
	int32 firstFrame, int32 endFrame, const BString& targetPath,
	const std::atomic<bool>& cancel, const CarefulProgress& progress,
	const std::function<void(const void*, size_t)>& receive, CarefulResult& result, int32 normalSpeed)
{
	if (devicePath.IsEmpty() || startFrame <= 0 || frameCount <= 0 || endFrame <= firstFrame)
		return B_BAD_VALUE;

	// the corrected track starts "skip" bytes into the frame at "from"
	const int64 bytes = (int64)offset * 4;
	int64 wholeFrames = bytes / kCDFrameSize;
	int64 skip = bytes % kCDFrameSize;
	if (skip < 0) {
		skip += kCDFrameSize;
		wholeFrames--;
	}
	const int32 from = startFrame + wholeFrames;
	const int32 needed = frameCount + (skip > 0 ? 1 : 0);
	// what lies outside the disc's audio stays silent
	const int32 low = std::max(from, firstFrame);
	const int32 high = std::min(from + needed, endFrame);
	if (high <= low)
		return B_BAD_VALUE;

	int device = open(devicePath.String(), O_RDONLY | O_CLOEXEC);
	if (device < 0)
		return errno;
	DriveAudio source(device, devicePath);
	AudioLayout layout;
	layout.trackStarts = { firstFrame - 150 };
	layout.end = endFrame - 150;
	std::vector<int16> audio;
	status_t status = CarefulReadSectors(source, layout, low - 150, high - low, audio, cancel,
		progress, result);
	if (source.Slowed())
		SetReadSpeed(devicePath.String(), normalSpeed);
	close(device);
	if (source.GaveUpSlow())
		return B_TIMED_OUT;
	if (status != B_OK)
		return status;

	// count skipped sectors from the start of the track
	std::set<long> skipped;
	for (long sector : result.skipped)
		skipped.insert(std::max(0L, sector - (startFrame - 150)));
	result.skipped = skipped;
	std::set<long> disputed;
	for (long sector : result.disputed)
		disputed.insert(std::max(0L, sector + low - startFrame));
	result.disputed = disputed;

	std::vector<uint8> data((size_t)needed * kCDFrameSize, 0);
	memcpy(&data[(size_t)(low - from) * kCDFrameSize], audio.data(), audio.size() * 2);
	const size_t trackSize = (size_t)frameCount * kCDFrameSize;
	uint8 header[44];
	WaveHeader(header, trackSize);
	BFile target(targetPath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (target.InitCheck() != B_OK)
		return target.InitCheck();
	if (target.Write(header, sizeof(header)) != (ssize_t)sizeof(header)
		|| target.Write(&data[skip], trackSize) != (ssize_t)trackSize)
		return B_DEVICE_FULL;
	receive(&data[skip], trackSize);
	return B_OK;
}
