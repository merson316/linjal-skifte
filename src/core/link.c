#include "link.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crop.h"
#include "kinds.h"
#include "num.h"
#include "own.h"
#include "raster.h"

#define PAGE "https://linjal.app/patterns#"
#define SIDE_MOST 4096 /* of a picture on that page */

/* Linjal's own names (PatternSchema in its schema.ts). */
static const char *const COLORINGS[] = {"gradient", "palette", "facets", "tiled"};
static const char *const SHAPES[] = {"linear", "radial", "conic", "spiral"};
static const char *const LINES[] = {"solid", "dashed", "dotted"};
static const char *const MARKS[] = {"mixed", "strip", "circle", "square", "diamond", "triangle",
	"hexagon", "star", "cross", "ring", "dash", "split", "half"};
static const char *const ENDS[] = {"auto", "round", "square", "flat"};
static const char *const SIDES[] = {"center", "inside", "outside"};

/* Base64 in the letters that a link can hold, without the padding. */
static bool put_base64(const char *text, char *out, size_t room) {
	static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
	size_t length = strlen(text), at = 0;
	if ((length * 4 + 2) / 3 >= room) return false;
	for (size_t i = 0; i < length; i += 3) {
		size_t left = length - i;
		uint32_t bits = (uint32_t)(uint8_t)text[i] << 16;
		if (left > 1) bits |= (uint32_t)(uint8_t)text[i + 1] << 8;
		if (left > 2) bits |= (uint8_t)text[i + 2];
		for (size_t k = 0; k < (left > 2 ? 4 : left + 1); k++)
			out[at++] = LETTERS[bits >> (18 - 6 * k) & 63];
	}
	out[at] = 0;
	return true;
}

/* --- Reading one --- */

#define JSON_MOST 40000 /* letters of a link's pattern, a grid of them included */
#define COUNT_MOST 800 /* as far as Linjal's own slider goes */
#define DEPTH_MOST 16

static void spaces(Reader *r) {
	while (*r->at == ' ' || *r->at == '\t' || *r->at == '\n' || *r->at == '\r') r->at++;
}

bool next_is(Reader *r, char c) {
	spaces(r);
	if (*r->at != c) return false;
	r->at++;
	return true;
}

/* A string, kept if there's room: what doesn't fit is cut short. */
bool read_string(Reader *r, char *out, size_t room) {
	if (!next_is(r, '"')) return false;
	size_t length = 0;
	while (*r->at && *r->at != '"') {
		char c = *r->at++;
		if (c == '\\') {
			c = *r->at++;
			if (c == 'u') {
				for (int i = 0; i < 4; i++)
					if (!isxdigit((unsigned char)*r->at++)) return false;
				c = '?';
			} else if (!c) return false;
		}
		if (out && length + 1 < room) out[length++] = c;
	}
	if (out && room) out[length] = 0;
	return *r->at++ == '"';
}

bool read_number(Reader *r, double *value) {
	spaces(r);
	char *end;
	*value = number_at(r->at, &end);
	if (end == r->at || !isfinite(*value)) return false;
	r->at = end;
	return true;
}

bool read_word(Reader *r, const char *word) {
	spaces(r);
	size_t length = strlen(word);
	if (strncmp(r->at, word, length) != 0) return false;
	r->at += length;
	return true;
}

static bool skip_value(Reader *r) {
	spaces(r);
	char c = *r->at;
	if (c == '"') return read_string(r, NULL, 0);
	if (c == 't') return read_word(r, "true");
	if (c == 'f') return read_word(r, "false");
	if (c == 'n') return read_word(r, "null");
	if (c != '{' && c != '[') {
		double unused;
		return read_number(r, &unused);
	}
	if (++r->depth > DEPTH_MOST) return false;
	r->at++;
	char close = c == '{' ? '}' : ']';
	if (!next_is(r, close)) {
		do {
			if (c == '{' && !(read_string(r, NULL, 0) && next_is(r, ':'))) return false;
			if (!skip_value(r)) return false;
		} while (next_is(r, ','));
		if (!next_is(r, close)) return false;
	}
	r->depth--;
	return true;
}

bool read_object(Reader *r, Members *m) {
	m->count = 0;
	if (!next_is(r, '{')) return false;
	if (next_is(r, '}')) return true;
	do {
		char name[NAME_ROOM];
		if (!read_string(r, name, sizeof name) || !next_is(r, ':')) return false;
		spaces(r);
		if (m->count < KEYS_MOST) {
			strcpy(m->names[m->count], name);
			m->values[m->count++] = r->at;
		}
		if (!skip_value(r)) return false;
	} while (next_is(r, ','));
	return next_is(r, '}');
}

/* Where a member's value starts, if it's there. */
bool member(const Members *m, const char *name, Reader *r) {
	for (int i = 0; i < m->count; i++)
		if (strcmp(m->names[i], name) == 0) {
			*r = (Reader){m->values[i], 0};
			return true;
		}
	return false;
}

/* A number from least to most, if it's there; false if it's something else. */
bool number_of(const Members *m, const char *name, double least, double most, double *value) {
	Reader r;
	if (!member(m, name, &r)) return true;
	return read_number(&r, value) && *value >= least && *value <= most;
}

/* One of the names given: read, not a name, or one Skifte doesn't know (newer). */
enum LinkRead name_of(const Members *m, const char *name, const char *const *names, int count, int *value) {
	Reader r;
	char text[24];
	if (!member(m, name, &r)) return LINK_READ;
	if (!read_string(&r, text, sizeof text)) return LINK_NOT;
	for (int i = 0; i < count; i++)
		if (strcmp(text, names[i]) == 0) {
			*value = i;
			return LINK_READ;
		}
	return LINK_NEWER;
}

