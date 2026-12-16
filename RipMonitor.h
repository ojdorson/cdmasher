#ifndef RIP_MONITOR_H
#define RIP_MONITOR_H


#include <GraphicsDefs.h>
#include <Messenger.h>
#include <Size.h>
#include <String.h>
#include <Window.h>

#include <vector>


enum MonitorState {
	MONITOR_NO_DISC = 0,
	MONITOR_READY,
	MONITOR_RIPPING,
	MONITOR_QUEUED,		// waiting for the other drive on its controller
	MONITOR_DONE,		// finished, everything verified or nothing to doubt
	MONITOR_PROBLEMS,	// finished, but something failed or didn't verify
	MONITOR_TRAY_OPEN,
	MONITOR_STALLED,	// ripping, but nothing has moved for a long time
	MONITOR_STOPPED,	// the rip was stopped
	MONITOR_RECOVERING,	// rereading a track that didn't verify, with the other drives' reads
	MONITOR_APP_CLOSED,	// CD Masher isn't running and Haiku has no disc mounted in the drive
	MONITOR_DISC_IN		// CD Masher isn't running, but Haiku has a disc mounted in the drive
};


// What one drive's tab has to say, for the monitor.
struct MonitorRow {
	BString			device;
	BString			name;		// the drive, as its tab calls it
	BString			album;
	BString			summary;	// "Reading track 3, encoding 2, ..."
	MonitorState	state = MONITOR_NO_DISC;
	float			progress = 0;		// 0 to 1
	double			readX = 0;			// how fast the disc is being read now, in times playback
	double			encodeX = 0;		// the latest encode, in times playback
	int32			encoders = 0;		// encodes running
	bigtime_t		elapsed = 0;
	int32			finished = 0;		// tracks done, of total
	int32			total = 0;
	bool			hasColor = false;	// the colour its disc fills with while it rips
	rgb_color		color = { 51, 102, 152, 255 };
};


// How the rows are drawn: the window uses the panel's colours, the desktop widget has no
// background and text that is light or dark, with a shadow so it reads on any wallpaper.
struct MonitorLook {
	rgb_color	text;
	rgb_color	dim;
	rgb_color	track;		// the empty part of a bar
	rgb_color	border;
	bool		shadow = false;
	rgb_color	shadowColor;
	bool		alpha = false;
};

// How the drives are laid out: a column with a disc beside each one's text, or blocks with the
// disc above the text. Either can leave out the drive and album names.
enum MonitorLayout {
	MONITOR_COLUMN = 0,
	MONITOR_BLOCKS,
	MONITOR_LAYOUT_COUNT
};

// the room the rows need, drawing them into a view, which drive is at a point, and what to say
// about one when the pointer rests on it
BSize MonitorSize(size_t rowCount, MonitorLayout layout, bool names, bool totals = true);
void DrawMonitorRows(BView* view, const std::vector<MonitorRow>& rows, const MonitorLook& look,
	MonitorLayout layout, bool names, bool totals = true);
int32 MonitorRowAt(size_t rowCount, MonitorLayout layout, bool names, BPoint where);
BString MonitorRowDetails(const MonitorRow& row);

// The desktop widget: the same rows on the desktop, as a replicant. The app pushes the rows to
// every widget that has registered, once a second.
const uint32 kMsgMonitorWidgetRegister = 'mwRg';
const uint32 kMsgMonitorWidgetRows = 'mwRw';
const uint32 kMsgMonitorWidgetAction = 'mwAc';	// "action": show, style0, style1, style2, ...

void MonitorWidgetRegister(const BMessenger& widget);
bool MonitorWidgetsExist();
void MonitorWidgetPush(const std::vector<MonitorRow>& rows);


// One window with a row for every drive, and a totals row: progress and speeds at a glance
// while several discs are ripping. Clicking a row sends the drive to the target.
class RipMonitor : public BWindow {
public:
								RipMonitor(const BMessenger& target);

			void				SetRows(const std::vector<MonitorRow>& rows);
	virtual	bool				QuitRequested();
			void				Dismiss();

private:
			class MonitorWidgetHolder;
			class MonitorWidget* fWidget;
			bool				fDismissed = false;
};


// A window with one widget for each drive, each with its own drag handle for the desktop.
class DriveWidgetsWindow : public BWindow {
public:
								DriveWidgetsWindow(const BMessenger& target,
									const std::vector<MonitorRow>& rows);

			void				SetRows(const std::vector<MonitorRow>& rows);
	virtual	bool				QuitRequested();
			void				Dismiss();

private:
			void				_Build(const std::vector<MonitorRow>& rows);

			BMessenger			fTarget;
			BView*				fBack;
			std::vector<class MonitorWidget*>	fWidgets;
			std::vector<BString>	fDevices;
			std::vector<BView*>	fNotes;			// the line of help and its separator
			bool				fDismissed = false;
};


const uint32 kMsgMonitorSetColor = 'mnCl';	// "device", and "color" (0xRRGGBB); none means the default
const uint32 kMsgMonitorPick = 'mnPk';		// "device"


#endif
