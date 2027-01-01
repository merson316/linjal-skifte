#include <string.h>

#include "metro_parts.h"

/* Lines of a Metro that share a track, each in a place of its own beside the others, and where all of them stop: Linjal's metroBundles.ts,
 * metroStations.ts and metroStops.ts. */

enum { LEAST_BETWEEN = 3 }; /* places between interchanges: any nearer to one, lines change sides without their own */

typedef struct {
	Rails *o;
	uint8_t *is_marked; /* of each place */
	int *marked, marked_count;   /* in the order they came */
	double furthest;             /* a line lies from the middle of its track, in lines */
	int8_t (*orders)[MOST_TOGETHER]; /* the lines of each track, from left to right */
	double *firsts;              /* how far the first of them lies from its middle, and whether that's known */
	bool *is_laid;
	int *queue;
} Bundling;

typedef struct {
	int left; /* above 0 if the first of two lies left of the other, and 0 if they never part */
	bool is_past_marker;
} Parting;

static int signum(double x) { return (x > 0) - (x < 0); }

static int next_step(const Running *line, int step, int by) {
	const int next = step + by, all = line->places.n - 1;
	return next >= 0 && next < all ? next : line->plan.is_loop ? around(next, all) : -1;
}

static bool is_near(const Rails *o, int count, const int *list, int at) {
	for (int i = 0; i < count; i++)
		if (rails_between(o, rail_node(o, list[i]), rail_node(o, at)) < LEAST_BETWEEN) return true;
	return false;
}

static void mark(Bundling *b, int at) {
	if (b->is_marked[at]) return;
	b->is_marked[at] = 1, b->marked[b->marked_count++] = at;
}

/* Which of two lines on a track is on the left where they part, going one way from it. It counts for less past a marker, under which they may
 * change sides. `gone` gets the places on the way there. */
static Parting parting_of(const Bundling *b, const MetroTrack *track, int one, int other, int towards, int *gone, int *gone_count) {
	const Rails *o = b->o;
	const Running *lines[] = {&o->lines[track->here.slots[one].line], &o->lines[track->here.slots[other].line]};
	const int onward[] = {track->senses[one] * towards, track->senses[other] * towards};
	int steps[] = {track->steps[one], track->steps[other]}, heading = (track->here.way + (towards == 1 ? 0 : o->half)) % o->ways;
	Parting by = {0, false};
	for (int i = 0; i < lines[0]->places.n - 1; i++) {
		const int at = rail_index(o, lines[0]->places.v[steps[0] + (onward[0] == 1)]);
		if (gone) gone[(*gone_count)++] = at;
		by.is_past_marker |= b->is_marked[at];
		int on[2];
		for (int k = 0; k < 2; k++) {
			steps[k] = next_step(lines[k], steps[k], onward[k]);
			if (steps[k] < 0) return by;
			on[k] = (lines[k]->ways[steps[k]] + (onward[k] == 1 ? 0 : o->half)) % o->ways;
		}
		if (on[0] != on[1]) {
			/* Seen coming back along the track, left is right. */
			by.left = signum(around(on[1] - heading + o->half, o->ways) - around(on[0] - heading + o->half, o->ways)) * towards;
			return by;
		}
		heading = on[0];
	}
	return by;
}

/* Where two lines that have to change sides do so: the middle of the way they share, off its bends. */
static int middle_of(const Bundling *b, const MetroTrack *track, int one, int other) {
	const Rails *o = b->o;
	const Running *line = &o->lines[track->here.slots[one].line];
	int *shared = arena_alloc(o->m->arena, (size_t)line->places.n * 2 * sizeof *shared), count = 0;
	parting_of(b, track, one, other, -1, shared, &count);
	for (int i = 0; i < count / 2; i++) {
		const int kept = shared[i];
		shared[i] = shared[count - 1 - i], shared[count - 1 - i] = kept;
	}
	parting_of(b, track, one, other, 1, shared, &count);
	if (count > 2) shared++, count -= 2;
	int best = shared[0];
	double least = INFINITY;
	for (int i = 0; i < count; i++) {
		int at = 0;
		while (rail_index(o, line->places.v[at]) != shared[i]) at++;
		const bool is_bend = at > 0 && at < line->places.n - 1 && line->ways[at - 1] != line->ways[at];
		const double off = fabs(i - (count - 1) / 2.0) + (is_bend ? 100 : 0) + (is_near(o, b->marked_count, b->marked, shared[i]) ? 200 : 0);
		if (off < least) best = shared[i], least = off;
	}
	return best;
}

