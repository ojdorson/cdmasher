#ifndef SETTINGS_H
#define SETTINGS_H


#include <Message.h>
#include <Rect.h>
#include <StringList.h>

#include "Ripper.h"


struct FormatSettings {
	bool	enabled = false;
	BString	folder;
	BString	volume;		// name of the volume the folder was chosen on
};


class Settings {
public:
								Settings();

			void				Load();
			void				Save() const;
			// the drive's own choice, or the general one while it has none
			bool				WarmUpFor(const BString& drive) const;
			void				SetWarmUp(const BString& drive, bool on);

			BString				ChosenRelease(const BString& discID) const;
			void				SetChosenRelease(const BString& discID,
									const BString& releaseID);

			FormatSettings		formats[FORMAT_COUNT];
			NamePatterns		names;
			Format				lossyFormat = FORMAT_MP3;	// the one on offer
			Format				losslessFormat = FORMAT_FLAC;
			int32				quality[FORMAT_COUNT] = {};	// lossy formats only
			bool				id3v1 = false;
			int32				mp3CoverEdge = 600;
			int32				losslessCoverEdge = 1200;
			bool				saveCover = false;
			BString				coverName = "cover";	// the saved original's name
			int32				coverQuality = 95;		// JPEG, percent
			int32				coverMaxKB = 0;			// 0 for no limit
			bool				useCAA = true;			// where covers are looked for
			bool				useITunes = true;
			bool				useDeezer = true;
			bool				useDiscogs = true;		// needs the token below
			bool				useFolderCover = true;	// a picture already in the album folder
			bool				checkUpdates = true;	// ask GitHub about newer versions
			int64				lastUpdateCheck = 0;
			BString				notifiedUpdate;			// the release already announced
			bool				useDiscogsInfo = true;	// album details; covers use useDiscogs
			BString				discogsToken;
			int32				preferredCover = 0;		// 0 CAA, 1 iTunes, 2 Deezer, 3 Discogs
			BMessage			columns;
			BStringList			skippedDrives;
			bool				setupShown = false;
			BMessage			layout;			// Tracker layout for album folders
			BString				layoutSource;	// folder it was copied from
			bool				applyLayout = true;
			bool				ejectWhenDone = true;
			bool				carefulRead = false;
			bool				ripWhenInserted = false;
			bool				warmUp = false;		// read ahead of a rip, to wake the drive
			bool				cueSheet = false;	// in each album folder
			bool				albumLog = false;	// likewise, a short rip log
			bool				checkAccurateRip = true;	// ask AccurateRip about each rip
			bool				checkCTDB = true;			// and the CUETools Database
			bool				repairCTDB = true;			// and mend damaged tracks with its recovery data
			bool				bothNames = true;	// attributes under both Audio: and Media: names
			bool				extraTags = true;	// MusicBrainz IDs and label details in the files
			int32				preferredSource = 0;	// a LookupSource
			bool				useMusicBrainz = true;
			bool				useCDText = true;
			bool				useHaiku = true;	// the Haiku entry in the Source menu
			bool				useGnudb = false;
			BString				gnudbEmail;		// sent to gnudb, and nowhere else
			BMessage			driveOffsets;		// read offset in samples, per drive
			BMessage			offsetSources;		// where each came from
			BMessage			driveWarmUp;		// a drive that has no choice saved uses warmUp
			BRect				frame;

private:
			BMessage			fReleases;
};


BString VolumeName(const BString& folder);


#endif
