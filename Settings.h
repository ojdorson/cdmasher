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
			// the speed a drive is set to before reading; 0 leaves its own default
			int32				SpeedFor(const BString& drive) const;
			void				SetSpeed(const BString& drive, int32 speed);
			// eject when a rip is done: each drive's own choice, on until it has one
			bool				EjectFor(const BString& drive) const;
			void				SetEject(const BString& drive, bool on);
			// a drive found to refuse "close the tray" (a laptop drive) is remembered
			bool				CanCloseTray(const BString& drive) const;
			void				SetCanCloseTray(const BString& drive, bool can);

			BString				ChosenRelease(const BString& discID) const;
			const BMessage&		ChosenReleases() const { return fReleases; }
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
			bool				useGenreList = true;	// genres from lookups come from the shared list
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
			// a track whose readings from several drives are being combined, kept so a restart
			// doesn't forget it
			BString				mergeDisc;
			std::vector<int32>	mergeTracks;		// track numbers
			BString				mergeOrigin;		// the drive that read it last
			int32				mergeDrives = 0;
			bool				ripWhenInserted = false;
			bool				warmUp = false;		// read ahead of a rip, to wake the drive
			bool				cueSheet = false;	// in each album folder
			bool				albumLog = false;	// likewise, a short rip log
			bool				checkAccurateRip = true;	// ask AccurateRip about each rip
			bool				checkCTDB = true;			// and the CUETools Database
			bool				recheckUnverified = true;	// look again, now and then, at tracks that never verified
			bool				repairCTDB = true;			// and mend damaged tracks with its recovery data
			bool				bothNames = true;	// attributes under both Audio: and Media: names
			bool				replayGain = true;	// ReplayGain tags in every file
			bool				extraTags = true;	// MusicBrainz IDs and label details in the files
			int32				preferredSource = 0;	// a LookupSource
			bool				useMusicBrainz = true;
			bool				useCDText = true;
			bool				useHaiku = true;	// the Haiku entry in the Source menu
			bool				useGnudb = false;
			BString				gnudbEmail;		// sent to gnudb, and nowhere else
			BMessage			driveOffsets;		// read offset in samples, per drive
			BMessage			offsetSources;		// where each came from
			BMessage			driveSpeed;			// read speed in times playback, by model name
			BMessage			driveCalibration;	// what the last calibration found, as text
			BMessage			driveEject;
			BMessage			driveNoClose;
			BMessage			monitorColors;		// the Rip monitor disc colour of a drive, by model
			BMessage			driveNames;			// a name the user gave a drive, by its model name
			BMessage			driveWarmUp;		// a drive that has no choice saved uses warmUp
			BRect				frame;

private:
			void				_LoadFile();
			// the settings every app of the suite shares: library folders and the Discogs token
			void				_AdoptSuite();
			void				_ShareWithSuite() const;

			BMessage			fReleases;
};


BString VolumeName(const BString& folder);


#endif
