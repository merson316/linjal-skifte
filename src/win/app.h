#ifndef APP_H
#define APP_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define APP_NAME L"Skifte" /* in paths and the registry, where a colon can't be */
#define APP_TITLE L"Linjal: Skifte" /* as people see it */
#define APP_VERSION "2.1.1"
#define APP_VERSION_PARTS 2,1,1,0 /* the same for Windows */
#define IDI_APP 1

/* The settings window. */
#define DIALOG_CLASS L"SkifteSettings"
#define IDD_SETTINGS 100
#define IDC_MINUTES 101
#define IDC_SECONDS 102
#define IDC_FADE 103
#define IDC_STARTUP 104
#define IDC_SAVER 105
#define IDC_WAIT_TIME 106
#define IDC_REMOVE 107
#define IDC_MONITORS 108
#define IDC_BATTERY 109
#define IDC_GENERATE 110
#define IDC_USE 111
#define IDC_USUAL 116
#define IDC_LOCK 117
#define IDC_SHAPE 118
#define IDC_LINJAL 119
#define IDC_LOOK_SIZE 120
#define IDC_BRIGHTNESS 121
#define IDC_STRENGTH 122
#define IDC_HOTKEY 123
#define IDC_NIGHT 124
#define IDC_FAVOURITES 125
#define IDC_OPEN_LINK 126
#define IDC_HEART 127 /* of what's being created, and so is IDC_BACK */
#define IDC_UPDATES 129
#define IDC_UPDATE 130 /* gets the new version, or says what's new in this one */
#define IDC_TRY_SAVER 131
#define IDC_NIGHT_FROM 133
#define IDC_NIGHT_TO 134
#define IDC_STARTUP_FIRST 135 /* the same as IDC_STARTUP, in sight on the first start */
#define IDC_BACK 132 /* the pattern that the preview showed before */
#define IDC_OWN_PICTURE 136
#define IDC_DESKTOPS 137
#define IDC_SAVER_SPAN 138
#define IDC_TONE 139
#define IDC_ITS_OWN 140
#define IDC_DESK 141 /* what's on the desktop; a click shows the next monitor's */
#define IDC_DESK_NEXT 142
#define IDC_DESK_BACK 143
#define IDC_DESK_HEART 144
#define IDC_FOR 145 /* the screen to create for */
#define IDC_MAKE_KIND 146
#define IDC_MAKE_SET 147
#define IDC_USE_KIND 148 /* whether Skifte uses what's shown */
#define IDC_USE_SET 149
#define IDC_SAVE_PICTURE 150
#define IDC_KINDS 200 /* and on, the tick of each */
#define IDC_SETS 300  /* the same, by the numbers in core/settings.h, which leave two out */
#define IDC_OWN 330   /* the four colours */
#define IDC_PAGES 400
#define IDC_TRY_KINDS 550 /* the tiles, which tick */
#define IDC_TRY_SETS 650
#define IDC_RECENT 1000 /* the pictures of the last few, and then of the favourites */
#define IDC_GROUP_ALL 700 /* Select all, for each group of tiles */
#define IDC_GROUP_NONE 710 /* and Clear */
#define IDC_GROUP_ONLY 720 /* and Only these, for each style of pattern */

/* What the program runs as, by how it was started (see main.c). Each gives its exit code. */
enum { EXIT_DONE, EXIT_FAILED, EXIT_USAGE, EXIT_LINK_GONE, EXIT_OFFLINE, EXIT_LINK_NEWER, EXIT_LINK_OTHER };

#endif
