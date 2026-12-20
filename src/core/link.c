#include "link.h"

#include <stdio.h>
#include <string.h>

#include "num.h"
#include "raster.h"

#define PAGE "https://linjal.app/patterns#"
#define SIDE_MOST 4096 /* of a picture on that page */

/* Linjal's own names (PatternSchema in its schema.ts). */
static const char *const KINDS[KIND_COUNT] = {"triangles", "shards", "splinters", "squares",
	"hexagons", "stripes", "rays", "waves", "peaks", "steps", "bubbles", "rings", "dots", "blobs",
	"wash"};
static const char *const COLORINGS[] = {"gradient", "palette", "facets"};
static const char *const SHAPES[] = {"linear", "radial", "conic", "spiral"};
static const char *const LINES[] = {"solid", "dashed", "dotted"};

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
	char colors[64] = "", json[600];
	for (int i = 0, at = 0; i < p.color_count; i++)
		at += snprintf(&colors[at], sizeof colors - (size_t)at, "%s\"#%02x%02x%02x\"", i ? "," : "",
			p.colors[i].r, p.colors[i].g, p.colors[i].b);
	/* The page's dots grow by how high this is, and did by half before it was asked for there. */
	double height = p.kind == K_DOTS ? 0.5 : p.height;
	int length = snprintf(json, sizeof json, "{\"pattern\":{\"kind\":\"%s\",\"size\":%.10g,\"stray\":%.10g,"
		"\"count\":%d,\"height\":%.10g,\"angle\":%.10g,\"coloring\":\"%s\",\"gradientShape\":\"%s\","
		"\"hasLines\":%s,\"lineWidth\":%.10g,\"lineColor\":null,\"lineStyle\":\"%s\",\"colors\":[%s],"
		"\"margin\":0,\"seed\":%u},\"width\":%.0f,\"height\":%.0f}",
		KINDS[p.kind], p.size, p.stray, p.count, height, p.angle + 0.0, COLORINGS[p.coloring],
		SHAPES[p.shape], p.has_lines ? "true" : "false", p.line_width, LINES[p.line], colors,
		(unsigned)p.seed, js_round(w * fit), js_round(h * fit));
	if (length < 0 || (size_t)length >= sizeof json) return false;
	strcpy(link, PAGE);
	return put_base64(json, link + strlen(PAGE), LINK_ROOM - strlen(PAGE));
}
