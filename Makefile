NAME = CDMasher
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-CDMasher

SRCS = DriveReport.cpp SavedDisc.cpp Cleanup.cpp Update.cpp DiscAdvice.cpp LibraryCheck.cpp NameSearch.cpp DiscArt.cpp RipMonitor.cpp DriveLog.cpp DriveCalibration.cpp Album.cpp App.cpp Tray.cpp CarefulReader.cpp Recover.cpp Record.cpp RecordCheck.cpp UnverifiedTracks.cpp Substitute.cpp Loudness.cpp OffsetDetect.cpp Glitch.cpp CoverView.cpp CoverWindow.cpp DrivePage.cpp Disc.cpp DriveInfo.cpp DriveOffsets.cpp Indexes.cpp Layout.cpp CTDBRepair.cpp Scripting.cpp Reader.cpp LibraryWindow.cpp Lookup.cpp MainWindow.cpp ParanoiaDrive.cpp RipLog.cpp Sources.cpp Tags.cpp \
	QueryFile.cpp WrappedText.cpp RipAnimation.cpp CueSheet.cpp NamesPage.cpp Ripper.cpp Settings.cpp Setup.cpp SetupWindow.cpp PreferencesWindow.cpp
CORE = ../mediamise-core
SRCS += $(CORE)/tags/Process.cpp $(CORE)/tags/Payload.cpp $(CORE)/verify/AccurateRip.cpp $(CORE)/verify/CTDB.cpp \
	$(CORE)/suite/Suite.cpp $(CORE)/genres/Genres.cpp $(CORE)/genres/DefaultGenres.cpp \
	$(CORE)/ui/GenreEditor.cpp $(CORE)/ui/GuideView.cpp $(CORE)/ui/UserGuideWindow.cpp GenreChoice.cpp \
	$(CORE)/ui/BackupPrompt.cpp $(CORE)/ui/OfferApp.cpp $(CORE)/suite/Install.cpp
LOCAL_INCLUDE_PATHS = $(CORE)/tags $(CORE)/verify $(CORE)/suite $(CORE)/genres $(CORE)/ui
RDEFS = CDMasher.rdef

LIBS = be tracker translation localestub columnlistview shared tag cdio_paranoia cdio_cdda cdio $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/interface \
	/boot/system/develop/headers/private/shared \
	/boot/system/develop/headers/private/storage \
	/boot/system/develop/headers
LOCALES = en

WARNINGS = ALL
# -O2 rather than the engine's -O3 (smaller, as fast here), and no code or data that nothing uses.
# DEBUG comes after OPTIMIZER in the engine's flags, so it is the place for this.
DEBUG = -O2 -ffunction-sections -fdata-sections
LINKER_FLAGS = -Wl,--gc-sections
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
