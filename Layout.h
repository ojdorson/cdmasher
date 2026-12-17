#ifndef LAYOUT_H
#define LAYOUT_H


#include <Message.h>
#include <StringList.h>


// A Tracker window layout, copied from a folder the user arranged. Only album folders are
// ever given one: folders of audio files that belong together.

// B_ENTRY_NOT_FOUND means Tracker hasn't saved a layout on the folder yet.
status_t ReadLayout(const char* folder, BMessage& layout);
bool HasLayout(const char* folder);
bool HoldsAudio(const char* folder);
// Whether the folder is an album's: audio files that belong together, with no audio below.
bool IsAlbumFolder(const char* folder);
// The folder and every album folder below it.
void FindAudioFolders(const char* folder, BStringList& folders);
// Whether the layout shows any audio or media attribute as a column.
bool HasMusicColumns(const BMessage& layout);
// Does nothing and returns B_NOT_ALLOWED for a folder that isn't an album's.
status_t ApplyLayout(const char* folder, const BMessage& layout);


#endif
