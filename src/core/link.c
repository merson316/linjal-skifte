#include "link.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "num.h"
#include "raster.h"

#define PAGE "https://linjal.app/patterns#"
#define SIDE_MOST 4096 /* of a picture on that page */

/* Linjal's own names (PatternSchema in its schema.ts). */
static const char *const COLORINGS[] = {"gradient", "palette", "facets", "tiled"};
static const char *const SHAPES[] = {"linear", "radial", "conic", "spiral"};
static const char *const LINES[] = {"solid", "dashed", "dotted"};
static const char *const MARKS[] = {"mixed", "strip", "circle", "square", "diamond", "triangle",
	"hexagon", "star", "cross"};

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

#define JSON_MOST 6000 /* letters of a link's pattern, a grid of them included */
#define DEPTH_MOST 16
#define KEYS_MOST 48

typedef struct {
	const char *at;
	int depth;
} Reader;

static void spaces(Reader *r) {
	while (*r->at == ' ' || *r->at == '\t' || *r->at == '\n' || *r->at == '\r') r->at++;
}

static bool next_is(Reader *r, char c) {
	spaces(r);
	if (*r->at != c) return false;
	r->at++;
	return true;
}

/* A string, kept if there's room: what doesn't fit is cut short. */
static bool read_string(Reader *r, char *out, size_t room) {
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

static bool read_number(Reader *r, double *value) {
	spaces(r);
	char *end;
	*value = strtod(r->at, &end);
	if (end == r->at || !isfinite(*value)) return false;
	r->at = end;
	return true;
}

static bool read_word(Reader *r, const char *word) {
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

/* An object's members: their names, and where their values start. */
typedef struct {
	char names[KEYS_MOST][24];
	const char *values[KEYS_MOST];
	int count;
} Members;

static bool read_object(Reader *r, Members *m) {
	m->count = 0;
	if (!next_is(r, '{')) return false;
	if (next_is(r, '}')) return true;
	do {
		char name[24];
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
static bool member(const Members *m, const char *name, Reader *r) {
	for (int i = 0; i < m->count; i++)
		if (strcmp(m->names[i], name) == 0) {
			*r = (Reader){m->values[i], 0};
			return true;
		}
	return false;
}

/* A number from least to most, if it's there; false if it's something else. */
static bool number_of(const Members *m, const char *name, double least, double most, double *value) {
	Reader r;
	if (!member(m, name, &r)) return true;
	return read_number(&r, value) && *value >= least && *value <= most;
}

/* One of the names, by its place; false if it's another. */
/* One of the names given: read, not a name, or one Skifte doesn't know (newer). */
static enum LinkRead name_of(const Members *m, const char *name, const char *const *names, int count, int *value) {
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

static bool color_of(const char *text, Rgba *color) {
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
			if (share > most) most = share;
			shares[count++] = share;
		} while (next_is(&r, ','));
		if (!next_is(&r, ']')) return false;
	}
	p->share_count = count ? p->color_count : 0;
	for (int i = 0; i < p->share_count; i++) {
		double share = i < count ? shares[i] : 1;
		p->shares[i] = (uint8_t)(whole ? share : most > 0 ? share / most * 250 + 0.5 : 1);
	}
	return true;
}

static enum LinkRead pattern_from(const Members *m, int version, Pattern *p) {
	/* What Linjal takes when it isn't said (DEFAULT_PATTERN in its patterns.ts). */
	*p = (Pattern){.kind = K_TRIANGLES, .size = 40, .stray = 0.5, .count = 5, .height = 0.5, .angle = 45,
		.line_width = 1, .center_x = 0.5, .center_y = 0.5, .seed = 1, .set = SET_LINK, .color_count = 4,
		.colors = {{0x1d, 0x1b, 0x4b, 255}, {0x7a, 0x3c, 0xff, 255}, {0xff, 0x3d, 0x81, 255}, {0xff, 0xc5, 0x3d, 255}}};
	int kind = 0, coloring = 0, shape = 0, line = 0, mark = 0;
	const char *kinds[KIND_COUNT];
	for (int i = 0; i < KIND_COUNT; i++) kinds[i] = KINDS[i].id;
	double count = 5, seed = 1, center[2] = {0.5, 0.5};
	bool shared;
	const enum LinkRead names[] = {name_of(m, "kind", kinds, KIND_COUNT, &kind),
		name_of(m, "coloring", COLORINGS, 4, &coloring), name_of(m, "gradientShape", SHAPES, 4, &shape),
		name_of(m, "lineStyle", LINES, 3, &line), name_of(m, "markShape", MARKS, 9, &mark)};
	bool newer = false;
	for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
		if (names[i] == LINK_NOT) return LINK_NOT;
		newer |= names[i] == LINK_NEWER;
	}
	if (newer) return LINK_NEWER;
	if (!number_of(m, "size", 1, 1e9, &p->size) ||
		!number_of(m, "stray", 0, 1, &p->stray) || !number_of(m, "count", 1, 1e9, &count) ||
		!number_of(m, "height", 0, 1, &p->height) || !number_of(m, "angle", -1e9, 1e9, &p->angle) ||
		!number_of(m, "lineWidth", 0.1, 40, &p->line_width) || !number_of(m, "twist", -2, 2, &p->twist) ||
		!number_of(m, "cellGap", 0, 0.4, &p->gap) || !number_of(m, "seed", -1e15, 1e15, &seed) ||
		!colors_of(m, p) || !shares_of(m, p, &shared) || count != (int64_t)count || seed != (int64_t)seed)
		return LINK_NOT;
	Reader r;
	if (member(m, "center", &r) && !(next_is(&r, '[') && read_number(&r, &center[0]) && next_is(&r, ',') &&
		read_number(&r, &center[1]) && next_is(&r, ']') && center[0] >= 0 && center[0] <= 1 &&
		center[1] >= 0 && center[1] <= 1))
		return LINK_NOT;
	if (member(m, "hasLines", &r)) {
		p->has_lines = read_word(&r, "true");
		if (!p->has_lines && !read_word(&r, "false")) return LINK_NOT;
	}
	p->kind = (enum Kind)kind;
	const KindInfo *info = &KINDS[kind];
	char variant[24] = "";
	if (member(m, "variant", &r) && !read_string(&r, variant, sizeof variant)) return LINK_NOT;
	/* Version 2's Contours: its Bands with lines is version 1's Map, and its Outlined version 1's
	 * Bands with lines. Its Map, kept for older links, is version 1's. */
	if (version >= 2 && kind == K_CONTOURS && strcmp(variant, "outlined") == 0) {
		strcpy(variant, "bands");
		p->has_lines = true;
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
	/* Finer or more than this would take too long to draw: Linjal's own tiles stop at 6. */
	p->size = p->size < 6 ? 6 : p->size;
	p->count = count > 500 ? 500 : (int)count;
	p->center_x = center[0];
	p->center_y = center[1];
	p->seed = (uint32_t)(int64_t)seed;
	return LINK_READ;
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
			if (length == JSON_MOST) return LINK_NOT;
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
	return pattern_from(&inner, (int)version, pattern);
}

bool link_short_id(const char *text, char id[LINK_SHORT_ID + 1]) {
	for (const char *at = strstr(text, "linjal.app/p/"); at; at = strstr(at + 1, "linjal.app/p/")) {
		const char *start = at + strlen("linjal.app/p/");
		int length = 0;
		while (letter_value(start[length]) >= 0) length++;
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
	return link_read(link, &unused);
}

bool link_make(const Pattern *pattern, int percent, int screen_w, int screen_h, char link[LINK_ROOM]) {
	if (screen_w < 1 || screen_h < 1 || percent < 1) return false;
	double w, h;
	Pattern p = layout_of(pattern, percent, screen_w, screen_h, &w, &h);
	/* A screen that's too wide for the page keeps its shape, and shows less of the pattern. */
	double longer = w > h ? w : h, fit = longer > SIDE_MOST ? SIDE_MOST / longer : 1;
	char colors[64] = "", shares[16 * MOST_COLORS] = "", json[900];
	for (int i = 0, at = 0; i < p.color_count; i++)
		at += snprintf(&colors[at], sizeof colors - (size_t)at, "%s\"#%02x%02x%02x\"", i ? "," : "",
			p.colors[i].r, p.colors[i].g, p.colors[i].b);
	/* Linjal's shares go to 100: larger ones, from a link's, are written as parts of 100. */
	int most = 0;
	for (int i = 0; i < p.share_count; i++) most = p.shares[i] > most ? p.shares[i] : most;
	for (int i = 0, at = 0; i < p.share_count; i++) {
		int wrote = most > 100 ? snprintf(&shares[at], sizeof shares - (size_t)at, i ? ",%.10g" : "%.10g",
				p.shares[i] * 100.0 / most)
			: snprintf(&shares[at], sizeof shares - (size_t)at, i ? ",%d" : "%d", p.shares[i]);
		if (wrote < 0 || (size_t)wrote >= sizeof shares - (size_t)at) return false;
		at += wrote;
	}
	const KindInfo *kind = &KINDS[p.kind];
	int length = snprintf(json, sizeof json, "{\"v\":%d,\"pattern\":{\"kind\":\"%s\",\"size\":%.10g,\"stray\":%.10g,"
		"\"count\":%d,\"height\":%.10g,\"angle\":%.10g,\"coloring\":\"%s\",\"gradientShape\":\"%s\","
		"\"hasLines\":%s,\"lineWidth\":%.10g,\"lineColor\":null,\"lineStyle\":\"%s\",\"colors\":[%s],"
		"\"margin\":0,\"variant\":\"%s\",\"markShape\":\"%s\",\"center\":[%.10g,%.10g],\"twist\":%.10g,"
		"\"cellGap\":%.10g,\"seed\":%u,\"colorShares\":[%s],\"shadeStrength\":1,"
		"\"marginPaint\":null,\"borders\":[]},"
		"\"width\":%.0f,\"height\":%.0f}",
		LINK_VERSION_FOLLOWED, kind->id, p.size, p.stray, p.count, p.height, p.angle + 0.0, COLORINGS[p.coloring],
		SHAPES[p.shape], p.has_lines ? "true" : "false", p.line_width, LINES[p.line], colors,
		kind->variant_count ? kind->variants[p.variant] : "", MARKS[p.mark], p.center_x, p.center_y,
		p.twist + 0.0, p.gap, (unsigned)p.seed, shares, js_round(w * fit), js_round(h * fit));
	if (length < 0 || (size_t)length >= sizeof json) return false;
	strcpy(link, PAGE);
	return put_base64(json, link + strlen(PAGE), LINK_ROOM - strlen(PAGE));
}
