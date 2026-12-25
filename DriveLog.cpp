#include "DriveLog.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>

#include <stdio.h>
#include <stdlib.h>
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


static BString
ReadDriveLog()
{
	BString text;
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return text;
	path.Append("CDMasher/drive-log.txt");
	BFile file(path.Path(), B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size <= 0)
		return text;
	char* buffer = text.LockBuffer(size);
	const ssize_t got = file.Read(buffer, size);
	text.UnlockBuffer(got > 0 ? got : 0);
	return text;
}


void
DriveHistory(const BString& discID, const BString& driveModel, time_t since, bool& careful,
	bool& recovered)
{
	ParseDriveHistory(ReadDriveLog(), discID, driveModel, since, careful, recovered);
}


void
ParseDriveHistory(const BString& text, const BString& discID, const BString& driveModel,
	time_t since, bool& careful, bool& recovered)
{
	careful = false;
	recovered = false;
	const BString wantDisc = BString("\tdisc=") << discID;
	int32 start = 0;
	while (start < text.Length()) {
		int32 end = text.FindFirst('\n', start);
		if (end < 0)
			end = text.Length();
		BString line;
		text.CopyInto(line, start, end - start);
		start = end + 1;

		if (line.FindFirst("\trip\t") < 0)
			continue;
		if (line.FindFirst(wantDisc) < 0)
			continue;
		const int32 drive = line.FindFirst("\tdrive=");
		if (drive < 0)
			continue;
		BString name;
		int32 nameEnd = line.FindFirst('\t', drive + 1);
		line.CopyInto(name, drive + 7, (nameEnd < 0 ? line.Length() : nameEnd) - drive - 7);
		const int32 comma = name.FindFirst(", firmware");
		if (comma >= 0)
			name.Truncate(comma);
		if (name != driveModel)
			continue;
		struct tm when = {};
		if (sscanf(line.String(), "%d-%d-%dT%d:%d:%d", &when.tm_year, &when.tm_mon,
				&when.tm_mday, &when.tm_hour, &when.tm_min, &when.tm_sec) != 6)
			continue;
		when.tm_year -= 1900;
		when.tm_mon -= 1;
		when.tm_isdst = -1;
		if (mktime(&when) < since)
			continue;
		if (line.FindFirst("\tcareful=yes") >= 0)
			careful = true;
		if (line.FindFirst("\trecover=yes") >= 0)
			recovered = careful = true;
	}
}


// The value of a "name=value" field in a log line, or empty.
static BString
LogField(const BString& line, const char* name)
{
	BString key("\t");
	key << name << "=";
	const int32 at = line.FindFirst(key);
	if (at < 0)
		return BString();
	const int32 from = at + key.Length();
	int32 end = line.FindFirst('\t', from);
	if (end < 0)
		end = line.Length();
	BString value;
	line.CopyInto(value, from, end - from);
	return value;
}


void
ParseDriveTotals(const BString& text, const BString& driveModel, DriveTotals& totals)
{
	int32 start = 0;
	while (start < text.Length()) {
		int32 end = text.FindFirst('\n', start);
		if (end < 0)
			end = text.Length();
		BString line;
		text.CopyInto(line, start, end - start);
		start = end + 1;

		if (line.FindFirst("\trip\t") < 0)
			continue;
		BString name = LogField(line, "drive");
		const int32 comma = name.FindFirst(", firmware");
		if (comma >= 0)
			name.Truncate(comma);
		if (name != driveModel)
			continue;

		totals.rips++;
		if (LogField(line, "result") == "done")
			totals.finished++;
		totals.tracks += atoi(LogField(line, "tracks").String());
		if (LogField(line, "careful") == "yes")
			totals.careful++;
		if (LogField(line, "recover") == "yes")
			totals.recovered++;
		const float read = atof(LogField(line, "max read x").String());
		if (read > 0) {
			totals.readSum += read;
			totals.readCount++;
		}
		int verified, checked;
		if (sscanf(LogField(line, "accuraterip").String(), "%d/%d", &verified, &checked) == 2) {
			totals.accurateRipVerified += verified;
			totals.accurateRipChecked += checked;
		}
		if (sscanf(LogField(line, "ctdb").String(), "%d/%d", &verified, &checked) == 2) {
			totals.ctdbVerified += verified;
			totals.ctdbChecked += checked;
		}
	}
}


void
DriveTotalsFor(const BString& driveModel, DriveTotals& totals)
{
	ParseDriveTotals(ReadDriveLog(), driveModel, totals);
}
