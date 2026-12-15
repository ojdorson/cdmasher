#include <Application.h>

#include <stdlib.h>
#include <string.h>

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

	App app;
	app.Run();
	return 0;
}
