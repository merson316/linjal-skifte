#ifndef SASHIKO_H
#define SASHIKO_H
#include "basics.h"

/* What only Sashiko goes by (SashikoSchema in Linjal's schema.ts). Its lists have one of each from a seed, but
 * for its motifs, which has none: more are only in links. */
enum { SASHIKO_STYLES = 14, MOST_MOTIFS = 24 }; /* the motifs there are, in the order of its styles; and in a list */
enum ThreadColoring { THREAD_ONE, THREAD_PATCH, THREAD_MOTIF, THREAD_LINE, THREAD_BLEND };
enum SeamStyle { SEAM_NONE, SEAM_RUNNING, SEAM_WHIP, SEAM_CROSS };
enum StripeWay { STRIPE_MIXED, STRIPE_UPRIGHT, STRIPE_ACROSS };
typedef struct {
	char id[ID_ROOM];
	int motif;
	double share, scale, turn;
} SewnMotif;
typedef struct {
	char id[ID_ROOM];
	double row_count, inset, spacing, stitch_scale, thread_offset;
} Hem;
typedef struct {
	char id[ID_ROOM];
	enum SeamStyle style;
	double inset, stitch_scale, thread_offset;
} SeamSewing;
typedef struct {
	char id[ID_ROOM];
	enum StripeWay way;
	double share, spacing, thickness;
} StripedCloth;
typedef struct {
	char id[ID_ROOM];
	double count, size, fray_length;
} Mends; /* a lot of them, over those of the one before */
typedef struct {
	enum ThreadColoring thread_coloring;
	double stitch_length, stitch_gap, meeting_gap, strand_count, length_variation, wobble, slack, relief;
	double patch_count, patch_variation, crookedness, motif_count, turned_share, shade_variation, accent_share;
	double weave_strength, fade_strength, chalk_strength, unpicked_share;
	int motif_list_count, seam_count, hem_count, mends_count, stripes_count;
	SewnMotif motifs[MOST_MOTIFS];
	SeamSewing seams[MOST_LOTS];
	Hem hems[MOST_LOTS];
	Mends mends[MOST_LOTS];
	StripedCloth stripes[MOST_LOTS];
} Sashiko;

#endif
