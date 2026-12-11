# Built on Haiku with plain make. Tests the app's careful reader and the
# libcdio-paranoia it reads through.
APP = ../..
CXXFLAGS = -std=c++17 -O2 -Wall -Wno-multichar -I$(APP) \
	-I/boot/system/develop/headers/private/storage
SOURCES = Test.cpp $(APP)/ParanoiaDrive.cpp $(APP)/CarefulReader.cpp $(APP)/Reader.cpp \
	$(APP)/Disc.cpp $(APP)/Album.cpp

paranoia-test: $(SOURCES) $(APP)/CarefulReader.h $(APP)/ParanoiaDrive.h
	g++ $(CXXFLAGS) -o $@ $(SOURCES) -lbe -llocalestub -lcdio_paranoia -lcdio_cdda -lcdio

clean:
	rm -f paranoia-test
