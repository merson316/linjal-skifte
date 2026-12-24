#ifndef WEAVE_H
#define WEAVE_H
#include "basics.h"

/* What only Weave goes by (WeaveSchema in Linjal's schema.ts). */

/* Its styles, by their place in its list. All but cane and hexagonal are drafts: which strand is on top
 * wherever one that runs down (the warp) crosses one that runs across (the weft). */
enum WeaveStyle { WEAVE_TWILL, WEAVE_PLAIN, WEAVE_HERRINGBONE, WEAVE_DIAMOND, WEAVE_SATIN, WEAVE_BASKET, WEAVE_CANE,
	WEAVE_HEXAGONAL, WEAVE_OWN };
enum WeaveOrder { ORDER_SINGLE, ORDER_TURNS, ORDER_TARTAN, ORDER_CABIN, ORDER_MIXED, ORDER_FADE, ORDER_BLEND,
	ORDER_SAME, WEAVE_ORDERS }; /* the last only of the weft: as the warp */
enum WeaveStrands { STRANDS_BOTH, STRANDS_WARP, STRANDS_WEFT };
enum WeaveStreakColor { STREAK_NEXT, STREAK_LAST, STREAK_LIGHT };
enum WeaveShape { AREA_DOWN, AREA_ACROSS, AREA_SQUARES, AREA_CHECKS, AREA_DIAMONDS, AREA_BORDER };

#define MOST_OWN_STRANDS 16 /* each way, in a draft of one's own */
#define MOST_AREAS 12
#define MOST_STRIPES 64

/* What says how strands cross, along with a style. */
typedef struct {
	double over_count, under_count, twill_step, turn_every;
	bool leans_left;
	int own_rows;
	char own_draft[MOST_OWN_STRANDS][MOST_OWN_STRANDS + 1]; /* `1` where the strand that runs down is on top */
} WeaveDraft;

/* How a strand is spun. */
typedef struct {
	double roundness, gloss, fiber_count, end_roundness;
} WeaveSpun;

/* The lists' items start with their names. */
typedef struct {
	char id[ID_ROOM];
	enum WeaveStyle style;
	WeaveDraft draft;
	enum WeaveShape shape;
	double strand_count, spacing, offset;
} WeaveArea; /* a part of it woven another way */
typedef struct {
	char id[ID_ROOM];
	bool has_finish;
	double strand_count, color_number, width_scale; /* the background is colour 1 */
	WeaveSpun finish; /* its ends are the weave's */
} WeaveStripe; /* strands side by side that are alike */
typedef struct {
	char id[ID_ROOM];
	enum WeaveStrands strands;
	enum WeaveStreakColor color_from;
	double share, length, spacing, softness, speed;
} WeaveStreaks; /* stretches of another colour along some strands */
typedef struct {
	char id[ID_ROOM];
	double strength, width, angle, place;
} WeaveShine; /* a light that lies across it */
typedef struct {
	char id[ID_ROOM];
	enum WeaveStrands strands;
	double share, width_share, stray;
	WeaveSpun spun;
} WeaveFinish; /* some strands spun another way than the rest */

/* A seed gives one lot of streaks, one shine and one finish, and no areas or stripes: more are only in links. */
typedef struct {
	WeaveDraft draft;
	enum WeaveOrder warp_order, weft_order;
	bool splits_colors, mirrors_warp, mirrors_weft, tucks_under;
	double warp_run, weft_run, weft_scale, depth, depth_reach;
	WeaveSpun spun;
	int area_count, warp_stripe_count, weft_stripe_count, streaks_count, shine_count, finish_count;
	WeaveArea areas[MOST_AREAS];
	WeaveStripe warp_stripes[MOST_STRIPES], weft_stripes[MOST_STRIPES];
	WeaveStreaks streaks[MOST_LOTS];
	WeaveShine shines[MOST_LOTS];
	WeaveFinish finishes[MOST_LOTS];
} Weave;

#endif
