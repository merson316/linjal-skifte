#include "schedule.h"

int64_t schedule_anchor(int64_t last_change, int64_t now) {
	return last_change < now ? last_change : now;
}

int64_t schedule_due(const Moment *m) {
	int64_t whole = (int64_t)m->minutes * 60, last = schedule_anchor(m->last_change, m->now) + m->offset + m->offset_then;
	int64_t due = last - (last % whole + whole) % whole + whole;
	if (m->by_hand && (due - last) * 2 < whole) due += whole;
	return due - m->offset;
}

Plan schedule_plan(const Moment *m) {
	const Plan until_told = {false, -1};
	if (m->paused || m->drawing) return until_told;
	int64_t left = schedule_due(m) - m->now;
	if (left > 0) return (Plan){false, (int)left};
	if (m->locked || (m->on_battery && m->last_change)) return until_told;
	/* Nothing tells when a film or a game ends, so ask again in a minute. */
	if (m->busy) return (Plan){false, 60};
	return (Plan){true, -1};
}