/* Puts the lines of each track in order, or gives a place where two first have to change sides. */
static int put_in_order(const Bundling *b) {
	const Rails *o = b->o;
	for (int t = 0; t < o->track_count; t++) {
		const MetroTrack *track = &o->tracks[t];
		const int n = track->here.n;
		int wins[MOST_TOGETHER] = {0};
		for (int i = 0; i < n; i++)
			for (int k = i + 1; k < n; k++) {
				const Parting ahead = parting_of(b, track, i, k, 1, NULL, NULL), behind = parting_of(b, track, i, k, -1, NULL, NULL);
				const bool held = ahead.left && !ahead.is_past_marker, held_behind = behind.left && !behind.is_past_marker;
				if (held && held_behind && ahead.left != behind.left) return middle_of(b, track, i, k);
				const int left = held ? ahead.left : held_behind ? behind.left : ahead.left ? ahead.left : behind.left ? behind.left : 1;
				wins[left > 0 ? i : k]++;
			}
		for (int i = 0; i < n; i++) {
			int rank = 0;
			for (int k = 0; k < n; k++) rank += wins[k] > wins[i] || (wins[k] == wins[i] && k < i);
			b->orders[t][rank] = (int8_t)i;
		}
	}
	return -1;
}

/* Finds how far each track's first line lies from its middle, or gives a place where lines can't keep to theirs. */
static int lay_tracks(const Bundling *b) {
	const Rails *o = b->o;
	memset(b->is_laid, 0, (size_t)o->track_count * sizeof *b->is_laid);
	/* The widest first. */
	for (int wide = MOST_TOGETHER; wide > 0; wide--)
		for (int start = 0; start < o->track_count; start++) {
			if (o->tracks[start].here.n != wide || b->is_laid[start]) continue;
			b->firsts[start] = -(wide - 1) / 2.0, b->is_laid[start] = true;
			int count = 0;
			b->queue[count++] = start;
			for (int i = 0; i < count; i++) {
				const MetroTrack *track = &o->tracks[b->queue[i]];
				for (int rank = 0; rank < track->here.n; rank++) {
					const int own = b->orders[b->queue[i]][rank], step = track->steps[own], index = track->here.slots[own].line;
					const Running *line = &o->lines[index];
					for (int by = 1; by >= -1; by -= 2) {
						const int next = next_step(line, step, by), place = rail_index(o, line->places.v[by == 1 ? step + 1 : step]);
						if (next < 0 || b->is_marked[place]) continue;
						const int on = line->tracks[next];
						const MetroTrack *there = &o->tracks[on];
						int at = 0;
						while (there->here.slots[b->orders[on][at]].line != index) at++;
						const double slot = (b->firsts[b->queue[i]] + rank) * track->senses[own], first = slot * there->senses[b->orders[on][at]] - at;
						if (fmax(fabs(first), fabs(first + there->here.n - 1)) > b->furthest || (b->is_laid[on] && b->firsts[on] != first)) return place;
						if (b->is_laid[on]) continue;
						b->firsts[on] = first, b->is_laid[on] = true;
						b->queue[count++] = on;
					}
				}
			}
		}
	return -1;
}

static void find_tracks(Rails *o) {
	Arena *arena = o->m->arena;
	int steps = 0;
	for (int i = 0; i < o->line_count; i++) steps += o->lines[i].places.n;
	o->tracks = arena_alloc(arena, (size_t)(steps + 1) * sizeof *o->tracks);
	o->track_at = arena_alloc(arena, (size_t)(o->many * o->half) * sizeof *o->track_at);
	for (int i = 0; i < o->line_count; i++) {
		Running *line = &o->lines[i];
		const size_t count = (size_t)line->places.n;
		line->ways = arena_alloc(arena, count * sizeof(int)), line->tracks = arena_alloc(arena, count * sizeof(int));
		line->together = arena_alloc(arena, count * sizeof(int)), line->slots = arena_alloc(arena, count * sizeof(double));
		for (int k = 0; k < line->places.n - 1; k++) {
			const int way = line->ways[k] = rail_way(o, line->places.v[k], line->places.v[k + 1]);
			const bool is_forward = way < o->half;
			const Node from = line->places.v[is_forward ? k : k + 1];
			int *at = &o->track_at[rail_index(o, from) * o->half + way % o->half];
			if (!*at) {
				o->tracks[o->track_count] = (MetroTrack){.from = from, .here.way = way % o->half};
				*at = ++o->track_count;
			}
			MetroTrack *track = &o->tracks[line->tracks[k] = *at - 1];
			track->here.slots[track->here.n].line = i;
			track->steps[track->here.n] = k, track->senses[track->here.n++] = is_forward ? 1 : -1;
		}
	}
}

