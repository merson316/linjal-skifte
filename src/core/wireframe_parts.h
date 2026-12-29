#ifndef WIREFRAME_PARTS_H
#define WIREFRAME_PARTS_H
#include <math.h>

#include "cards.h"
#include "scene_parts.h"
#include "throws.h"

/* What Wireframe's files share. */

/* A place in space: across, down as in the picture, and towards you. */
typedef struct {
	double v[3];
} Place;

/* Lists of corners, one after another: list `i` ends where `ends[i]` says. */
typedef struct {
	int *at, *ends;
	int count, used, room, ends_room;
} Corners;
#define LERP(a, b, t) ((a) + ((b) - (a)) * (t))
static inline int corners_from(const Corners *all, int i) { return i ? all->ends[i - 1] : 0; }

/* A thing as corners in space, the lines between them (one that ends where it began is closed) and the faces they're round, which hide
 * what's behind them. It's about two across, its middle at 0. */
typedef struct {
	Place *spots;
	int spot_count, spot_room;
	Corners ways, faces;
	bool is_closed; /* it has an inside nobody sees into, so only the faces turned this way hide anything */
	struct {
		double gone; /* how many of its rows have come past you, if they do */
		int again, rows, across; /* after so many it's the same again; and what they're made of */
		bool any, by_face; /* each line is round a face of its own */
	} rolls;
} Mesh;

/* What a thing is made by, besides its shape. */
typedef struct {
	int lines;
	double form, flow, seed;
} MadeBy;

/* Which corner has been seen, or which pair: `next` if it hasn't, which it then has. */
typedef struct {
	struct {
		int64_t key[3];
		int value;
	} *v;
	size_t room, used;
	Arena *arena;
} Known;
int known_as(Known *known, int64_t a, int64_t b, int64_t c, int next); /* -1 to only ask, and that's the answer if it hasn't */

typedef Place PlaceAt(const void *of, int row, int place);
enum { WRAPS_ROWS = 1, WRAPS_ACROSS = 2 };
void corners_add(Arena *arena, Corners *to, int corner);
void corners_end(Arena *arena, Corners *to);
Mesh mesh_grid(Arena *arena, int rows, int across, PlaceAt *at, const void *of, int wraps);
void mesh_join(Arena *arena, Mesh *to, const Mesh *more); /* closed only if both are */
Mesh mesh_weld(Arena *arena, const Mesh *mesh);
Mesh wire_shape(Arena *arena, enum WireShape shape, MadeBy by);

Place place_unit(Place a);
double place_long(Place a); /* 1 if it's nothing */
Place place_between(Place a, Place b, double t);
double place_dot(Place a, Place b);
Place face_normal(const int *face, int count, const Place *spots);

int wire_deal(const Pattern *p, double wide, WireThing *out); /* `wide` times as wide as tall */

/* A place as it's seen: across, down, and 1 over how far away it is. Lines and faces are straight in those. */
typedef struct {
	double least_x, least_y, most_x, most_y, clearly;
	int *first, *next, *faces, cells_used, cells_room, *asked, question, count, room;
	double *flat;
	Arena *arena;
	Vec *found;
	int found_count, found_room;
	double work; /* faces looked at: past a limit that only a link comes to, nothing more is hidden */
} Hiding;
void hiding_add(Hiding *h, Place a, Place b, Place c);
void hiding_ready(Hiding *h);
int hidden_in(Hiding *h, Place from, Place to); /* how many parts of a line are hidden: in `found`, in order, as shares of the way along it */
bool is_hidden(Hiding *h, Place spot);

#endif