bool color_of(const char *text, Rgba *color) {
	size_t length = strlen(text);
	if (text[0] != '#' || (length != 4 && length != 7 && length != 9)) return false;
	for (size_t i = 1; i < length; i++)
		if (!isxdigit((unsigned char)text[i])) return false;
	unsigned long rgb = strtoul(text + 1, NULL, 16);
	if (length == 4)
		rgb = (rgb >> 8 & 15) * 0x110000 + (rgb >> 4 & 15) * 0x1100 + (rgb & 15) * 0x11;
	if (length == 9) rgb >>= 8;
	*color = (Rgba){(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255};
	return true;
}

static bool colors_of(const Members *m, Pattern *p) {
	Reader r;
	if (!member(m, "colors", &r)) return true;
	if (!next_is(&r, '[')) return false;
	p->color_count = 0;
	do {
		char text[16];
		Rgba color;
		if (!read_string(&r, text, sizeof text) || !color_of(text, &color)) return false;
		if (p->color_count < MOST_COLORS) p->colors[p->color_count++] = color;
	} while (next_is(&r, ','));
	return next_is(&r, ']');
}

/* Only how they compare counts: whole numbers stay as they are, others are made so. */
static bool shares_of(const Members *m, Pattern *p, bool *any) {
	Reader r;
	*any = member(m, "colorShares", &r);
	if (!*any) return true;
	double shares[12], most = 0;
	int count = 0;
	bool whole = true;
	if (!next_is(&r, '[')) return false;
	if (!next_is(&r, ']')) {
		do {
			double share;
			if (count == 12 || !read_number(&r, &share) || share < 0 || share > 100) return false;
			whole &= share == (int)share;
			if (share > most && count < p->color_count) most = share;
			shares[count++] = share;
		} while (next_is(&r, ','));
		if (!next_is(&r, ']')) return false;
	}
	p->share_count = count ? p->color_count : 0;
	if (count < p->color_count && most < 1) most = 1; /* what those without one have */
	for (int i = 0; i < p->share_count; i++) {
		double share = i < count ? shares[i] : 1;
		p->shares[i] = (uint8_t)(whole ? share : most > 0 ? share / most * 250 + 0.5 : 1);
	}
	return true;
}

/* The numbers that only one kind has, each kept as it is if it isn't said. */
bool own_of(const Members *m, const OwnGroup *group, void *held) {
	for (int i = 0; i < group->count; i++) {
		const Own *own = &group->own[i];
		double *value = own_at(held, own);
		if (!number_of(m, own->name, own->least, own->most, value) || (own->whole && *value != floor(*value))) return false;
	}
	return true;
}

bool flag_of(const Members *m, const char *name, bool *value) {
	Reader r;
	if (!member(m, name, &r)) return true;
	*value = read_word(&r, "true");
	return *value || read_word(&r, "false");
}

bool color_or_none(const Members *m, const char *name, Rgba *color) {
	Reader from;
	char text[16];
	if (!member(m, name, &from)) return true;
	*color = (Rgba){0};
	return read_word(&from, "null") || (read_string(&from, text, sizeof text) && color_of(text, color));
}

bool id_is_one(const char *id) {
	size_t length = strlen(id);
	/* It's written into Skifte's own links again. */
	for (size_t i = 0; i < length; i++)
		if (!isalnum((unsigned char)id[i]) && id[i] != '-' && id[i] != '_') return false;
	return length && length < ID_ROOM;
}

/* The next object of a list, with its name: LINK_READ if there's one, `*more` false at the end. */
bool next_item(Reader *r, bool first, Members *m, char id[ID_ROOM], bool *more) {
	*more = false;
	if (first ? next_is(r, ']') : !next_is(r, ',')) return first || next_is(r, ']');
	Reader name;
	char text[ID_ROOM + 1];
	*more = read_object(r, m) && member(m, "id", &name) && read_string(&name, text, sizeof text) && id_is_one(text);
	strcpy(id, *more ? text : "");
	return *more;
}

static enum LinkRead list_from(const Members *m, const OwnList *list, void *holder) {
	Reader r;
	Members item;
	if (!member(m, list->name, &r)) return LINK_READ;
	if (!next_is(&r, '[')) return LINK_NOT;
	char id[ID_ROOM], *items = (char *)holder + list->items;
	int count = 0;
	bool more, read = next_item(&r, true, &item, id, &more);
	for (; read && more; read = next_item(&r, false, &item, id, &more)) {
		if (count == list->most) return LINK_NOT;
		for (int i = 0; i < count; i++)
			if (strcmp(items + (size_t)i * list->each, id) == 0) return LINK_NOT;
		char *held = items + (size_t)count++ * list->each;
		memcpy(held, list->usual, list->each);
		strcpy(held, id);
		if (list->choice) {
			enum LinkRead known = name_of(&item, list->choice, list->names, list->name_count, (int *)(held + list->choice_at));
			if (known != LINK_READ) return known;
		}
		if (!own_of(&item, &list->numbers, held)) return LINK_NOT;
		if (list->placed_at && !flag_of(&item, list->flag ? list->flag : "isPlaced", (bool *)(held + list->placed_at))) return LINK_NOT;
	}
	*(int *)((char *)holder + list->count) = count;
	return read ? LINK_READ : LINK_NOT;
}

enum LinkRead lists_from(const Members *m, const OwnList *lists, int count, void *held) {
	enum LinkRead read = LINK_READ;
	for (int i = 0; i < count && read == LINK_READ; i++) read = list_from(m, &lists[i], held);
	return read;
}

enum LinkRead list_choice_from(const Members *m, const OwnList *list, void *holder, const char *name, size_t at, const char *const *names, int count) {
	Reader r;
	Members item;
	char id[ID_ROOM];
	bool more;
	enum LinkRead read = LINK_READ;
	if (!member(m, list->name, &r) || !next_is(&r, '[')) return read;
	for (int i = 0; i < *(int *)((char *)holder + list->count) && read == LINK_READ; i++) {
		next_item(&r, i == 0, &item, id, &more);
		read = name_of(&item, name, names, count, (int *)((char *)holder + list->items + (size_t)i * list->each + at));
	}
	return read;
}

/* What only a heat map has. Skifte refuses what Linjal would. */
static enum LinkRead heat_from(const Members *top, Heat *heat) {
	Reader r;
	Members m, item;
	if (!member(top, "heat", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_HEAT, heat) || !own_of(&m, &OWN_HEAT_PULSE, heat)) return LINK_NOT;
	const char *const lists[] = {"grounds", "specks", "points", "connections"};
	const int mosts[] = {MOST_LOTS, MOST_LOTS, MOST_HOTSPOTS, MOST_CONNECTIONS};
	int *const counts[] = {&heat->ground_count, &heat->specks_count, &heat->point_count, &heat->connection_count};
	for (int list = 0; list < 4; list++) {
		if (!member(&m, lists[list], &r)) continue;
		if (!next_is(&r, '[')) return LINK_NOT;
		*counts[list] = 0;
		char id[ID_ROOM];
		bool more, read = next_item(&r, true, &item, id, &more);
		for (; read && more; read = next_item(&r, false, &item, id, &more)) {
			int at = *counts[list], named = 0;
			if (at == mosts[list]) return LINK_NOT;
			for (int i = 0; i < at; i++) {
				const char *other = list == 0 ? heat->grounds[i].id : list == 1 ? heat->specks[i].id :
					list == 2 ? heat->points[i].id : heat->connections[i].id;
				if (strcmp(other, id) == 0) return LINK_NOT;
			}
			if (list == 0) {
				HeatGround *ground = &heat->grounds[at];
				*ground = ground_default();
				strcpy(ground->id, id);
				named = (int)ground->style;
				enum LinkRead style = name_of(&item, "style", GROUND_NAMES, 4, &named);
				if (style != LINK_READ) return style;
				ground->style = (enum Ground)named;
				if (!own_of(&item, &OWN_GROUND, ground)) return LINK_NOT;
			} else if (list == 1) {
				heat->specks[at] = specks_default();
				strcpy(heat->specks[at].id, id);
				if (!own_of(&item, &OWN_SPECKS, &heat->specks[at])) return LINK_NOT;
			} else if (list == 2) {
				heat->points[at] = hotspot_default();
				strcpy(heat->points[at].id, id);
				if (!own_of(&item, &OWN_POINT, &heat->points[at])) return LINK_NOT;
			} else {
				HeatConnection *one = &heat->connections[at];
				*one = connection_default();
				strcpy(one->id, id);
				named = (int)one->route;
				enum LinkRead route = name_of(&item, "route", ROUTE_NAMES, 4, &named);
				if (route != LINK_READ) return route;
				one->route = (enum Route)named;
				if (!own_of(&item, &OWN_CONNECTION, one) || !flag_of(&item, "isInStep", &one->in_step)) return LINK_NOT;
				Reader stops;
				if (!member(&item, "pointIds", &stops) || !next_is(&stops, '[')) return LINK_NOT;
				for (bool first = true; !next_is(&stops, ']'); first = false) {
					char stop[ID_ROOM];
					if ((!first && !next_is(&stops, ',')) || !read_string(&stops, stop, sizeof stop)) return LINK_NOT;
					/* A hotspot that's gone is passed over. */
					for (int i = 0; i < heat->point_count && one->stop_count < MOST_HOTSPOTS; i++)
						if (strcmp(heat->points[i].id, stop) == 0) {
							one->stops[one->stop_count++] = (uint8_t)i;
							break;
						}
				}
			}
			++*counts[list];
		}
		if (!read) return LINK_NOT;
	}
	return LINK_READ;
}

static enum LinkRead dither_from(const Members *top, Dither *dither) {
	Reader r;
	Members m;
	if (!member(top, "dither", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_DITHER, dither) || !flag_of(&m, "inverts", &dither->inverts))
		return LINK_NOT;
	int method = (int)dither->method;
	enum LinkRead read = name_of(&m, "method", METHOD_NAMES, 9, &method);
	dither->method = (enum Method)method;
	return read;
}

/* What only Nu Industrial has. */
static enum LinkRead industrial_from(const Members *top, Industrial *n) {
	Reader r;
	Members m, item;
	if (!member(top, "nuIndustrial", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_INDUSTRIAL, n)) return LINK_NOT;
	int composition = (int)n->composition, set = (int)n->icon_set, style = (int)n->icon_style, corners = (int)n->corner_style;
	const enum LinkRead names[] = {name_of(&m, "composition", COMPOSITION_NAMES, COMPOSITIONS, &composition),
		name_of(&m, "iconSet", ICON_SET_NAMES, 4, &set), name_of(&m, "iconStyle", ICON_STYLE_NAMES, 4, &style),
		name_of(&m, "cornerStyle", CORNERS_NAMES, 3, &corners)};
	for (int i = 0; i < 4; i++)
		if (names[i] != LINK_READ) return names[i];
	n->composition = (enum Composition)composition;
	n->icon_set = (enum IconSet)set;
	n->icon_style = (enum IconStyle)style;
	n->corner_style = (enum Corners)corners;
	for (int list = 0; list < 2; list++) {
		if (!member(&m, list ? "grids" : "heroes", &r)) continue;
		if (!next_is(&r, '[')) return LINK_NOT;
		int count = 0;
		char id[ID_ROOM];
		bool more, read = next_item(&r, true, &item, id, &more);
		for (; read && more; read = next_item(&r, false, &item, id, &more)) {
			if (count == MOST_LOTS) return LINK_NOT;
			for (int i = 0; i < count; i++)
				if (strcmp(list ? n->guides[i].id : n->heroes[i].id, id) == 0) return LINK_NOT;
			if (list) {
				Guide *guide = &n->guides[count++];
				*guide = guide_default();
				strcpy(guide->id, id);
				int named = (int)guide->style;
				enum LinkRead known = name_of(&item, "style", GUIDES_NAMES, 5, &named);
				if (known != LINK_READ) return known;
				guide->style = (enum Guides)named;
				if (!own_of(&item, &OWN_GUIDE, guide)) return LINK_NOT;
			} else {
				Hero *hero = &n->heroes[count++];
				*hero = hero_default();
				strcpy(hero->id, id);
				int named = (int)hero->subject;
				enum LinkRead known = name_of(&item, "subject", SUBJECT_NAMES, 6, &named);
				if (known != LINK_READ) return known;
				hero->subject = (enum Subject)named;
				if (!own_of(&item, &OWN_HERO, hero) || !flag_of(&item, "hasCallouts", &hero->has_callouts)) return LINK_NOT;
			}
		}
		if (!read) return LINK_NOT;
		if (list) n->guide_count = count;
		else n->hero_count = count;
	}
	return LINK_READ;
}

#define CROP_PART(name, field, least, most) {name, offsetof(Crop, field), least, most, 0, 0, 1, 1, 0, false}
static const Own CROP[] = {CROP_PART("zoom", zoom, 1, 8), CROP_PART("x", x, 0, 1), CROP_PART("y", y, 0, 1),
	CROP_PART("rotation", rotation, -1e300, 1e300)};
static const OwnGroup OWN_CROP = {"crop.", CROP, 4};

/* How it's finished: its lines, and where it is as it moves. */
static enum LinkRead finish_from(const Members *m, Finish *f) {
	int ends = (int)f->ends, side = (int)f->side;
	enum LinkRead read = name_of(m, "lineEnds", ENDS, 4, &ends);
	if (read == LINK_READ) read = name_of(m, "linePosition", SIDES, 3, &side);
	if (read != LINK_READ) return read;
	f->ends = (enum Ends)ends;
	f->side = (enum Side)side;
	double heavy = f->heavy_every;
	Reader r;
	char color[16];
	if (member(m, "lineColor", &r) && !read_word(&r, "null")) {
		if (!read_string(&r, color, sizeof color) || !color_of(color, &f->line_color)) return LINK_NOT;
		f->has_line_color = true;
	}
	if (!number_of(m, "lineOpacity", 0, 1, &f->line_opacity) || !number_of(m, "heavyLineEvery", 0, 10, &heavy) ||
		!number_of(m, "lineGapScale", 0.25, 4, &f->gap_scale) || !number_of(m, "lineDashScale", 0.25, 4, &f->dash_scale) ||
		!number_of(m, "lineDashOffset", -100, 100, &f->dash_offset) || !number_of(m, "colorOffset", -100, 100, &f->color_offset) ||
		!number_of(m, "fieldShift", -100, 100, &f->field_shift) || !number_of(m, "fieldShiftReach", 0.02, 2, &f->field_reach) ||
		!number_of(m, "flowShift", -100, 100, &f->flow_shift) || !number_of(m, "shadeStrength", 0, 3, &f->shade_strength) ||
		heavy != floor(heavy))
		return LINK_NOT;
	f->heavy_every = (int)heavy;
	return LINK_READ;
}

static enum LinkRead pattern_from(const Members *m, int version, Pattern *p) {
	/* What Linjal takes when it isn't said (DEFAULT_PATTERN in its patterns.ts). */
	*p = (Pattern){.kind = K_TRIANGLES, .size = 40, .stray = 0.5, .count = 5, .height = 0.5, .angle = 45,
		.line_width = 1, .center_x = 0.5, .center_y = 0.5, .seed = 1, .set = SET_LINK, .color_count = 4,
		.colors = {{0x1d, 0x1b, 0x4b, 255}, {0x7a, 0x3c, 0xff, 255}, {0xff, 0x3d, 0x81, 255}, {0xff, 0xc5, 0x3d, 255}},
		.finish = USUAL_FINISH, .swell_scale = 1};
	int kind = 0, coloring = 0, shape = 0, line = 0, mark = 0;
	const char *kinds[KIND_COUNT];
	for (int i = 0; i < KIND_COUNT; i++) kinds[i] = KINDS[i].id;
	double count = 5, seed = 1, center[2] = {0.5, 0.5};
	bool shared;
	const enum LinkRead names[] = {name_of(m, "kind", kinds, KIND_COUNT, &kind),
		name_of(m, "coloring", COLORINGS, 4, &coloring), name_of(m, "gradientShape", SHAPES, 4, &shape),
		name_of(m, "lineStyle", LINES, 3, &line), name_of(m, "markShape", MARKS, 13, &mark)};
	bool newer = false;
	for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
		if (names[i] == LINK_NOT) return LINK_NOT;
		newer |= names[i] == LINK_NEWER;
	}
	if (newer) return LINK_NEWER;
	p->kind = (enum Kind)kind;
	own_default(p);
	enum LinkRead own = finish_from(m, &p->finish);
	if (own == LINK_READ && kind == K_HEATMAP) own = heat_from(m, &p->heat);
	if (own == LINK_READ && kind == K_DITHER) own = dither_from(m, &p->dither);
	if (own == LINK_READ && kind == K_INDUSTRIAL) own = industrial_from(m, &p->industrial);
	if (own != LINK_READ) return own;
	Reader r;
	Members crop, truchet;
	if (kind == K_TRUCHET && member(m, "truchet", &r) && !(read_object(&r, &truchet) && number_of(&truchet, "swell", 0, 1, &p->swell) &&
		number_of(&truchet, "swellScale", 0.3, 3, &p->swell_scale)))
		return LINK_NOT;
	p->crop = (Crop){1, 0.5, 0.5, 0};
	if (member(m, "crop", &r) && !(read_object(&r, &crop) && own_of(&crop, &OWN_CROP, &p->crop))) return LINK_NOT;
	p->crop.rotation = fmod(p->crop.rotation, 360);
	if (!number_of(m, "size", 1, 1e9, &p->size) ||
		!number_of(m, "stray", 0, 1, &p->stray) || !number_of(m, "count", 1, 1e9, &count) ||
		!number_of(m, "height", 0, 1, &p->height) || !number_of(m, "angle", -1e9, 1e9, &p->angle) ||
		!number_of(m, "lineWidth", 0.1, 40, &p->line_width) || !number_of(m, "twist", -2, 2, &p->twist) ||
		!number_of(m, "cellGap", 0, 0.4, &p->gap) || !number_of(m, "seed", -1e15, 1e15, &seed) ||
		!colors_of(m, p) || !shares_of(m, p, &shared) || count != (int64_t)count || seed != (int64_t)seed)
		return LINK_NOT;
	if (member(m, "center", &r) && !(next_is(&r, '[') && read_number(&r, &center[0]) && next_is(&r, ',') &&
		read_number(&r, &center[1]) && next_is(&r, ']') && center[0] >= 0 && center[0] <= 1 &&
		center[1] >= 0 && center[1] <= 1))
		return LINK_NOT;
	if (member(m, "hasLines", &r)) {
		p->has_lines = read_word(&r, "true");
		if (!p->has_lines && !read_word(&r, "false")) return LINK_NOT;
	}
	const KindInfo *info = &KINDS[kind];
	char variant[24] = "";
	if (member(m, "variant", &r) && !read_string(&r, variant, sizeof variant)) return LINK_NOT;
	/* Version 2's Contours: its Bands with lines is version 1's Map, and its Outlined version 1's
	 * Bands, with lines or not. Its Map, kept for older links, is version 1's. */
	if (version >= 2 && kind == K_CONTOURS && strcmp(variant, "outlined") == 0) {
		strcpy(variant, "bands");
	} else if (version >= 2 && kind == K_CONTOURS && strcmp(variant, "bands") == 0 && p->has_lines) {
		strcpy(variant, "map");
		p->has_lines = false;
	}
	bool known = !variant[0];
	for (int i = 0; i < info->variant_count; i++)
		if (strcmp(variant, info->variants[i]) == 0) {
			p->variant = i;
			known = true;
		}
	if (!known) return LINK_NEWER;
	/* Version 0, Linjal's first links, had Chevrons as they were then. */
	if (kind == K_CHEVRONS && version == 0 && !shared && p->variant == 0 && strcmp(variant, "up") != 0)
		p->variant = V_CLASSIC;
	p->coloring = (enum Coloring)coloring;
	p->shape = (enum Shape)shape;
	p->line = (enum Line)line;
	p->mark = (enum Mark)mark;
	/* Before version 2 a colour for lines was only for those between cells and round shapes. */
	if (version < 2 && (pattern_is_lines(p) || (kind == K_CONTOURS && p->variant == V_CONTOUR_MAP && !p->has_lines)))
		p->finish.has_line_color = false;
	/* Finer or more than this would take too long to draw: Linjal's own tiles stop at 6. A dither's
	 * specks are held to a number of their own, and so are a weave's crossings and all that the kinds since Flux draw. */
	if (kind != K_DITHER && kind != K_WEAVE && kind != K_PIXEL_LAND && kind != K_SPECTROGRAM && kind != K_SCANLINES && kind != K_GROWTH && kind != K_ASCII && kind < K_FLUX)
		p->size = fmax(p->size, kind == K_ENGRAVING || kind == K_SPLIT_COLOR ? 4 : 6);
	/* And much larger than the picture there's nothing to see, but all the way there to work out. */
	if (p->size > SIDE_MOST) p->size = SIDE_MOST;
	p->count = count > COUNT_MOST ? COUNT_MOST : (int)count;
	p->center_x = center[0];
	p->center_y = center[1];
	p->seed = (uint32_t)(int64_t)seed;
	/* These go by the rest as well. */
	switch (p->kind) {
	case K_SASHIKO: return sashiko_from(m, p);
	case K_RIDGELINES: return ridgelines_from(m, version, p);
	case K_WEAVE: return weave_from(m, p);
	case K_ONE_LINE: return one_line_from(m, p);
	case K_OP_ART: return op_art_from(m, p);
	case K_CITY: return city_from(m, p);
	case K_PIXEL_LAND: return pixel_land_from(m, p);
	case K_GUILLOCHE: return guilloche_from(m, p);
	case K_ENGRAVING: return engraving_from(m, p);
	case K_BOTANICAL: return botanical_from(m, p);
	case K_SPECTROGRAM: return spectrogram_from(m, p);
	case K_SCANLINES: return scanlines_from(m, p);
	case K_GROWTH: return growth_from(m, p);
	case K_SPLIT_COLOR: return split_color_from(m, p);
	case K_LIGHT_BARS: return light_bars_from(m, p);
	case K_GLASS_LIGHTS: return glass_lights_from(m, p);
	case K_ASCII: return ascii_from(m, p);
	case K_READOUTS: return readouts_from(m, p);
	case K_FIGURES: return figures_from(m, p);
	case K_TURING: return turing_from(m, p);
	case K_CIRCUIT: return circuit_from(m, p);
	case K_CORAL: return coral_from(m, p);
	case K_MAP: return map_from(m, p);
	case K_FLUX: return flux_from(m, p);
	case K_CARVED: return carved_from(m, p);
	case K_BLACK_HOLE: return black_hole_from(m, p);
	case K_FOLDED: return folded_from(m, p);
	case K_WIREFRAME: return wireframe_from(m, p);
	case K_MARBLING: return marbling_from(m, p);
	case K_MID_CENTURY: return mid_century_from(m, p);
	case K_PETALS: return petals_from(m, p);
	case K_METRO: return metro_from(m, p);
	default: return LINK_READ;
	}
}

