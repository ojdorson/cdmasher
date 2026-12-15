#ifndef TRAY_H
#define TRAY_H


#include <Messenger.h>
#include <String.h>


// What the Deskbar item and the desktop widget show. The app pushes this to every
// replicant that has registered; the replicants live in Deskbar's and Tracker's teams.
enum TrayState {
	TRAY_CLOSED = -1,	// replicant side only: the app isn't running
	TRAY_NO_DISC = 0,
	TRAY_DISC,
	TRAY_RIPPING,
	TRAY_DONE,
	TRAY_PROBLEM
};

const uint32 kMsgTrayRegister = 'cdRg';
const uint32 kMsgTrayStatus = 'cdSt';
const uint32 kMsgTrayAction = 'cdAc';	// "action": show, rip or eject

// app side
void TrayRegister(const BMessenger& view);
// each disc reports under its own key; the tray shows them together
void TraySetDisc(const void* owner, bool present, const BString& artist, const BString& title);
void TraySetProgress(const void* owner, TrayState state, float fraction);
void TrayForget(const void* owner);
void TrayAppQuit();

// what the Deskbar and Tracker menus in the app use
bool TrayDeskbarHas();
void TrayDeskbarToggle();
void TrayPutOnDesktop();


#endif
