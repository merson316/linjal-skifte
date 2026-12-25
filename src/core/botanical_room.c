#include <string.h>

#include "botanical_parts.h"

/* Where Botanical's plants find room, Linjal's patternGrowth.ts: every stem, leaf and flower stands in it as a few circles,
 * what's to grow asks how hard it would press on what's there, and the widest bare place left is found at once. On a picture
 * that goes round its edges the room does too, so what stands across an edge is in the way on the far side. */

void *room_for(Arena *arena, void *list, int count, int *room, size_t each) {
	if (count < *room) return list;
	*room = *room ? *room * 2 : 16;
	void *grown = arena_alloc(arena, (size_t)*room * each);
	if (count) memcpy(grown, list, (size_t)count * each);
	return grown;
}

enum { MOST_SQUARES = 9000, ROOM_MARGIN = 8 };

static Vec square_middle(const Room *room, int i) {
	return (Vec){(i % room->columns + 0.5) * room->across, (i / room->columns + 0.5) * room->down};
}

Room room_make(Arena *arena, double w, double h, double scale, bool goes_round, Allowed allowed, void *context) {
	Room room = {.arena = arena, .w = w, .h = h, .bucket = fmax(scale * 0.3, 4), .pad = scale * 1.6, .most = scale * 1.15, .goes_round = goes_round};
	const double grain = fmax(fmax(scale * 0.14, sqrt(w * h / MOST_SQUARES)), 1);
	room.columns = (int)fmax(ceil(w / grain), 1);
	room.rows = (int)fmax(ceil(h / grain), 1);
	room.across = w / room.columns;
	room.down = h / room.rows;
	room.bare = arena_alloc(arena, (size_t)room.columns * room.rows * sizeof(double));
	for (int i = 0; i < room.columns * room.rows; i++)
		room.bare[i] = allowed ? fmin(allowed(context, square_middle(&room, i)), room.most) : room.most;
	/* What's further out than this is kept with what's at its edge: whoever looks there sees more than was asked for. */
	room.wide = (int)(w / room.bucket) + 1 + 2 * ROOM_MARGIN;
	room.high = (int)(h / room.bucket) + 1 + 2 * ROOM_MARGIN;
	room.heads = arena_alloc(arena, (size_t)room.wide * room.high * sizeof(int));
	room.tails = arena_alloc(arena, (size_t)room.wide * room.high * sizeof(int));
	return room;
}

Copies copies_shown(double w, double h, Box bounds, double pad) {
	const double left = -bounds.max_x - pad, right = w - bounds.min_x + pad, top = -bounds.max_y - pad, bottom = h - bounds.min_y + pad;
	Copies c = {(int)floor(left / w), (int)ceil(right / w), (int)floor(top / h), (int)ceil(bottom / h)};
	while (w * c.from_i < left) c.from_i++;
	while (w * c.to_i > right) c.to_i--;
	while (h * c.from_j < top) c.from_j++;
	while (h * c.to_j > bottom) c.to_j--;
	return c;
}

static Copies copies_of(const Room *room, Vec at, double r) {
	return room->goes_round ? copies_shown(room->w, room->h, (Box){at.x - r, at.y - r, at.x + r, at.y + r}, room->pad) : (Copies){0};
}

/* The small squares no further than `reach` from a place are made less bare: as far as they're from what's `r` round it
 * or, if it's closed, not at all. */
static void less_bare(Room *room, Vec at, double reach, double r, bool closes) {
	const int from_column = (int)clamp(floor((at.x - reach) / room->across), 0, room->columns), to_column = (int)clamp(ceil((at.x + reach) / room->across), -1, room->columns - 1);
	const int from_row = (int)clamp(floor((at.y - reach) / room->down), 0, room->rows), to_row = (int)clamp(ceil((at.y + reach) / room->down), -1, room->rows - 1);
	for (int row = from_row; row <= to_row; row++) {
		const double dy = (row + 0.5) * room->down - at.y;
		for (int column = from_column; column <= to_column; column++) {
			const double dx = (column + 0.5) * room->across - at.x, squared = dx * dx + dy * dy;
			double *bare = &room->bare[row * room->columns + column];
			if (closes) {
				if (squared < reach * reach) *bare = fmin(*bare, 0);
				continue;
			}
			/* Asked without a root, since hardly any of them comes nearer than what's there. */
			const double least = *bare + r;
			if (least > 0 && squared < least * least) *bare = sqrt(squared) - r;
		}
	}
}

static int bucket_at(const Room *room, double x, int count) { return (int)clamp(floor(x / room->bucket) + ROOM_MARGIN, 0, count - 1); }