/* --- Stations --- */

static int lines_on(const TrackHere *here) {
	int count = 0;
	for (int i = 0; i < here->n; i++) {
		bool is_new = true;
		for (int k = 0; k < i; k++) is_new &= here->slots[k].line != here->slots[i].line;
		count += is_new;
	}
	return count;
}

/* The lines that come by a place, by the way they lie: how many ways there are, the one most lines lie on first. */
int tracks_by(const Rails *o, Node at, TrackHere out[MOST_WAYS_BY]) {
	TrackHere ways[MOST_WAYS_BY] = {{0}};
	for (int i = 0; i < o->line_count; i++) {
		const Running *line = &o->lines[i];
		for (int k = 0; k < line->places.n; k++) {
			if (line->places.v[k].c != at.c || line->places.v[k].r != at.r) continue;
			for (int step = k > 0 ? k - 1 : 0; step <= k && step < line->places.n - 1; step++) {
				TrackHere *here = &ways[line->ways[step] % o->half];
				const Slot slot = {i, (line->ways[step] < o->half ? line->slots[step] : -line->slots[step]) + 0.0};
				/* Under a marker a line may come in one place beside the others and go out another. */
				bool is_new = here->n < MOST_HERE;
				for (int j = 0; j < here->n; j++) is_new &= here->slots[j].line != i || here->slots[j].slot != slot.slot;
				if (!is_new) continue;
				int to = here->n++;
				for (; to > 0 && here->slots[to - 1].slot > slot.slot; to--) here->slots[to] = here->slots[to - 1];
				here->slots[to] = slot;
			}
		}
	}
	int count = 0;
	for (int way = 0; way < o->half; way++) {
		if (!ways[way].n) continue;
		ways[way].way = way;
		int to = count++;
		for (; to > 0 && lines_on(&out[to - 1]) < lines_on(&ways[way]); to--) out[to] = out[to - 1];
		out[to] = ways[way];
	}
	return count;
}

/* The lines of its tracks, each once and in order. */
static void name_lines(Station *s) {
	s->line_count = 0;
	for (int t = 0; t < s->track_count; t++)
		for (int i = 0; i < s->tracks[t].n; i++) {
			const int line = s->tracks[t].slots[i].line;
			int to = s->line_count;
			while (to > 0 && s->lines[to - 1] > line) to--;
			if (to > 0 && s->lines[to - 1] == line) continue;
			memmove(s->lines + to + 1, s->lines + to, (size_t)(s->line_count++ - to) * sizeof(int));
			s->lines[to] = line;
		}
}

static void add_meeting(Rails *o, Node at, bool is_placed) {
	Station *s = &o->stations[o->station_count];
	*s = (Station){.at = at, .is_met = true};
	s->track_count = tracks_by(o, at, s->tracks);
	name_lines(s);
	/* One that someone placed is there whatever goes by it, but a dealt one needs two lines. */
	o->station_count += s->line_count > (is_placed ? 0 : 1);
}

static void add_ends(Rails *o, Node at) {
	for (int i = 0; i < o->station_count; i++)
		if (rails_between(o, o->stations[i].at, at) == 0) return;
	Station *s = &o->stations[o->station_count++];
	*s = (Station){.at = at};
	TrackHere all[MOST_WAYS_BY];
	const int count = tracks_by(o, at, all);
	for (int t = 0; t < count; t++) {
		TrackHere *here = &s->tracks[s->track_count];
		*here = (TrackHere){.way = all[t].way};
		for (int i = 0; i < all[t].n; i++) {
			const LinePlan *plan = &o->lines[all[t].slots[i].line].plan;
			const Nodes places = o->lines[all[t].slots[i].line].places;
			if ((plan->ends_inside[0] && rails_between(o, places.v[0], at) == 0) || (plan->ends_inside[1] && rails_between(o, places.v[places.n - 1], at) == 0))
				here->slots[here->n++] = all[t].slots[i];
		}
		s->track_count += here->n > 0;
	}
	name_lines(s);
}