static int letter_value(char c) {
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	return c == '-' || c == '+' ? 62 : c == '_' || c == '/' ? 63 : -1;
}

bool link_read(const char *link, Pattern *pattern) { return link_read_how(link, pattern) == LINK_READ; }

enum LinkRead link_read_how(const char *link, Pattern *pattern) {
	const char *at = strstr(link, "linjal.app/patterns#");
	if (!at) return LINK_NOT;
	at += strlen("linjal.app/patterns#");
	static char json[JSON_MOST + 1];
	size_t length = 0;
	uint32_t bits = 0;
	int held = 0;
	for (; letter_value(*at) >= 0; at++) {
		bits = bits << 6 | (uint32_t)letter_value(*at);
		if ((held += 6) >= 8) {
			if (length == JSON_MOST) return LINK_OTHER;
			json[length++] = (char)(bits >> (held -= 8));
		}
	}
	json[length] = 0;
	if (strlen(json) != length) return LINK_NOT;
	Reader r = {json, 0};
	Members top, inner;
	if (!read_object(&r, &top)) return LINK_NOT;
	Reader p;
	if (!member(&top, "pattern", &p) || !read_object(&p, &inner)) return LINK_NOT;
	/* Without "v": version 0, or 1 if it has shares, which came with version 1 (pattern_from). */
	double version = 0;
	if (!number_of(&top, "v", 0, 1e6, &version) || version != (int)version) return LINK_NOT;
	if (version > LINK_VERSION_READ) return LINK_NEWER;
	Members grid;
	bool is_grid = false;
	if (member(&top, "grid", &p) && read_object(&p, &grid) && !flag_of(&grid, "enabled", &is_grid)) return LINK_NOT;
	if (is_grid) return LINK_OTHER;
	enum LinkRead read = pattern_from(&inner, (int)version, pattern);
	/* A tile that repeats without a seam is made in another way, which Skifte doesn't have. */
	bool repeats = false;
	if (!flag_of(&inner, "repeats", &repeats)) return LINK_NOT;
	if (read == LINK_READ && repeats) return LINK_OTHER;
	/* What Skifte doesn't draw is said, not only left out. */
	double margin = 0;
	number_of(&inner, "margin", 0, 1e9, &margin);
	if (margin > 0 || (member(&inner, "borders", &p) && next_is(&p, '[') && !next_is(&p, ']')))
		pattern->left_out |= LEFT_MARGIN;
	if (member(&inner, "finishes", &p) && next_is(&p, '[') && !next_is(&p, ']')) pattern->left_out |= LEFT_FINISH;
	Members motion;
	if (member(&top, "motion", &p) && read_object(&p, &motion) && member(&motion, "tracks", &p) && next_is(&p, '[') &&
		!next_is(&p, ']'))
		pattern->left_out |= LEFT_MOTION;
	return read;
}

