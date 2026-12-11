#ifndef SETUP_H
#define SETUP_H


#include <Message.h>
#include <String.h>

#include <vector>


// A command line tool CD Masher runs, and the package that provides it.
struct Tool {
	const char*	command;
	const char*	package;
};


extern const Tool kTools[];
extern const int32 kToolCount;


bool IsInstalled(const char* command);

struct AttributeStatus {
	int32	missing = 0;
	int32	different = 0;	// defined with another name or type
	int32	current = 0;
	BString	missingNames;
	BString	differentNames;
};


// Brings CD Masher's own entries in a copy of the audio type's attribute list up
// to date, keeping every other entry. The status describes the list as it was.
AttributeStatus UpdateAttributeList(BMessage& info);
status_t CheckAttributes(AttributeStatus& status);
status_t RegisterAttributes();

#endif
