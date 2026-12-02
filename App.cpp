#include <Application.h>

#include <stdlib.h>
#include <string.h>

#include "MainWindow.h"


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

	// the notification about tags that differ launches the app with this
	virtual void ArgvReceived(int32 argc, char** argv)
	{
		if (argc > 1 && strcmp(argv[1], "--update-tags") == 0 && fWindow != NULL)
			fWindow->PostMessage(kMsgOpenTagSync);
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