bool link_short_id(const char *text, char id[LINK_SHORT_ID + 1]) {
	for (const char *at = strstr(text, "linjal.app/p/"); at; at = strstr(at + 1, "linjal.app/p/")) {
		const char *start = at + strlen("linjal.app/p/");
		int length = 0;
		while (letter_value(start[length]) >= 0 && start[length] != '/') length++;
		if (length != LINK_SHORT_ID) continue;
		memcpy(id, start, LINK_SHORT_ID);
		id[LINK_SHORT_ID] = 0;
		return true;
	}
	return false;
}

bool link_from_short(const char *answer, char *link, size_t room) {
	while (*answer == ' ' || *answer == '\t' || *answer == '\r' || *answer == '\n') answer++;
	size_t length = 0;
	while (letter_value(answer[length]) >= 0) length++;
	for (const char *rest = answer + length; *rest; rest++)
		if (*rest != ' ' && *rest != '\t' && *rest != '\r' && *rest != '\n') return false;
	if (!length || strlen(PAGE) + length >= room) return false;
	memcpy(link, PAGE, strlen(PAGE));
	memcpy(link + strlen(PAGE), answer, length);
	link[strlen(PAGE) + length] = 0;
	Pattern unused;
	return link_read_how(link, &unused) != LINK_NOT;
}

