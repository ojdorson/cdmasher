#ifndef DRIVE_CALIBRATION_H
#define DRIVE_CALIBRATION_H


#include <String.h>
#include <SupportDefs.h>

#include <atomic>
#include <functional>
#include <vector>


struct SpeedStep {
	int32	speed = 0;			// requested, in times playback speed; 0 is the drive's own default
	double	achieved = 0;		// what it read at
	int32	stalls = 0;			// reads that took over half a second
	int32	failures = 0;
	bool	matches = true;		// gave the same audio as the reference read
	bool	clean() const { return stalls == 0 && failures == 0 && matches; }
};


struct CalibrationResult {
	bool					ok = false;
	BString					error;			// when it isn't ok
	int32					speed = 0;		// the speed to use; 0 leaves the drive's default
	double					spinUp = 0;		// ms for the first read after the disc was stopped
	bool					warmUp = false;	// that was slow enough that a warm-up read helps
	bool					cache = false;	// the drive answered a repeated read from memory
	bool					overread = false;	// it can read past the end of the disc
	std::vector<SpeedStep>	steps;
	BString					summary;		// for a person
};


// Reads from the disc in the drive (which must be an audio CD, in good condition) at a ladder
// of speeds and chooses the fastest that runs clean. Takes about a minute. The drive is left at
// its default speed. progress gets a line now and then; cancel stops it early.
status_t CalibrateDrive(const char* device, const std::function<void(const BString&)>& progress,
	const std::atomic<bool>& cancel, CalibrationResult& result);

// SET CD SPEED: a speed in times playback speed, or 0 for the drive's own default.
status_t SetReadSpeed(const char* device, int32 speed);


#endif
