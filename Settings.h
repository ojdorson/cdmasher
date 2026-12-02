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
			Format				lossyFormat = FORMAT_MP3;	// the one on offer
			Format				losslessFormat = FORMAT_FLAC;
			int32				quality[FORMAT_COUNT] = {};	// lossy formats only
			bool				id3v1 = false;
			int32				mp3CoverEdge = 600;
			int32				losslessCoverEdge = 1200;
			bool				saveCover = false;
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
			int32				tagSync = 0;		// 0 ask, 1 update by itself, 2 never
			time_t				tagCheckedAt = 0;	// attributes edited after this are new
			int32				preferredSource = 0;	// a LookupSource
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
