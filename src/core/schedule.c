#include "schedule.h"

int64_t schedule_anchor(int64_t last_change, int64_t now) {
	return last_change < now ? last_change : now;
}

Plan schedule_plan(const Moment *m) {
	const Plan until_told = {false, -1};
	if (m->paused || m->drawing) return until_told;
	int64_t whole = (int64_t)m->minutes * 60, left = m->last_change + whole - m->now;
	if (left > whole) left = whole; /* the clock has gone back */
	if (left > 0) return (Plan){false, (int)left};
	if (m->locked || (m->on_battery && m->last_change)) return until_told;
	/* Nothing tells when a film or a game ends, so ask again in a minute. */
	if (m->busy) return (Plan){false, 60};
	return (Plan){true, -1};
}
