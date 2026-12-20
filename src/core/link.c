#include "link.h"

#include <stdio.h>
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

bool link_make(const Pattern *pattern, int percent, int screen_w, int screen_h, char link[LINK_ROOM]) {
	if (screen_w < 1 || screen_h < 1 || percent < 1) return false;
	double w, h;
	Pattern p = layout_of(pattern, percent, screen_w, screen_h, &w, &h);
	/* A screen that's too wide for the page keeps its shape, and shows less of the pattern. */
	double longer = w > h ? w : h, fit = longer > SIDE_MOST ? SIDE_MOST / longer : 1;
	char colors[64] = "", shares[2 * MOST_COLORS + 1] = "", json[860];
	for (int i = 0, at = 0; i < p.color_count; i++)
		at += snprintf(&colors[at], sizeof colors - (size_t)at, "%s\"#%02x%02x%02x\"", i ? "," : "",
			p.colors[i].r, p.colors[i].g, p.colors[i].b);
	for (int i = 0, at = 0; i < p.share_count; i++)
		at += snprintf(&shares[at], sizeof shares - (size_t)at, i ? ",%d" : "%d", p.shares[i]);
	const KindInfo *kind = &KINDS[p.kind];
	int length = snprintf(json, sizeof json, "{\"v\":1,\"pattern\":{\"kind\":\"%s\",\"size\":%.10g,\"stray\":%.10g,"
		"\"count\":%d,\"height\":%.10g,\"angle\":%.10g,\"coloring\":\"%s\",\"gradientShape\":\"%s\","
		"\"hasLines\":%s,\"lineWidth\":%.10g,\"lineColor\":null,\"lineStyle\":\"%s\",\"colors\":[%s],"
		"\"margin\":0,\"variant\":\"%s\",\"markShape\":\"%s\",\"center\":[%.10g,%.10g],\"twist\":%.10g,"
		"\"cellGap\":%.10g,\"seed\":%u,\"colorShares\":[%s],\"shadeStrength\":1},"
		"\"width\":%.0f,\"height\":%.0f}",
		kind->id, p.size, p.stray, p.count, p.height, p.angle + 0.0, COLORINGS[p.coloring],
		SHAPES[p.shape], p.has_lines ? "true" : "false", p.line_width, LINES[p.line], colors,
		kind->variant_count ? kind->variants[p.variant] : "", MARKS[p.mark], p.center_x, p.center_y,
		p.twist + 0.0, p.gap, (unsigned)p.seed, shares, js_round(w * fit), js_round(h * fit));
	if (length < 0 || (size_t)length >= sizeof json) return false;
	strcpy(link, PAGE);
	return put_base64(json, link + strlen(PAGE), LINK_ROOM - strlen(PAGE));
}
