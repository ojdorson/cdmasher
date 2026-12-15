#include "Disc.h"

#include <Catalog.h>
#include <Directory.h>
#include <DiskDevice.h>
#include <DiskDeviceRoster.h>
#include <DiskDeviceVisitor.h>
#include <Partition.h>
#include <Drivers.h>
#include <scsi.h>
#include <Entry.h>
#include <Node.h>
#include <Path.h>
#include <Volume.h>
#include <VolumeRoster.h>
#include <fs_info.h>
#include <fs_volume.h>

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <stdlib.h>
#include <string.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Disc"


static uint32
RotateLeft(uint32 value, int bits)
{
	return (value << bits) | (value >> (32 - bits));
}


static void
SHA1(const BString& input, uint8 digest[20])
{
	std::vector<uint8> data(input.String(), input.String() + input.Length());
	uint64 bitLength = data.size() * 8;
	data.push_back(0x80);
	while (data.size() % 64 != 56)
		data.push_back(0);
	for (int i = 7; i >= 0; i--)
		data.push_back(bitLength >> (i * 8));

	uint32 h[5] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0 };
	for (size_t chunk = 0; chunk < data.size(); chunk += 64) {
		uint32 w[80];
		for (int i = 0; i < 16; i++) {
			const uint8* p = &data[chunk + i * 4];
			w[i] = (uint32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
		}
		for (int i = 16; i < 80; i++)
			w[i] = RotateLeft(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

		uint32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
		for (int i = 0; i < 80; i++) {
			uint32 f, k;
			if (i < 20) {
				f = (b & c) | (~b & d);
				k = 0x5a827999;
			} else if (i < 40) {
				f = b ^ c ^ d;
				k = 0x6ed9eba1;
			} else if (i < 60) {
				f = (b & c) | (b & d) | (c & d);
				k = 0x8f1bbcdc;
			} else {
				f = b ^ c ^ d;
				k = 0xca62c1d6;
			}
			uint32 next = RotateLeft(a, 5) + f + e + k + w[i];
			e = d;
			d = c;
			c = RotateLeft(b, 30);
			b = a;
			a = next;
		}
		h[0] += a;
		h[1] += b;
		h[2] += c;
		h[3] += d;
		h[4] += e;
	}
	for (int i = 0; i < 20; i++)
		digest[i] = h[i / 4] >> (24 - 8 * (i % 4));
}


static BString
Base64(const uint8* data, size_t length)
{
	// MusicBrainz swaps "+/=" for "._-"
	static const char* kTable
		= "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._";
	BString result;
	for (size_t i = 0; i < length; i += 3) {
		uint32 block = data[i] << 16;
		if (i + 1 < length)
			block |= data[i + 1] << 8;
		if (i + 2 < length)
			block |= data[i + 2];
		result.Append(kTable[block >> 18 & 63], 1);
		result.Append(kTable[block >> 12 & 63], 1);
		result.Append(i + 1 < length ? kTable[block >> 6 & 63] : '-', 1);
		result.Append(i + 2 < length ? kTable[block & 63] : '-', 1);
	}
	return result;
}


static status_t
ReadTOC(BNode& root, Disc& disc)
{
	uint8 toc[2048];
	ssize_t size = root.ReadAttr("CD:toc", B_RAW_TYPE, 0, toc, sizeof(toc));
	if (size < 12)
		return B_ENTRY_NOT_FOUND;

	int first = toc[2];
	int last = toc[3];
	uint32 offsets[100] = {};
	bool isData[100] = {};
	for (ssize_t i = 4; i + 8 <= size; i += 8) {
		int track = toc[i + 2];
		uint32 frame = (toc[i + 5] * 60 + toc[i + 6]) * 75 + toc[i + 7];
		if (track == 0xaa)
			offsets[0] = frame;
		else if (track >= 1 && track <= 99) {
			offsets[track] = frame;
			// the low half of this byte holds the control bits; 4 marks data
			isData[track] = (toc[i + 1] & 4) != 0;
		}
	}
	if (first < 1 || last > 99 || last < first || offsets[0] == 0)
		return B_BAD_DATA;

	// CDDB counts every track, data included, in whole seconds
	uint32 sum = 0;
	disc.cddbQuery = "";
	disc.cddbQuery << last - first + 1;
	for (int i = first; i <= last; i++) {
		for (uint32 seconds = offsets[i] / 75; seconds > 0; seconds /= 10)
			sum += seconds % 10;
		disc.cddbQuery << "+" << offsets[i];
	}
	disc.cddbID = (sum % 255) << 24 | (offsets[0] / 75 - offsets[first] / 75) << 8
		| (last - first + 1);
	disc.cddbQuery << "+" << offsets[0] / 75;

	// MusicBrainz leaves out the data session of an enhanced CD, which starts
	// 11400 frames after the audio ends
	const uint32 kSessionGap = 11400;
	while (last > first && isData[last] && offsets[last] > offsets[last - 1] + kSessionGap) {
		offsets[0] = offsets[last] - kSessionGap;
		offsets[last] = 0;
		last--;
	}

	BString hashed;
	hashed.SetToFormat("%02X%02X", first, last);
	for (int i = 0; i < 100; i++) {
		BString offset;
		offset.SetToFormat("%08" B_PRIX32, offsets[i]);
		hashed << offset;
	}
	uint8 digest[20];
	SHA1(hashed, digest);
	disc.id = Base64(digest, sizeof(digest));

	disc.firstTrack = first;
	disc.offsets.assign(offsets, offsets + 100);

	disc.toc = "";
	disc.toc << first << "+" << last << "+" << offsets[0];
	for (int i = first; i <= last; i++)
		disc.toc << "+" << offsets[i];
	return B_OK;
}


static BString
ReadString(BNode& node, const char* name, const char* fallback = NULL)
{
	BString value;
	if (node.ReadAttrString(name, &value) != B_OK && fallback != NULL)
		node.ReadAttrString(fallback, &value);
	return PlainPunctuation(value);
}


static void
ReadTracks(BDirectory& directory, Disc& disc)
{
	Album& album = disc.info;
	album = Album();
	BEntry entry;
	while (directory.GetNextEntry(&entry) == B_OK) {
		BPath path(&entry);
		BString name(path.Leaf());
		if (!name.IEndsWith(".wav"))
			continue;

		BNode node(&entry);
		Track track;
		track.path = path.Path();
		if (node.ReadAttr("Audio:Track", B_INT32_TYPE, 0, &track.number,
				sizeof(int32)) != sizeof(int32))
			track.number = atoi(name.String());
		track.title = ReadString(node, "Media:Title", "Audio:Title");
		if (track.title.IsEmpty())
			track.title.SetToFormat("Track %02" B_PRId32, track.number);
		track.artist = ReadString(node, "Audio:Artist");
		off_t size = 0;
		entry.GetSize(&size);
		track.frames = (size - 44) / 2352;
		if (node.ReadAttr("Media:Length", B_INT64_TYPE, 0, &track.length,
				sizeof(bigtime_t)) != sizeof(bigtime_t)) {
			track.length = (size - 44) * 1000000LL / (44100 * 4);
		}
		album.tracks.push_back(track);

		if (album.title.IsEmpty())
			album.title = ReadString(node, "Audio:Album");
		if (album.genre.IsEmpty())
			album.genre = ReadString(node, "Media:Genre", "Audio:Genre");
		int32 year;
		if (node.ReadAttr("Media:Year", B_INT32_TYPE, 0, &year, sizeof(year))
				== sizeof(year) && year > 0) {
			album.year = "";
			album.year << year;
		}
	}
	std::sort(album.tracks.begin(), album.tracks.end(),
		[](const Track& a, const Track& b) { return a.number < b.number; });

	if (!album.tracks.empty()) {
		album.artist = album.tracks[0].artist;
		for (const Track& track : album.tracks) {
			if (track.artist != album.artist) {
				album.artist = "Various Artists";
				album.compilation = true;
				break;
			}
		}
	}
}


// Nearly every disc has a short silent gap ahead of track 1. A longer one may
// hold a hidden track.
static void
AddHiddenTrack(Disc& disc)
{
	const int32 kShortestHidden = 5 * 75;
	std::vector<Track>& tracks = disc.info.tracks;
	if (disc.firstTrack != 1 || tracks.empty() || tracks.front().number != 1
		|| tracks.front().startFrame - 150 < kShortestHidden)
		return;

	Track hidden;
	hidden.number = 0;
	hidden.title = B_TRANSLATE("Hidden audio before track 1");
	hidden.artist = disc.info.artist;
	hidden.startFrame = 150;
	hidden.frames = tracks.front().startFrame - 150;
	hidden.length = hidden.frames * 1000000LL / 75;
	tracks.insert(tracks.begin(), hidden);
}


class AudioCDMounter : public BDiskDeviceVisitor {
public:
	virtual bool Visit(BDiskDevice* device)
	{
		return Visit(device, 0);
	}

	virtual bool Visit(BPartition* partition, int32)
	{
		const char* type = partition->ContentType();
		if (type == NULL || strcmp(type, "CDDA File System") != 0 || partition->IsMounted())
			return false;
		fMounted = partition->Mount() >= B_OK;
		return true;
	}

	bool	fMounted = false;
};


bool
MountAudioCD()
{
	BDiskDeviceRoster roster;
	BDiskDevice device;
	AudioCDMounter mounter;
	roster.VisitEachPartition(&mounter, &device);
	return mounter.fMounted;
}


std::vector<std::pair<BString, BString>>
MountedDiscs()
{
	std::vector<std::pair<BString, BString>> discs;
	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		fs_info info;
		if (fs_stat_dev(volume.Device(), &info) == B_OK && strcmp(info.fsh_name, "cdda") == 0)
			discs.push_back({ BString(info.device_name), BString(info.volume_name) });
	}
	return discs;
}


