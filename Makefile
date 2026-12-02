NAME = CDMasher
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-CDMasher

SRCS = Album.cpp App.cpp CarefulReader.cpp CoverView.cpp CoverWindow.cpp DrivePage.cpp Disc.cpp DriveInfo.cpp DriveOffsets.cpp Indexes.cpp Layout.cpp Reader.cpp LibraryWindow.cpp Lookup.cpp MainWindow.cpp ParanoiaDrive.cpp Process.cpp RipLog.cpp Sources.cpp Tags.cpp \
	QueryFile.cpp WrappedText.cpp TagCheck.cpp TagSync.cpp TagSyncWindow.cpp RipAnimation.cpp CueSheet.cpp Ripper.cpp Settings.cpp Setup.cpp PreferencesWindow.cpp
RDEFS = CDMasher.rdef

LIBS = be tracker translation localestub columnlistview shared tag cdio_paranoia cdio_cdda cdio $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/interface \
	/boot/system/develop/headers/private/shared \
	/boot/system/develop/headers/private/storage \
	/boot/system/develop/headers
LOCALES = en

WARNINGS = ALL
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine

# only for these objects: the engine also runs CFLAGS over the .rdef, which breaks it
$(addprefix $(OBJ_DIR)/, paranoia.o overlap.o gap.o isort.o p_block.o): CFLAGS += $(PARANOIA_FLAGS)