void rails_bundle(Rails *o) {
	Arena *arena = o->m->arena;
	find_tracks(o);
	const size_t many = (size_t)o->many, tracks = (size_t)o->track_count + 1;
	Bundling b = {.o = o, .is_marked = arena_alloc(arena, many), .marked = arena_alloc(arena, many * sizeof(int)),
		.orders = arena_alloc(arena, tracks * sizeof *b.orders), .firsts = arena_alloc(arena, tracks * sizeof(double)), .is_laid = arena_alloc(arena, tracks),
		.queue = arena_alloc(arena, tracks * sizeof(int))};
	int widest = 4;
	for (int i = 0; i < o->track_count; i++) widest = o->tracks[i].here.n > widest ? o->tracks[i].here.n : widest;
	b.furthest = (widest - 1) / 2.0;
	/* A dealt hub of one line isn't drawn, so nothing may change under it. */
	for (int i = 0; i < o->hub_count; i++) {
		int lines = o->hubs[i].is_placed * 2;
		for (int k = 0; k < o->line_count; k++) {
			bool is_by = false;
			for (int j = 0; j < o->lines[k].places.n && !is_by; j++) is_by = rails_between(o, o->lines[k].places.v[j], o->hubs[i].at) == 0;
			lines += is_by;
		}
		if (lines < 2) continue;
		mark(&b, rail_index(o, o->hubs[i].at));
	}
	const int hubs = b.marked_count;
	for (int place; (place = put_in_order(&b)) >= 0 || (place = lay_tracks(&b)) >= 0;) {
		if (b.is_marked[place]) break;
		mark(&b, place);
	}
	for (int t = 0; t < o->track_count; t++) {
		MetroTrack *track = &o->tracks[t];
		const MetroTrack was = *track;
		for (int rank = 0; rank < was.here.n; rank++) {
			const int own = b.orders[t][rank], line = was.here.slots[own].line;
			const double slot = b.firsts[t] + rank;
			track->here.slots[rank] = (Slot){line, slot};
			o->lines[line].slots[was.steps[own]] = slot * was.senses[own] + 0.0, o->lines[line].together[was.steps[own]] = was.here.n;
		}
	}
	o->made = arena_alloc(arena, (size_t)(b.marked_count + 1) * sizeof *o->made);
	int kept = hubs;
	for (int i = hubs; i < b.marked_count; i++) {
		if (is_near(o, kept, b.marked, b.marked[i])) continue;
		o->made[o->made_count++] = rail_node(o, b.marked[i]);
		b.marked[kept++] = b.marked[i];
	}
	o->stations = arena_alloc(arena, (size_t)(o->hub_count + o->made_count + o->line_count * 2 + 1) * sizeof *o->stations);
	for (int i = 0; i < o->hub_count; i++) add_meeting(o, o->hubs[i].at, o->hubs[i].is_placed);
	for (int i = 0; i < o->made_count; i++) add_meeting(o, o->made[i], false);
	for (int i = 0; i < o->line_count; i++)
		for (int side = 0; side < 2; side++)
			if (o->lines[i].plan.ends_inside[side]) add_ends(o, o->lines[i].places.v[side ? o->lines[i].places.n - 1 : 0]);
}

/* --- A line in px --- */

typedef struct {
	Vec spot;
	double round;
} Corner;

static Vec beside(Vec at, Vec heading, double off, double on) { return (Vec){at.x - heading.y * off + heading.x * on, at.y + heading.x * off + heading.y * on}; }

static Vec way_to(Vec from, Vec to, double *far) {
	const double x = to.x - from.x, y = to.y - from.y;
	*far = sqrt(x * x + y * y);
	if (*far == 0) *far = 1;
	return (Vec){x / *far, y / *far};
}