/* --- Making one --- */

void put(Writer *w, const char *format, ...) {
	va_list values;
	va_start(values, format);
	int length = vsnprintf(w->text + w->at, w->room - w->at, format, values);
	va_end(values);
	if (length < 0 || (size_t)length >= w->room - w->at) w->full = true;
	else w->at += (size_t)length;
}

void put_own(Writer *w, const OwnGroup *group, const void *held, const char *before) {
	for (int i = 0; i < group->count; i++)
		put(w, "%s\"%s\":%.10g", i ? "," : before, group->own[i].name, *own_at((void *)held, &group->own[i]) + 0.0);
}

void put_color(Writer *w, const char *name, Rgba color) {
	if (color.a) put(w, ",\"%s\":\"#%02x%02x%02x\"", name, color.r, color.g, color.b);
	else put(w, ",\"%s\":null", name);
}

void put_lists(Writer *w, const OwnList *lists, int list_count, const void *holder, const char *before) {
	for (int k = 0; k < list_count; k++) {
		const OwnList *list = &lists[k];
		int count = *(const int *)((const char *)holder + list->count);
		put(w, "%s\"%s\":[", k ? "," : before, list->name);
		for (int i = 0; i < count; i++) {
			const char *held = (const char *)holder + list->items + (size_t)i * list->each;
			put(w, "%s{\"id\":\"%s\"", i ? "," : "", held);
			if (list->choice) put(w, ",\"%s\":\"%s\"", list->choice, list->names[*(const int *)(held + list->choice_at)]);
			put_own(w, &list->numbers, held, ",");
			if (list->placed_at) put(w, ",\"%s\":%s", list->flag ? list->flag : "isPlaced", *(const bool *)(held + list->placed_at) ? "true" : "false");
			put(w, "}");
		}
		put(w, "]");
	}
}

