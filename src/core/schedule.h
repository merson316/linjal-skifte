#ifndef SCHEDULE_H
#define SCHEDULE_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
	int64_t last_change, now; /* seconds, UTC; 0 if there has been no change */
	int64_t offset;           /* seconds that the clock on the wall is ahead of UTC */
	int64_t offset_then;      /* how much more it was at the last change, as before the clocks went back */
	int minutes;              /* between changes */
	bool by_hand;             /* the last was asked for: it stays for half the time at least */
	bool paused, locked;
	bool on_battery; /* and to wait for that to end, but for the first change */
	bool busy;    /* something fills the screen that a change would disturb */
	bool drawing; /* a change is under way */
} Moment;

typedef struct {
	bool draw;
	int wait_seconds; /* until it's worth asking again; -1 until something happens */
} Plan;

/* When to count from: the last change, or now if the clock has gone back to before it. */
int64_t schedule_anchor(int64_t last_change, int64_t now);

/* When the next change is due: by the clock, so every 15 minutes is at :00, :15, :30 and :45, and
 * every day is at midnight. */
int64_t schedule_due(const Moment *moment);

Plan schedule_plan(const Moment *moment);

#endif