status_t
FindDisc(Disc& disc, const BString& device)
{
	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		fs_info info;
		if (fs_stat_dev(volume.Device(), &info) != B_OK || strcmp(info.fsh_name, "cdda") != 0)
			continue;
		if (!device.IsEmpty() && device != info.device_name)
			continue;

		BDirectory root;
		if (volume.GetRootDirectory(&root) != B_OK)
			continue;
		BPath path(&root, ".");
		disc.mountPoint = path.Path();
		status_t status = ReadTOC(root, disc);
		if (status != B_OK)
			return status;
		ReadTracks(root, disc);
		for (Track& track : disc.info.tracks) {
			if (track.number >= 1 && track.number < (int32)disc.offsets.size())
				track.startFrame = disc.offsets[track.number];
		}
		disc.device = info.device_name;
		AddHiddenTrack(disc);
		return disc.info.tracks.empty() ? B_ENTRY_NOT_FOUND : B_OK;
	}
	return B_ENTRY_NOT_FOUND;
}


bool
DriveHasNoMedium(const BString& device)
{
	int fd = open(device.String(), O_RDONLY);
	if (fd < 0)
		return false;
	uint8 sense[32] = { 0 };
	raw_device_command command;
	memset(&command, 0, sizeof(command));
	command.command_length = 6;
	command.flags = B_RAW_DEVICE_REPORT_RESIDUAL;
	command.sense_data = sense;
	command.sense_data_length = sizeof(sense);
	command.timeout = 10000000;
	const bool failed = ioctl(fd, B_RAW_DEVICE_COMMAND, &command, sizeof(command)) == 0
		&& command.scsi_status != 0;
	close(fd);
	// not ready (2), medium not present (0x3a)
	return failed && (sense[2] & 15) == 2 && sense[12] == 0x3a;
}


status_t
EjectDisc(const Disc& disc)
{
	// make sure the disc that was ripped is still the one in the drive
	Disc current;
	status_t status = FindDisc(current, disc.device);
	if (status != B_OK)
		return status;
	if (current.id != disc.id)
		return B_ENTRY_NOT_FOUND;

	fs_info info;
	if (fs_stat_dev(dev_for_path(current.mountPoint), &info) != 0)
		return errno;
	status = fs_unmount_volume(current.mountPoint, 0);
	if (status != B_OK)
		return status;

	int device = open(info.device_name, O_RDONLY);
	if (device < 0)
		return errno;
	status = ioctl(device, B_EJECT_DEVICE, NULL, 0) == 0 ? B_OK : (status_t)errno;
	close(device);
	return status;
}
