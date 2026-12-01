#include <Application.h>

#include <stdlib.h>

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
		(new MainWindow())->Show();
	}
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