/* Its bends are rounded about the same middle as those of the lines beside it. */
void rail_course(const Rails *o, const Running *line, double pitch, Path *out) {
	Maker *m = o->m;
	const int steps = line->places.n - 1;
	/* How round a bend is at most, in steps, so that two of them fit between its turns. */
	const double roundest = o->own->corner_rounding * (o->ways == 4 ? 0.8 : o->ways == 6 ? 1 : 1.6) * o->step;
	Corner *corners = arena_alloc(m->arena, (size_t)(steps * 2 + 2) * sizeof *corners);
	int n = 0;
	Vec at = rail_at(o, line->places.v[0].c, line->places.v[0].r), before = {0, 0};
	double far;
	for (int i = 0; i <= steps; i++) {
		const Vec next = i < steps ? rail_at(o, line->places.v[i + 1].c, line->places.v[i + 1].r) : at, after = i < steps ? way_to(at, next, &far) : before;
		const double off = line->slots[i ? i - 1 : 0] * pitch, on = line->slots[i < steps ? i : steps - 1] * pitch;
		if (!i || i == steps) {
			corners[n++] = (Corner){beside(at, after, i ? off : on, 0), 0};
			before = after, at = next;
			continue;
		}
		const double turn = before.x * after.y - before.y * after.x;
		int marker = -1;
		for (int k = 0; off != on && k < o->station_count && marker < 0; k++)
			if (o->stations[k].is_met && rails_between(o, o->stations[k].at, line->places.v[i]) == 0) marker = o->stations[k].tracks[0].way;
		bool is_under = false;
		if (marker >= 0) {
			/* Where a line beside the track's middle meets the marker's own line: it changes places right under that, so nothing of it is seen. */
			const int8_t *step = o->lattice->steps[marker];
			const Vec by = way_to(at, rail_at(o, line->places.v[i].c + step[0], line->places.v[i].r + step[1]), &far), axis = {-by.y, by.x};
			const double in = before.x * axis.y - before.y * axis.x, across = after.x * axis.y - after.y * axis.x;
			is_under = fabs(in) >= 0.1 && fabs(across) >= 0.1;
			if (is_under) {
				corners[n++] = (Corner){{at.x + axis.x * (off / in), at.y + axis.y * (off / in)}, pitch * 0.2};
				corners[n++] = (Corner){{at.x + axis.x * (on / across), at.y + axis.y * (on / across)}, pitch * 0.2};
			}
		}
		if (!is_under && fabs(turn) < 1e-6) {
			if (off != on) {
				const double length = fmin(fabs(on - off) * 3, o->step * 0.8);
				/* It drifts over where there are fewer lines beside it, clear of those that come or go. */
				const int fewer = signum(line->together[i - 1] - line->together[i]);
				corners[n++] = (Corner){beside(at, before, off, length * (fewer - 1) / 2), pitch * 2};
				corners[n++] = (Corner){beside(at, after, on, length * (fewer + 1) / 2), pitch * 2};
			}
		} else if (!is_under) {
			const Vec a = beside(at, before, off, 0), b = beside(at, after, on, 0);
			const double along = ((b.x - a.x) * after.y - (b.y - a.y) * after.x) / turn;
			/* On the inner side of a bend the way round is shorter. */
			corners[n++] = (Corner){{a.x + before.x * along, a.y + before.y * along}, fmax(roundest - off * signum(turn), pitch * 0.4)};
		}
		before = after, at = next;
	}
	for (int i = 0; i < n; i++) {
		const Vec spot = corners[i].spot;
		if (!i || i == n - 1) {
			path_add(m, out, spot);
			continue;
		}
		double far_back, far_on;
		const Vec back = way_to(spot, corners[i - 1].spot, &far_back), on = way_to(spot, corners[i + 1].spot, &far_on);
		const double turned = M_PI - acos(between(back.x * on.x + back.y * on.y, -1, 1)), share = tan(turned / 2);
		if (share < 1e-6 || turned > 3) {
			path_add(m, out, spot);
			continue;
		}
		const double cut = fmin(fmin(corners[i].round * share, far_back / (i > 1 ? 2 : 1)), far_on / (i < n - 2 ? 2 : 1)), radius = cut / share;
		const int side = on.x * back.y - on.y * back.x < 0 ? -1 : 1;
		const Vec start = {spot.x + back.x * cut, spot.y + back.y * cut}, middle = {start.x + back.y * radius * side, start.y - back.x * radius * side};
		/* In pieces so short that it's within a fiftieth of a pixel of round. */
		const int pieces = (int)between(ceil(turned / (2 * acos(1 - fmin(0.02 / fmax(radius, 0.02), 1)))), 2, 60);
		for (int k = 0; k <= pieces; k++) {
			const double angle = turned * k * side / pieces, c = cos(angle), s = sin(angle), x = start.x - middle.x, y = start.y - middle.y;
			path_add(m, out, (Vec){middle.x + x * c - y * s, middle.y + x * s + y * c});
		}
	}
}

/* --- Stops --- */

/* Something a stretch ends at. A marker counts as a stop, and the rest lies between two. */
typedef struct {
	double by, share, room;
} Cut;

static bool is_station(const Rails *o, Node at) {
	for (int i = 0; i < o->station_count; i++)
		if (rails_between(o, o->stations[i].at, at) == 0) return true;
	return false;
}

static const MetroTrack *track_from(const Rails *o, Node at, int way) {
	if (at.c < 0 || at.r < 0 || at.c >= o->columns || at.r >= o->rows) return NULL;
	const int track = o->track_at[rail_index(o, at) * o->half + way];
	return track ? &o->tracks[track - 1] : NULL;
}

