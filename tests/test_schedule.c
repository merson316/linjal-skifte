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
	/* By the clock, whenever the last one was: at 15:07, so at 15:15. NOON is 08:00 UTC. */
	p = plan((Moment){.last_change = last + 7 * 60, .now = last + 7 * 60, .minutes = 15});
	CHECK(!p.draw && p.wait_seconds == 8 * 60);
	CHECK(plan((Moment){.last_change = last + 7 * 60, .now = last + 15 * 60, .minutes = 15}).draw);
	/* Late, as after sleep; then back on the clock. */
	p = plan((Moment){.last_change = last + 22 * 60, .now = last + 23 * 60, .minutes = 15});
	CHECK(!p.draw && p.wait_seconds == 7 * 60);
	/* The clock on the wall: midnight two hours east of Greenwich, and hours in India (5:30). */
	p = plan((Moment){.last_change = last, .now = last, .minutes = 1440, .offset = 7200});
	CHECK(!p.draw && p.wait_seconds == 14 * 3600);
	p = plan((Moment){.last_change = last, .now = last, .minutes = 60, .offset = 19800});
	CHECK(!p.draw && p.wait_seconds == 1800);
	p = plan((Moment){.last_change = last, .now = last, .minutes = 240, .offset = -5 * 3600});
	CHECK(!p.draw && p.wait_seconds == 3600);
	/* One that was picked by hand isn't replaced a moment later: it stays for half the time at least. */
	p = plan((Moment){.last_change = last + 59 * 60, .now = last + 60 * 60, .minutes = 60, .by_hand = true});
	CHECK(!p.draw && p.wait_seconds == 3600);
	p = plan((Moment){.last_change = last + 29 * 60, .now = last + 60 * 60, .minutes = 60, .by_hand = true});
	CHECK(p.draw);
	p = plan((Moment){.last_change = last + 59 * 60, .now = last + 60 * 60, .minutes = 60});
	CHECK(p.draw);
	/* Every day, over the night that the clocks go back: from midnight at +2 to midnight at +1. */
	p = plan((Moment){.last_change = 1792879200, .now = 1792879200 + 3 * 3600, .minutes = 1440, .offset = 3600, .offset_then = 3600});
	CHECK(!p.draw && p.wait_seconds == 22 * 3600);
	CHECK_DONE();
}
