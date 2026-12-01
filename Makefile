NAME = CDMasher
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-CDMasher

SRCS = Album.cpp App.cpp CarefulReader.cpp CoverView.cpp CoverWindow.cpp CalibrationWindow.cpp Disc.cpp DriveInfo.cpp DriveOffsets.cpp Indexes.cpp Layout.cpp Reader.cpp LibraryWindow.cpp Lookup.cpp MainWindow.cpp ParanoiaDrive.cpp Process.cpp RipLog.cpp Tags.cpp \
	Ripper.cpp Settings.cpp Setup.cpp SetupWindow.cpp \
	cdparanoia/paranoia/paranoia.c cdparanoia/paranoia/overlap.c cdparanoia/paranoia/gap.c \
	cdparanoia/paranoia/isort.c cdparanoia/paranoia/p_block.c
RDEFS = CDMasher.rdef

LIBS = be tracker translation localestub columnlistview shared tag $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/interface \
	/boot/system/develop/headers/private/shared \
	/boot/system/develop/headers
LOCALES = en

WARNINGS = ALL
# for the unmodified cdparanoia sources: Haiku has no ENOMEDIUM
COMPILER_FLAGS = -DENOMEDIUM=ENODEV -include stdint.h

DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