static Node stepped(const Rails *o, Node at, int way, int by) { return (Node){at.c + o->lattice->steps[way][0] * by, at.r + o->lattice->steps[way][1] * by}; }

/* The track straight on from one, or back from it, where the same lines go on along it. */
static const MetroTrack *onward(const Rails *o, const MetroTrack *track, int by) {
	const int way = track->here.way;
	const MetroTrack *next = track_from(o, stepped(o, track->from, way, by), way);
	if (!next || next->here.n != track->here.n || is_station(o, by > 0 ? next->from : track->from)) return NULL;
	for (int i = 0; i < track->here.n; i++)
		if (next->here.slots[i].line != track->here.slots[i].line || next->here.slots[i].slot != track->here.slots[i].slot) return NULL;
	return next;
}

static double reach_of(const TrackHere *here) { return fmax(fabs(here->slots[0].slot), fabs(here->slots[here->n - 1].slot)) + 0.5; }

static Cut end_at(const Rails *o, Node at, double by) {
	return is_station(o, at) ? (Cut){by, 1, 0.5 * o->step + o->room_pitch} : (Cut){by, 0.5, 0.8 * o->step};
}

/* As many as fit between two cuts, all as far apart and from what they lie between. */
static void spread_between(Rails *o, const MetroTrack *track, Vec start, Cut from, Cut to) {
	const double length = to.by - from.by, ends = from.share + to.share, hair = o->step * HAIR, wanted = 0.85 * o->step / o->own->station_share;
	const Vec on = o->headings[track->here.way];
	for (int many = (int)fmax(js_round(length / wanted + 1 - ends + HAIR), 1); many > 0; many--) {
		const double gap = length / (many - 1 + ends), room = o->step * (0.3 - HAIR);
		if (!(gap * from.share > from.room - hair && gap * to.share > to.room - hair)) continue;
		for (int i = 0; i < many; i++) {
			const Vec at = moved_by(start, on, from.by + gap * (from.share + i));
			if (at.x > room && at.x < o->m->w - room && at.y > room && at.y < o->m->h - room) o->stops[o->stop_count++] = (MetroStop){at, &track->here};
		}
		return;
	}
}

/* Where lines stop between interchanges: as far apart all along a stretch. */
void rails_stop(Rails *o) {
	if (o->own->station_share == 0) return;
	/* No two are nearer to each other than 0.6 of a step. */
	o->stops = arena_alloc(o->m->arena, (size_t)(o->track_count * 3 + 1) * sizeof *o->stops);
	for (int k = 0; k < o->many * o->half; k++) {
		const MetroTrack *first = o->track_at[k] ? &o->tracks[o->track_at[k] - 1] : NULL;
		if (!first || onward(o, first, -1)) continue;
		const int way = first->here.way;
		const Vec start = rail_at(o, first->from.c, first->from.r);
		const Node second = stepped(o, first->from, way, 1);
		const Vec next = rail_at(o, second.c, second.r);
		const double length = sqrt((next.x - start.x) * (next.x - start.x) + (next.y - start.y) * (next.y - start.y));
		Cut before = end_at(o, first->from, 0);
		double gone = 0;
		for (const MetroTrack *track = first, *on; track; track = on) {
			/* One slanting line crosses another between places. */
			const int8_t *step = o->lattice->steps[way];
			const MetroTrack *slanting = o->ways == 8 && way % 2 ? track_from(o, (Node){track->from.c + step[0], track->from.r}, 4 - way) : NULL;
			if (slanting) {
				const Cut cut = {gone + length / 2, 0.5, reach_of(&slanting->here) * o->room_pitch + 0.3 * o->step};
				spread_between(o, first, start, before, cut);
				before = cut;
			}
			gone += length;
			const Node to = stepped(o, track->from, way, 1);
			on = onward(o, track, 1);
			double reach = 0;
			for (int by = 0; by < o->half; by++)
				for (int side = 0; side < 2 && by != way; side++) {
					const MetroTrack *other = track_from(o, stepped(o, to, by, -side), by);
					if (other) reach = fmax(reach, reach_of(&other->here));
				}
			if (on && reach == 0) continue;
			const Cut cut = on ? (Cut){gone, 0.5, reach * o->room_pitch + 0.3 * o->step} : end_at(o, to, gone);
			spread_between(o, first, start, before, cut);
			before = cut;
		}
	}
}