void room_add(Room *room, Round round, int owner, int spot) {
	const Copies c = copies_of(room, round.at, round.r);
	const double cover = round.cover > 0 ? round.cover : round.r;
	for (int j = c.from_j; j <= c.to_j; j++) {
		for (int i = c.from_i; i <= c.to_i; i++) {
			const Vec at = {round.at.x + room->w * i, round.at.y + room->h * j};
			room->stood = room_for(room->arena, room->stood, room->stood_count, &room->stood_room, sizeof *room->stood);
			room->stood[room->stood_count++] = (Stood){at, round.r, cover, owner, spot};
			/* In every square it reaches into, so whoever asks looks no further than their own reach. */
			const int to_x = bucket_at(room, at.x + cover, room->wide), to_y = bucket_at(room, at.y + cover, room->high);
			for (int x = bucket_at(room, at.x - cover, room->wide); x <= to_x; x++) {
				for (int y = bucket_at(room, at.y - cover, room->high); y <= to_y; y++) {
					const int square = x * room->high + y;
					room->nodes = room_for(room->arena, room->nodes, room->node_count, &room->node_room, sizeof *room->nodes);
					room->nodes[room->node_count++] = (struct Node){room->stood_count - 1, 0};
					/* Counted from 1, as 0 is none. */
					if (room->heads[square]) room->nodes[room->tails[square] - 1].next = room->node_count;
					else room->heads[square] = room->node_count;
					room->tails[square] = room->node_count;
				}
			}
			less_bare(room, at, round.r + room->most, round.r, false);
		}
	}
}

static double into_tile(double x, double side) { return side * -floor(x / side + 1e-7) + 0.0; }

Near room_near(const Room *room, Vec at, double reach) {
	Near near = {.room = room, .at = at};
	if (room->goes_round) {
		near.by = (Vec){into_tile(at.x, room->w), into_tile(at.y, room->h)};
		near.at = (Vec){at.x + near.by.x, at.y + near.by.y};
	}
	near.i = bucket_at(room, near.at.x - reach, room->wide);
	near.to_i = bucket_at(room, near.at.x + reach, room->wide);
	near.from_j = near.j = bucket_at(room, near.at.y - reach, room->high);
	near.to_j = bucket_at(room, near.at.y + reach, room->high);
	near.node = room->heads[near.i * room->high + near.j];
	return near;
}

const Stood *near_next(Near *near, double *off) {
	const Room *room = near->room;
	while (!near->node) {
		if (++near->j > near->to_j) {
			near->j = near->from_j;
			if (++near->i > near->to_i) return NULL;
		}
		near->node = room->heads[near->i * room->high + near->j];
	}
	const struct Node *node = &room->nodes[near->node - 1];
	const Stood *stood = &room->stood[node->stood];
	near->node = node->next;
	*off = hypot(stood->at.x - near->at.x, stood->at.y - near->at.y) - stood->r;
	return stood;
}

Vec room_barest(const Room *room, double *reach) {
	int best = 0;
	for (int i = 1; i < room->columns * room->rows; i++)
		if (room->bare[i] > room->bare[best] + HAIR) best = i;
	*reach = room->bare[best];
	return square_middle(room, best);
}

void room_close(Room *room, Vec at, double reach) {
	const Copies c = copies_of(room, at, reach);
	for (int j = c.from_j; j <= c.to_j; j++)
		for (int i = c.from_i; i <= c.to_i; i++) less_bare(room, (Vec){at.x + room->w * i, at.y + room->h * j}, reach, 0, true);
}

/* --- Lines of spots --- */

Places arched_to(Arena *arena, Vec from, double heading, Vec to, double pull, double step) {
	const double far = distance(from, to);
	const Vec bow = {from.x + cos(heading) * far * pull, from.y + sin(heading) * far * pull};
	const int count = (int)clamp(ceil(far * 1.1 / step), 4, 60);
	Places spots = {arena_alloc(arena, (size_t)(count + 1) * sizeof(Vec)), count + 1};
	for (int i = 0; i <= count; i++) {
		const double t = (double)i / count;
		spots.v[i] = lerp_vec(lerp_vec(from, bow, t), lerp_vec(bow, to, t), t);
	}
	return spots;
}

double way_along(Places spots, int i) {
	const Vec a = spots.v[i > 0 ? i - 1 : 0], b = spots.v[i + 1 < spots.n ? i + 1 : spots.n - 1];
	return atan2(b.y - a.y, b.x - a.x);
}

double length_of_spots(Places spots) {
	double sum = 0;
	for (int i = 1; i < spots.n; i++) sum += distance(spots.v[i], spots.v[i - 1]);
	return sum;
}