static void put_heat(Writer *w, const Heat *heat) {
	put_own(w, &OWN_HEAT, heat, ",\"heat\":{");
	put(w, ",\"grounds\":[");
	for (int i = 0; i < heat->ground_count; i++) {
		put(w, "%s{\"id\":\"%s\",\"style\":\"%s\"", i ? "," : "", heat->grounds[i].id, GROUND_NAMES[heat->grounds[i].style]);
		put_own(w, &OWN_GROUND, &heat->grounds[i], ",");
		put(w, "}");
	}
	put(w, "],\"specks\":[");
	for (int i = 0; i < heat->specks_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", heat->specks[i].id);
		put_own(w, &OWN_SPECKS, &heat->specks[i], ",");
		put(w, "}");
	}
	put_own(w, &OWN_HEAT_PULSE, heat, "],");
	put(w, ",\"points\":[");
	for (int i = 0; i < heat->point_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", heat->points[i].id);
		put_own(w, &OWN_POINT, &heat->points[i], ",");
		put(w, "}");
	}
	put(w, "],\"connections\":[");
	for (int i = 0; i < heat->connection_count; i++) {
		const HeatConnection *one = &heat->connections[i];
		put(w, "%s{\"id\":\"%s\",\"pointIds\":[", i ? "," : "", one->id);
		for (int k = 0; k < one->stop_count; k++) put(w, "%s\"%s\"", k ? "," : "", heat->points[one->stops[k]].id);
		put(w, "],\"route\":\"%s\",\"isInStep\":%s", ROUTE_NAMES[one->route], one->in_step ? "true" : "false");
		put_own(w, &OWN_CONNECTION, one, ",");
		put(w, "}");
	}
	put(w, "]}");
}

