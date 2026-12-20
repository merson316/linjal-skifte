#ifndef SCHEDULE_H
#define SCHEDULE_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
	int64_t last_change, now; /* seconds, UTC; 0 if there has been no change */
	int minutes;              /* between changes */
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

Plan schedule_plan(const Moment *moment);

#endif
