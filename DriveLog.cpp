#include "DriveLog.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>

#include <time.h>


void
LogDriveEvent(const char* kind, const std::vector<std::pair<BString, BString>>& fields)
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return;
	path.Append("CDMasher");
	create_directory(path.Path(), 0755);
	path.Append("drive-log.txt");

	BString line;
	time_t now = time(NULL);
	char stamp[32];
	strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%S", localtime(&now));
	line << stamp << "\t" << kind;
	for (const auto& field : fields) {
		BString value(field.second);
		value.ReplaceAll("\t", " ");
		value.ReplaceAll("\n", " ");
		line << "\t" << field.first << "=" << value;
	}
	line << "\n";

	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_OPEN_AT_END);
	if (file.InitCheck() == B_OK)
		file.Write(line.String(), line.Length());
}