/* In the order that Linjal's schema has them in. */
static void put_dither(Writer *w, const Dither *d) {
	put(w, ",\"dither\":{\"method\":\"%s\"", METHOD_NAMES[d->method]);
	for (int i = 0; i < OWN_DITHER.count; i++) {
		if (strcmp(OWN_DITHER.own[i].name, "edgeFade") == 0) put(w, ",\"inverts\":%s", d->inverts ? "true" : "false");
		put(w, ",\"%s\":%.10g", OWN_DITHER.own[i].name, *own_at((void *)d, &OWN_DITHER.own[i]) + 0.0);
	}
	put(w, "}");
}

/* The same: its choices are in among its numbers. */
static void put_industrial(Writer *w, const Industrial *n) {
	const struct {
		const char *before, *name, *value;
	} choices[] = {{"markKinds", "composition", COMPOSITION_NAMES[n->composition]}, {"finePrint", "iconSet", ICON_SET_NAMES[n->icon_set]},
		{"finePrint", "iconStyle", ICON_STYLE_NAMES[n->icon_style]}, {"cornerSize", "cornerStyle", CORNERS_NAMES[n->corner_style]}};
	put(w, ",\"nuIndustrial\":{");
	for (int i = 0; i < OWN_INDUSTRIAL.count; i++) {
		const Own *own = &OWN_INDUSTRIAL.own[i];
		for (int k = 0; k < 4; k++)
			if (strcmp(choices[k].before, own->name) == 0) put(w, ",\"%s\":\"%s\"", choices[k].name, choices[k].value);
		put(w, "%s\"%s\":%.10g", i ? "," : "", own->name, *own_at((void *)n, own) + 0.0);
	}
	put(w, ",\"heroes\":[");
	for (int i = 0; i < n->hero_count; i++) {
		const Hero *hero = &n->heroes[i];
		put(w, "%s{\"id\":\"%s\",\"subject\":\"%s\"", i ? "," : "", hero->id, SUBJECT_NAMES[hero->subject]);
		put_own(w, &OWN_HERO, hero, ",");
		put(w, ",\"hasCallouts\":%s}", hero->has_callouts ? "true" : "false");
	}
	put(w, "],\"grids\":[");
	for (int i = 0; i < n->guide_count; i++) {
		put(w, "%s{\"id\":\"%s\",\"style\":\"%s\"", i ? "," : "", n->guides[i].id, GUIDES_NAMES[n->guides[i].style]);
		put_own(w, &OWN_GUIDE, &n->guides[i], ",");
		put(w, "}");
	}
	put(w, "]}");
}

