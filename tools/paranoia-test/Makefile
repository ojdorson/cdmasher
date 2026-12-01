# Built on Haiku with plain make. Tests the app's careful reader and the
# cdparanoia sources it uses.
APP = ../..
PARANOIA = $(APP)/cdparanoia/paranoia
# Haiku has no ENOMEDIUM; the library and ParanoiaDrive.cpp must agree on a stand-in
COMMON = -DENOMEDIUM=ENODEV -include stdint.h
CXXFLAGS = -std=c++17 -O2 -Wall -Wno-multichar -Wno-write-strings -Wno-unused-variable \
	-I$(APP) -I/boot/system/develop/headers/private/storage $(COMMON)
OBJECTS = paranoia.o overlap.o gap.o isort.o p_block.o
SOURCES = Test.cpp $(APP)/ParanoiaDrive.cpp $(APP)/CarefulReader.cpp $(APP)/Reader.cpp \
	$(APP)/Disc.cpp $(APP)/Album.cpp

paranoia-test: $(OBJECTS) $(SOURCES) $(APP)/CarefulReader.h $(APP)/ParanoiaDrive.h
	g++ $(CXXFLAGS) -o $@ $(SOURCES) $(OBJECTS) -lbe -llocalestub

%.o: $(PARANOIA)/%.c
	gcc -O2 -w $(COMMON) -c $< -o $@

clean:
	rm -f paranoia-test $(OBJECTS)
