#include "core/schedule.h"

#include "check.h"

#define NOON 1800000000

static Plan plan(Moment m) { return schedule_plan(&m); }

int main(void) {
	const int64_t last = NOON;
	/* Not due yet: waits for the rest of the interval. */
	Plan p = plan((Moment){.last_change = last, .now = last + 50 * 60, .minutes = 60});
	CHECK(!p.draw && p.wait_seconds == 600);
	p = plan((Moment){.last_change = last, .now = last + 50 * 60, .minutes = 60, .busy = true});
	CHECK(!p.draw && p.wait_seconds == 600);
	/* Due, or days late: one change now. */
	CHECK(plan((Moment){.last_change = last, .now = last + 3600, .minutes = 60}).draw);
	CHECK(plan((Moment){.last_change = last, .now = last + 3 * 86400, .minutes = 60}).draw);
	CHECK(plan((Moment){.last_change = 0, .now = last, .minutes = 1440}).draw);
	/* The clock went back: at most one whole interval, however far back it went. */
	p = plan((Moment){.last_change = last, .now = last - 400 * 86400, .minutes = 60});
	CHECK(!p.draw && p.wait_seconds == 3600);
	/* And then it goes on as usual, rather than waiting until the old time comes round. */
	const int64_t back = last - 400 * 86400, anchor = schedule_anchor(last, back);
	CHECK(anchor == back);
	CHECK(plan((Moment){.last_change = anchor, .now = back + 3600, .minutes = 60}).draw);
	CHECK(schedule_anchor(last, last + 5) == last);
	/* Due but something is in the way. */
	p = plan((Moment){.last_change = last, .now = last + 7200, .minutes = 60, .busy = true});
	CHECK(!p.draw && p.wait_seconds == 60);
	p = plan((Moment){.last_change = last, .now = last + 7200, .minutes = 60, .locked = true, .busy = true});
	CHECK(!p.draw && p.wait_seconds == -1);
	p = plan((Moment){.last_change = last, .now = last + 7200, .minutes = 60, .paused = true});
	CHECK(!p.draw && p.wait_seconds == -1);
	p = plan((Moment){.last_change = last, .now = last + 7200, .minutes = 60, .drawing = true});
	CHECK(!p.draw && p.wait_seconds == -1);
	p = plan((Moment){.last_change = last, .now = last + 7200, .minutes = 60, .on_battery = true});
	CHECK(!p.draw && p.wait_seconds == -1);
	p = plan((Moment){.last_change = last, .now = last + 50 * 60, .minutes = 60, .on_battery = true});
	CHECK(!p.draw && p.wait_seconds == 600);
	/* The first wallpaper is wanted now, whatever comes after. */
	CHECK(plan((Moment){.last_change = 0, .now = last, .minutes = 60, .on_battery = true}).draw);
	CHECK_DONE();
}