bool link_make(const Pattern *pattern, int percent, int screen_w, int screen_h, char link[LINK_ROOM]) {
	if (screen_w < 1 || screen_h < 1 || percent < 1) return false;
	double width, height;
	Pattern p = layout_of(pattern, percent, screen_w, screen_h, &width, &height);
	/* A screen that's too wide for the page keeps its shape, and shows less of the pattern. */
	double longer = width > height ? width : height, fit = longer > SIDE_MOST ? SIDE_MOST / longer : 1;
	const Finish *f = &p.finish;
	bool lines;
	const char *variant = pattern_linjal_variant(&p, &lines);
	char json[JSON_MOST + 1];
	Writer w = {json, 0, sizeof json, false};
	put(&w, "{\"v\":%d,\"pattern\":{\"kind\":\"%s\",\"size\":%.10g,\"stray\":%.10g,"
		"\"count\":%d,\"height\":%.10g,\"angle\":%.10g,\"coloring\":\"%s\",\"gradientShape\":\"%s\","
		"\"hasLines\":%s,\"lineWidth\":%.10g", LINK_VERSION_FOLLOWED, KINDS[p.kind].id, p.size, p.stray, p.count,
		p.height, p.angle + 0.0, COLORINGS[p.coloring], SHAPES[p.shape], lines ? "true" : "false", p.line_width);
	if (f->has_line_color) put(&w, ",\"lineColor\":\"#%02x%02x%02x\"", f->line_color.r, f->line_color.g, f->line_color.b);
	else put(&w, ",\"lineColor\":null");
	put(&w, ",\"lineStyle\":\"%s\",\"colors\":[", LINES[p.line]);
	for (int i = 0; i < p.color_count; i++)
		put(&w, "%s\"#%02x%02x%02x\"", i ? "," : "", p.colors[i].r, p.colors[i].g, p.colors[i].b);
	put(&w, "],\"margin\":0,\"variant\":\"%s\",\"markShape\":\"%s\",\"center\":[%.10g,%.10g],\"twist\":%.10g,"
		"\"cellGap\":%.10g,\"seed\":%u,\"colorShares\":[", variant, MARKS[p.mark], p.center_x, p.center_y, p.twist + 0.0,
		p.gap, (unsigned)p.seed);
	/* Linjal's shares go to 100: larger ones, from a link's, are written as parts of 100. */
	int most = 0;
	for (int i = 0; i < p.share_count; i++) most = p.shares[i] > most ? p.shares[i] : most;
	for (int i = 0; i < p.share_count; i++)
		put(&w, "%s%.10g", i ? "," : "", most > 100 ? p.shares[i] * 100.0 / most : p.shares[i]);
	put(&w, "],\"shadeStrength\":%.10g,\"marginPaint\":null,\"borders\":[],\"clipsToMargin\":false,\"lineOpacity\":%.10g,"
		"\"heavyLineEvery\":%d,\"lineEnds\":\"%s\",\"lineGapScale\":%.10g,\"lineDashScale\":%.10g,\"linePosition\":\"%s\","
		"\"lineDashOffset\":%.10g,\"colorOffset\":%.10g,\"fieldShift\":%.10g,\"fieldShiftReach\":%.10g,\"flowShift\":%.10g",
		f->shade_strength, f->line_opacity, f->heavy_every, ENDS[f->ends], f->gap_scale, f->dash_scale, SIDES[f->side],
		f->dash_offset + 0.0, f->color_offset + 0.0, f->field_shift + 0.0, f->field_reach, f->flow_shift + 0.0);
	if (p.kind == K_HEATMAP) put_heat(&w, &p.heat);
	if (p.kind == K_DITHER) put_dither(&w, &p.dither);
	if (p.kind == K_INDUSTRIAL) put_industrial(&w, &p.industrial);
	if (p.kind == K_SASHIKO) sashiko_put(&w, &p);
	if (p.kind == K_RIDGELINES) ridgelines_put(&w, &p);
	if (p.kind == K_WEAVE) weave_put(&w, &p);
	if (p.kind == K_ONE_LINE) one_line_put(&w, &p);
	if (p.kind == K_OP_ART) op_art_put(&w, &p);
	if (p.kind == K_CITY) city_put(&w, &p);
	if (p.kind == K_PIXEL_LAND) pixel_land_put(&w, &p);
	if (p.kind == K_GUILLOCHE) guilloche_put(&w, &p);
	if (p.kind == K_ENGRAVING) engraving_put(&w, &p);
	if (p.kind == K_BOTANICAL) botanical_put(&w, &p);
	if (p.kind == K_SPECTROGRAM) spectrogram_put(&w, &p);
	if (p.kind == K_SCANLINES) scanlines_put(&w, &p);
	if (p.kind == K_GROWTH) growth_put(&w, &p);
	if (p.kind == K_SPLIT_COLOR) split_color_put(&w, &p);
	if (p.kind == K_LIGHT_BARS) light_bars_put(&w, &p);
	if (p.kind == K_GLASS_LIGHTS) glass_lights_put(&w, &p);
	if (p.kind == K_ASCII) ascii_put(&w, &p);
	if (p.kind == K_READOUTS) readouts_put(&w, &p);
	if (p.kind == K_FIGURES) figures_put(&w, &p);
	if (p.kind == K_TURING) turing_put(&w, &p);
	if (p.kind == K_CIRCUIT) circuit_put(&w, &p);
	if (p.kind == K_CORAL) coral_put(&w, &p);
	if (p.kind == K_MAP) map_put(&w, &p);
	if (p.kind == K_FLUX) flux_put(&w, &p);
	if (p.kind == K_CARVED) carved_put(&w, &p);
	if (p.kind == K_BLACK_HOLE) black_hole_put(&w, &p);
	if (p.kind == K_FOLDED) folded_put(&w, &p);
	if (p.kind == K_WIREFRAME) wireframe_put(&w, &p);
	if (p.kind == K_MARBLING) marbling_put(&w, &p);
	if (p.kind == K_MID_CENTURY) mid_century_put(&w, &p);
	if (p.kind == K_PETALS) petals_put(&w, &p);
	if (p.kind == K_METRO) metro_put(&w, &p);
	if (p.kind == K_TRUCHET && p.swell > 0) put(&w, ",\"truchet\":{\"swell\":%.10g,\"swellScale\":%.10g}", p.swell, p.swell_scale);
	if (!crop_is_whole(&p.crop)) {
		put_own(&w, &OWN_CROP, &p.crop, ",\"crop\":{");
		put(&w, "}");
	}
	put(&w, "},\"width\":%.0f,\"height\":%.0f}", js_round(width * fit), js_round(height * fit));
	if (w.full) return false;
	strcpy(link, PAGE);
	return put_base64(json, link + strlen(PAGE), LINK_ROOM - strlen(PAGE));
}
