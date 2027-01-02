#ifndef DESKTOP_H
#define DESKTOP_H
#include <stdbool.h>
#include <stdint.h>

#include "app.h"
#include "store.h"

/* The wallpaper. All but desktop_is_busy need com_start first. */

/* Keeps what's on the desktop now, so that Remove can put it back. After the first time what's there
 * is Skifte's own; `again` looks whether the user has chosen something else since. */
bool desktop_backup(bool again);

enum Restore { RESTORED, RESTORED_NOT_SPOTLIGHT, RESTORE_FAILED };
/* Leaves pictures that the user has chosen since alone. Fails if the earlier ones are lost. */
enum Restore desktop_restore(void);

/* Deletes the pictures kept and drawn, but for any that the desktop now shows. */
void desktop_forget(void);

enum Render {
	RENDER_NONE,
	RENDER_NEXT,     /* new patterns */
	RENDER_DUE,      /* the same because it's time: pictures that the user has chosen since are left alone */
	RENDER_FORWARD,  /* those that were gone back from, or else new ones */
	RENDER_PREVIOUS, /* the ones before these */
	RENDER_SAME,     /* these again, for when the monitors or the settings have changed; pictures
	                  * that the user has chosen since are left alone */
};

/* From here on only for the monitor with this key (store_key). It has to stay in memory. */
void desktop_only_on(const wchar_t *key);

/* One picture across all monitors with the next RENDER_NEXT, whatever the settings say. */
void desktop_across(void);

/* Draws and sets a wallpaper for each monitor. True if any was set; the others keep theirs. With a
 * seed, which only goes with RENDER_NEXT, that pattern is drawn on every monitor. */
bool desktop_render(enum Render what, const uint64_t *wanted);

/* Gives the virtual desktop that's shown now the pictures that the monitors were last given, in place of
 * any others there. Takes about a second, as it looks more than once. */
void desktop_same_here(void);

/* A monitor that's there now, and what it shows if that's Skifte's. */
typedef struct {
	RECT at;
	Screen screen;
	bool ours;
	uint64_t seed; /* exact */
	uint32_t accent[4];
} Placed;
typedef struct {
	Placed list[SCREENS_MOST]; /* from left to right */
	int count;
	RECT all;       /* the box round them */
	bool can_span;  /* whether one picture can go across them */
	bool spanned;   /* and does */
} Desk;
/* False if Windows doesn't say. */
bool desktop_look(Desk *desk);

/* What the main monitor shows, if it's Skifte's, and the accent colours it was drawn with, which stay
 * if they aren't known. */
bool desktop_main_seed(uint64_t *seed, uint32_t accent[4]);

/* How large the screen is that a seed's pattern is saved or copied for, if that's not the main monitor. */
void desktop_for_screen(int w, int h);

/* These are for what's on the desktop, or for the pattern of a seed if there's one. */

/* Draws it again, large, into the user's own pictures and shows them there. */
bool desktop_save_pictures(const uint64_t *seed);

/* Copies a link to each pattern, on a line of its own. How many; 0 if it failed. */
int desktop_copy_links(const uint64_t *seed);

/* Copies the picture itself, as large as the monitor: the main one's, if there are several. */
bool desktop_copy_picture(const uint64_t *seed);

/* Adds what the monitors show to the favourites, or takes it away if it's there: how many were added,
 * less than 0 for those taken away, 0 if nothing could be, FAVOURITES_NO_ROOM if there are too many. */
int desktop_favourite(void);

enum Copied { COPIED_LINK, COPIED_NONE, COPIED_GONE, COPIED_OFFLINE, COPIED_NEWER, COPIED_OTHER };
/* Keeps the pattern of a link to one on the clipboard, a long link or a short one: a short one is
 * asked of linjal.app (fetch.h), and kept as its long link. Newer: made with a Linjal newer than this
 * Skifte (link.h). Other: a grid of patterns, or a link that's too long. */
enum Copied desktop_link_copied(uint64_t *seed);
/* Whether any monitor shows a picture drawn here. */
bool desktop_shows_ours(void);

/* Whether a full-screen program or a presentation would be disturbed. */
bool desktop_is_busy(void);

#endif
