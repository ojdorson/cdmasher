#include <Application.h>

#include <stdlib.h>
#include <string.h>

#include "Suite.h"
#include "Version.h"
#include "MainWindow.h"
#include "RipMonitor.h"
#include "Tray.h"


class App : public BApplication {
public:
	App()
		:
		BApplication("application/x-vnd.OJDorson-CDMasher")
	{
	}

	virtual void ReadyToRun()
	{
		fWindow = new MainWindow();
		fWindow->Show();
	}

	// a notification's click: show that drive's tab
	virtual void ArgvReceived(int32 argc, char** argv)
	{
		if (argc >= 3 && strcmp(argv[1], "--show-drive") == 0 && fWindow != NULL) {
			BMessage show(kMsgMonitorPick);
			show.AddString("device", argv[2]);
			fWindow->PostMessage(&show);
		}
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kMsgTrayRegister:
				TrayRegister(message->ReturnAddress());
				break;
			case kMsgMonitorWidgetRegister:
				MonitorWidgetRegister(message->ReturnAddress());
				break;
			case kMsgMonitorSetColor:
			case kMsgMonitorPick:
			case kMsgTrayAction:
				if (fWindow != NULL)
					fWindow->PostMessage(message);
				break;
			default:
				BApplication::MessageReceived(message);
		}
	}

	virtual bool QuitRequested()
	{
		TrayAppQuit();
		return true;
	}

private:
	MainWindow*	fWindow = NULL;
};


int
main()
{
	// LAME drops non-ASCII tag text without a UTF-8 locale
	setenv("LC_ALL", "en_US.UTF-8", 1);
	SetSuiteAgent(CDMASHER_AGENT);

	App app;
	app.Run();
	return 0;
}
