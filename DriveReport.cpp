#include "DriveReport.h"

#include <Button.h>
#include <Catalog.h>
#include <Clipboard.h>
#include <LayoutBuilder.h>
#include <Roster.h>
#include <ScrollView.h>
#include <TextView.h>
#include <Url.h>

#include <stdio.h>
#include <sys/utsname.h>

#include "DriveLog.h"
#include "Version.h"
#include "WrappedText.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DriveReport"


enum {
	kMsgCopyReport = 'drCp',
	kMsgReportIssue = 'drIs'
};


static const char* kIssuePage = "https://github.com/ojdorson/cdmasher/issues/new";


// Only the kind of connection is reported, taken from the raw device's path.
static const char*
Connection(const BString& device)
{
	if (device.FindFirst("/usb/") >= 0)
		return "USB";
	if (device.FindFirst("/ata/") >= 0)
		return "IDE (ATA)";
	// Haiku lists SATA drives on its SCSI bus
	if (device.FindFirst("/scsi/") >= 0)
		return "SATA or SCSI";
	if (device.FindFirst("/virtual/") >= 0)
		return "virtual";
	return "unknown";
}


static BString
ReportHeader()
{
	struct utsname system;
	BString haiku("unknown");
	if (uname(&system) == 0) {
		haiku = system.version;
		const int32 space = haiku.FindFirst(' ');
		if (space > 0)
			haiku.Truncate(space);
	}
	BString header;
	header << "CD Masher drive report\n"
		<< "CD Masher " << CDMASHER_VERSION << ", Haiku " << haiku << "\n";
	return header;
}


static BString
ReportBlock(const DriveInfo& drive, const BString& offset, const BString& source,
	const BString& speed, const BString& calibration, bool warmUp)
{
	BString report;
	report << "Drive: " << drive.Name() << "\n"
		<< "Firmware: " << (drive.firmware.IsEmpty() ? "unknown" : drive.firmware.String())
		<< "\n"
		<< "Connection: " << Connection(drive.device) << "\n";
	if (offset.IsEmpty())
		report << "Read offset: none saved\n";
	else {
		report << "Read offset: " << offset << " samples";
		if (!source.IsEmpty())
			report << ", " << source;
		report << "\n";
	}
	report << "Read speed: " << speed << "\n";
	if (!calibration.IsEmpty())
		report << "Calibration: " << calibration << "\n";
	report << "Warm-up before ripping: " << (warmUp ? "on" : "off") << "\n";

	DriveTotals totals;
	DriveTotalsFor(drive.Name(), totals);
	if (totals.rips == 0)
		report << "No rips with this drive in CD Masher's log yet.\n";
	else {
		report << "Rips with this drive: " << totals.rips << " (" << totals.finished
			<< " finished), " << totals.tracks << " tracks\n";
		if (totals.accurateRipChecked > 0) {
			report << "Verified by AccurateRip: " << totals.accurateRipVerified << " of "
				<< totals.accurateRipChecked << " tracks the database knew\n";
		}
		if (totals.ctdbChecked > 0) {
			report << "Verified by CTDB: " << totals.ctdbVerified << " of "
				<< totals.ctdbChecked << " tracks the database knew\n";
		}
		report << "Careful reads: " << totals.careful << ", Recover: " << totals.recovered
			<< "\n";
		if (totals.readCount > 0) {
			char average[32];
			snprintf(average, sizeof(average), "%.1f", totals.readSum / totals.readCount);
			report << "Top read speed of a rip, on average: " << average << "x\n";
		}
	}
	return report;
}


BString
BuildDrivesReport(const std::vector<DriveReportEntry>& entries)
{
	BString report(ReportHeader());
	for (const DriveReportEntry& entry : entries) {
		DriveInfo drive;
		if (IdentifyDrive(entry.device.String(), drive) != B_OK)
			continue;
		report << "\n" << ReportBlock(drive, entry.offset, entry.source, entry.speed,
			entry.calibration, entry.warmUp);
	}
	return report;
}


DriveReportWindow::DriveReportWindow(const BString& driveName, const BString& report)
	:
	BWindow(BRect(0, 0, 10, 10), B_TRANSLATE("Drive report"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_ASYNCHRONOUS_CONTROLS
			| B_CLOSE_ON_ESCAPE),
	fDriveName(driveName),
	fReport(report)
{
	WrappedText* note = new WrappedText(B_TRANSLATE("This is everything the report says. It has "
		"no names, folders or disc titles, and nothing is sent until you choose. Copy it, or "
		"open an issue on GitHub with it already filled in, so other people can see which "
		"drives work."));

	BTextView* text = new BTextView("report");
	text->SetText(fReport.String());
	text->MakeEditable(false);
	text->SetWordWrap(true);
	text->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	BScrollView* scroll = new BScrollView("scroll", text, 0, false, true);
	scroll->SetExplicitMinSize(BSize(be_plain_font->StringWidth("M") * 50,
		be_plain_font->Size() * 18));

	BButton* copy = new BButton("copy", B_TRANSLATE("Copy"), new BMessage(kMsgCopyReport));
	BButton* issue = new BButton("issue", B_TRANSLATE("Open an issue on GitHub"
		B_UTF8_ELLIPSIS), new BMessage(kMsgReportIssue));
	issue->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(note)
		.Add(scroll)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(copy)
			.Add(issue)
		.End();

	FitWindowToText(this);
	CenterOnScreen();
}


void
DriveReportWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCopyReport:
			_CopyReport();
			break;

		case kMsgReportIssue:
		{
			BString title("Drive report: ");
			title << fDriveName;
			BString body("```\n");
			body << fReport << "```\n";
			BString address(kIssuePage);
			address << "?title=" << BUrl::UrlEncode(title, true)
				<< "&body=" << BUrl::UrlEncode(body, true);
			// a long report doesn't fit in an address: the person pastes it in
			if (address.Length() > 6500) {
				_CopyReport();
				address = kIssuePage;
				address << "?title=" << BUrl::UrlEncode(title, true) << "&body="
					<< BUrl::UrlEncode("The report is on my clipboard. Paste it here.", true);
			}
			char* argument = (char*)address.String();
			be_roster->Launch("application/x-vnd.Be.URL.https", 1, &argument);
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
DriveReportWindow::_CopyReport()
{
	if (!be_clipboard->Lock())
		return;
	be_clipboard->Clear();
	if (BMessage* data = be_clipboard->Data()) {
		data->AddData("text/plain", B_MIME_TYPE, fReport.String(), fReport.Length());
		be_clipboard->Commit();
	}
	be_clipboard->Unlock();
}
