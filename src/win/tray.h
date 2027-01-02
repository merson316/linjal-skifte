#ifndef TRAY_H
#define TRAY_H
#include "app.h"
#include "core/settings.h"

/* The tray's window, for other processes of the program to find and post to. */
#define TRAY_CLASS L"SkifteTray"
#define SETTINGS_SAVED L"Local\\SkifteSettingsSaved" /* the event set once they are, at the first start */
#define TRAY_RELOAD (WM_APP + 1) /* settings were saved */
#define TRAY_QUIT (WM_APP + 2)
#define TRAY_NEXT (WM_APP + 3) /* take over the settings and change the wallpaper now: to the seed in
                                * the second value if the first isn't 0. That's one of these, or a monitor's key as a number */
enum { NEXT_ANY, NEXT_SEED, NEXT_ACROSS };
#define TRAY_ASK (WM_APP + 7) /* one of enum Render, and the key of a monitor or 0 for all */
#define TRAY_COPIED (WM_APP + 5) /* so many links were copied */
#define TRAY_TOLD (WM_APP + 6)   /* something to say, one of these; and how many, or what a link had that's left out */
enum { TOLD_ADDED = 1, TOLD_REMOVED, TOLD_NO_FAVOURITE, TOLD_NO_LINK, TOLD_LINK_GONE, TOLD_OFFLINE, TOLD_NEWER_LINK,
	TOLD_UPDATE, TOLD_FULL, TOLD_OTHER_LINK, TOLD_LEFT_OUT, TOLD_LEFT_ALONE,
	TOLD_PICTURE };

extern const wchar_t *const MINUTES_TEXT[MINUTES_COUNT]; /* MINUTES in words */

/* `by_hand` says where it is once it runs. */
int tray_run(HINSTANCE instance, bool by_hand);

/* Where a monitor is, in words: none if it's the only one. */
void name_place(int place, wchar_t name[24]);

/* Starts this program again with other words; NULL if it couldn't be. Close the handle. */
HANDLE start_self(const wchar_t *words);

#endif
