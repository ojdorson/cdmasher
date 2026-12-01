NAME = CDMasher
TYPE = APP
APP_MIME_SIG = application/x-vnd.OJDorson-CDMasher

SRCS = Album.cpp App.cpp CarefulReader.cpp CoverView.cpp CoverWindow.cpp CalibrationWindow.cpp Disc.cpp DriveInfo.cpp DriveOffsets.cpp Indexes.cpp Layout.cpp Reader.cpp LibraryWindow.cpp Lookup.cpp MainWindow.cpp ParanoiaDrive.cpp Process.cpp RipLog.cpp Sources.cpp Tags.cpp \
	RipAnimation.cpp Ripper.cpp Settings.cpp Setup.cpp PreferencesWindow.cpp \
	cdparanoia/paranoia/paranoia.c cdparanoia/paranoia/overlap.c cdparanoia/paranoia/gap.c \
	cdparanoia/paranoia/isort.c cdparanoia/paranoia/p_block.c
RDEFS = CDMasher.rdef

LIBS = be tracker translation localestub columnlistview shared tag $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/private/interface \
	/boot/system/develop/headers/private/shared \
	/boot/system/develop/headers/private/storage \
	/boot/system/develop/headers
LOCALES = en

WARNINGS = ALL
# for the code that includes cdparanoia's header: Haiku has no ENOMEDIUM
PARANOIA_FLAGS = -DENOMEDIUM=ENODEV -include stdint.h
CXXFLAGS = $(PARANOIA_FLAGS)

DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine

# only for these objects: the engine also runs CFLAGS over the .rdef, which breaks it
$(addprefix $(OBJ_DIR)/, paranoia.o overlap.o gap.o isort.o p_block.o): CFLAGS += $(PARANOIA_FLAGS)
