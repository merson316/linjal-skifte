#include "core/link.h"

#include <stdio.h>
#include <string.h>

#include "check.h"
#include "core/own.h"
#include "core/settings.h"

static const char *const LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

/* A link of the text given, as Linjal makes them, with + and / in place of - and _ if asked. */
static void link_of(const char *json, bool usual_letters, char *out) {
	strcpy(out, "https://linjal.app/patterns#");
	size_t at = strlen(out), length = strlen(json);
	for (size_t i = 0; i < length; i += 3) {
		uint32_t bits = (uint32_t)(uint8_t)json[i] << 16;
		if (i + 1 < length) bits |= (uint32_t)(uint8_t)json[i + 1] << 8;
		if (i + 2 < length) bits |= (uint8_t)json[i + 2];
		for (size_t k = 0; k < (length - i > 2 ? 4 : length - i + 1); k++) {
			char c = LETTERS[bits >> (18 - 6 * k) & 63];
			out[at++] = usual_letters && c == '-' ? '+' : usual_letters && c == '_' ? '/' : c;
		}
	}
	out[at] = 0;
}

static void reads_its_own(void) {
	for (uint32_t seed = 0; seed < 600; seed++) {
		Pattern p = pattern_of(seed), q;
		char link[LINK_ROOM], again[LINK_ROOM];
		/* Nu Industrial may drop some colours after their shares are thrown: a link's reader drops theirs. */
		if (p.share_count > p.color_count) p.share_count = p.color_count;
		/* And a weave may take on more: the reader gives those a share of 1. */
		while (p.share_count && p.share_count < p.color_count) p.shares[p.share_count++] = 1;
		CHECK(link_make(&p, 100, 1920, 1080, link));
		CHECK(link_read(link, &q));
		CHECK(link_make(&q, 100, 1920, 1080, again) && strcmp(link, again) == 0);
		CHECK(q.kind == p.kind && q.color_count == p.color_count && q.set == SET_LINK && !q.old);
	}
}

static void reads_linjals(void) {
	/* As the page writes them: spaces, padding, other fields, a line colour and a margin. */
	const char *json = "{ \"v\": 1, \"pattern\": {\"kind\": \"scales\", \"size\": 40, \"stray\": 0.2, \"count\": 9,"
		" \"height\": 0.5, \"angle\": -30, \"coloring\": \"palette\", \"gradientShape\": \"radial\","
		" \"hasLines\": true, \"lineWidth\": 2.5, \"lineColor\": \"#ff0000\", \"lineStyle\": \"dotted\","
		" \"colors\": [\"#112233\", \"#AABBCC\", \"#fff\"], \"margin\": 12, \"variant\": \"flat\","
		" \"markShape\": \"star\", \"center\": [0.25, 0.75], \"twist\": 1.5, \"cellGap\": 0,"
		" \"seed\": 1234, \"colorShares\": [], \"shadeStrength\": 0.5, \"later\": {\"a\": [1, {\"b\": null}]}},"
		" \"width\": 1600, \"height\": 900}";
	char link[2048];
	Pattern p;
	for (int usual = 0; usual < 2; usual++) {
		link_of(json, usual, link);
		strcat(link, usual ? "==" : "");
		CHECK(link_read(link, &p));
		CHECK(p.kind == K_SCALES && p.size == 40 && p.count == 9 && p.angle == -30 && p.coloring == C_PALETTE);
		CHECK(p.shape == G_RADIAL && p.has_lines && p.line == L_DOTTED && p.line_width == 2.5);
		CHECK(p.color_count == 3 && p.colors[1].r == 0xaa && p.colors[1].b == 0xcc && p.colors[2].g == 0xff);
		CHECK(p.colors[0].a == 255 && p.variant == V_FLAT && p.mark == M_STAR && p.center_y == 0.75);
		CHECK(p.seed == 1234 && p.share_count == 0 && p.set == SET_LINK);
	}
	/* Only the pattern is needed; what's missing is as Linjal has it at first. */
	link_of("{\"pattern\":{\"kind\":\"flow\",\"colors\":[\"#000000\",\"#ffffff\"]}}", false, link);
	CHECK(link_read(link, &p) && p.kind == K_FLOW && p.color_count == 2 && p.size > 0 && p.count > 0);
	/* More colours than any set has, as Linjal's moving examples. */
	link_of("{\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\",\"#111111\",\"#222222\",\"#333333\","
		"\"#444444\",\"#555555\",\"#666666\"],\"colorShares\":[1,2,3,4,5,6,7]}}", false, link);
	CHECK(link_read(link, &p) && p.color_count == 7 && p.colors[6].r == 0x66 && p.share_count == 7);
}

static void refuses_others(void) {
	Pattern p;
	char link[512];
	CHECK(!link_read("https://example.com/patterns#eyJ9", &p));
	CHECK(!link_read("https://linjal.app/patterns", &p));
	CHECK(!link_read("https://linjal.app/patterns#!!!!", &p));
	link_of("{\"pattern\":{\"kind\":\"nothing\",\"colors\":[\"#000000\"]}}", false, link);
	CHECK(!link_read(link, &p));
	link_of("{\"pattern\":{\"kind\":\"flow\",\"colors\":[]}}", false, link);
	CHECK(!link_read(link, &p));
	link_of("{\"pattern\":{\"kind\":\"flow\",\"colors\":[\"#000000\"", false, link);
	CHECK(!link_read(link, &p));
	link_of("[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[", false, link);
	CHECK(!link_read(link, &p));
	/* With words around it, as when copied from a message. */
	Pattern q = pattern_of(9);
	char made[LINK_ROOM], around[LINK_ROOM + 32];
	CHECK(link_make(&q, 100, 1920, 1080, made));
	snprintf(around, sizeof around, "  %s \r\n", made);
	CHECK(link_read(around, &p) && p.kind == q.kind);
}

static void reads_short_links(void) {
	char id[LINK_SHORT_ID + 1], link[LINK_ROOM];
	CHECK(link_short_id("https://linjal.app/p/ls89MxtxORdg/", id) && strcmp(id, "ls89MxtxORdg") == 0);
	/* What's newer comes through, to be told as that. */
	CHECK(link_from_short("eyJ2Ijo5OSwicGF0dGVybiI6eyJraW5kIjoid2F2ZXMifX0", link, sizeof link));
	CHECK(link_short_id("Look: https://linjal.app/p/ls89MxtxORdg thanks", id) && strcmp(id, "ls89MxtxORdg") == 0);
	CHECK(link_short_id("linjal.app/p/a-_012345678\r\n", id) && strcmp(id, "a-_012345678") == 0);
	CHECK(!link_short_id("https://linjal.app/p/ls89MxtxORd", id));     /* too short */
	CHECK(!link_short_id("https://linjal.app/p/ls89MxtxORdgX", id));   /* too long */
	CHECK(!link_short_id("https://linjal.app/d/ls89MxtxORdg", id));    /* a document */
	CHECK(!link_short_id("https://example.com/p/ls89MxtxORdg", id));
	CHECK(!link_short_id("https://linjal.app/patterns#eyJ9", id));
	/* What Linjal's server answers: the end of the long link. */
	Pattern q = pattern_of(9), p;
	char made[LINK_ROOM], answer[LINK_ROOM + 8];
	CHECK(link_make(&q, 100, 1920, 1080, made));
	snprintf(answer, sizeof answer, "%s\n", strchr(made, '#') + 1);
	CHECK(link_from_short(answer, link, sizeof link) && strcmp(link, made) == 0 && link_read(link, &p) && p.kind == q.kind);
	CHECK(!link_from_short("", link, sizeof link));
	CHECK(!link_from_short("<html>Not found</html>", link, sizeof link));
	CHECK(!link_from_short(strchr(made, '#') + 1, link, 40)); /* no room */
}

static void copies_large_shares(void) {
	/* Shares as a link from Linjal gives them, as large as they go, copied again. */
	char link[LINK_ROOM], again[LINK_ROOM];
	Pattern p;
	link_of("{\"pattern\":{\"kind\":\"scales\",\"colors\":[\"#000000\",\"#111111\",\"#222222\",\"#333333\","
		"\"#444444\"],\"colorShares\":[99.5,99.5,99.5,0.5,49.75]}}", false, link);
	CHECK(link_read(link, &p) && p.share_count == 5 && p.shares[0] == 250 && p.shares[3] == 1 &&
		p.shares[4] == 125);
	CHECK(link_make(&p, 100, 1920, 1080, again) && strstr(again, "linjal.app/patterns#"));
	Pattern q;
	CHECK(link_read(again, &q) && q.share_count == 5);
	for (int i = 0; i < 5; i++) CHECK(q.shares[i] == p.shares[i]);
}

/* A link of the JSON given, as Linjal makes them. */
static enum LinkRead read_json(const char *json, Pattern *p) {
	char link[2048];
	link_of(json, false, link);
	return link_read_how(link, p);
}

static void reads_each_version(void) {
	Pattern p;
	/* Version 2's Contours: Bands with lines is version 1's Map, Outlined its Bands with lines. */
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"bands\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_MAP && !p.has_lines);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"outlined\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && p.has_lines);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"map\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_MAP && p.has_lines);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"bands\","
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && !p.has_lines);
	/* Version 1's are as they were. */
	CHECK(read_json("{\"v\":1,\"pattern\":{\"kind\":\"contours\",\"variant\":\"bands\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && p.has_lines);
	/* Version 3 added two kinds, and settings and a mark shape for them; the others draw as they did. */
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"waves\",\"flowShift\":0,\"colors\":[\"#000000\"]},"
		"\"grid\":{\"kindsAsOf\":3,\"ownTiles\":{}}}", &p) == LINK_READ && p.kind == K_WAVES);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"contours\",\"variant\":\"outlined\","
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && !p.has_lines);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"variant\":\"arcs\",\"heat\":{\"pathCount\":7,\"grounds\":[],\"points\":["
		"{\"id\":\"p1\",\"x\":0.25},{\"id\":\"p2\",\"pull\":0}],\"connections\":[{\"id\":\"c4\",\"pointIds\":[\"p2\",\"gone\",\"p1\"],"
		"\"route\":\"wavy\",\"isInStep\":true}]},\"colors\":[\"#000000\"]}}", &p) == LINK_READ);
	CHECK(p.kind == K_HEATMAP && p.variant == V_ARCS_OVER && p.heat.path_count == 7 && p.heat.ground_count == 0);
	CHECK(p.heat.specks_count == 1 && p.heat.point_count == 2 && p.heat.points[0].x == 0.25 && p.heat.points[0].pull == 0.7);
	CHECK(p.heat.connection_count == 1 && p.heat.connections[0].stop_count == 2 && p.heat.connections[0].stops[0] == 1);
	CHECK(p.heat.connections[0].in_step && p.heat.connections[0].route == ROUTE_WAVY && p.heat.connections[0].path_count == 14);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"dither\",\"markShape\":\"ring\",\"dither\":{\"method\":\"crisp\",\"inverts\":true},"
		"\"colors\":[\"#000000\"]}}", &p) == LINK_READ && p.dither.method == D_CRISP && p.dither.inverts && p.mark == M_RING);
	/* What Linjal wouldn't take, and what may come later. */
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"heat\":{\"pathCount\":4000}}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"heat\":{\"points\":[{\"x\":0.5}]}}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"heat\":{\"points\":[{\"id\":\"a\\\"b\"}]}}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"heat\":{\"grounds\":[{\"id\":\"g1\",\"style\":\"fog\"}]}}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"dither\",\"dither\":{\"method\":\"bayer16\"}}}", &p) == LINK_NEWER);
	/* A colour without a share has one of 1, so here it's the largest. */
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"rays\",\"colors\":[\"#000000\",\"#111111\",\"#222222\",\"#333333\"],"
		"\"colorShares\":[0.5,0.5,0.5]}}", &p) == LINK_READ && p.shares[0] == 125 && p.shares[3] == 250);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"rays\",\"colors\":[\"#000000\",\"#111111\"],\"colorShares\":[0,0]}}", &p) ==
		LINK_READ && pattern_share(&p, 1) == 0.5);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"confetti\",\"count\":800}}", &p) == LINK_READ && p.count == 800);
	/* A grid of patterns isn't one of them; a link may hold one that's turned off. */
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"waves\"},\"grid\":{\"enabled\":true,\"columns\":4}}", &p) == LINK_OTHER);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"waves\"},\"grid\":{\"enabled\":false}}", &p) == LINK_READ);
	/* Two by one name, or a name that's too long, aren't a heat map's to Linjal either. */
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"heat\":{\"points\":[{\"id\":\"p1\"},{\"id\":\"p1\"}]}}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"heat\":{\"points\":[{\"id\":\"abcdefghijklmnopqrstuvwxy\"}]}}}", &p) == LINK_NOT);
	/* Larger than any picture is as large as one: drawing it must end. */
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"size\":1000000000}}", &p) == LINK_READ && p.size == 4096);
	/* Lines as they're finished; before version 2 a colour was only for those between shapes. */
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"flow\",\"lineColor\":\"#ff0000\",\"lineEnds\":\"flat\",\"lineOpacity\":0.5}}", &p) ==
		LINK_READ && p.finish.has_line_color && p.finish.ends == E_FLAT && p.finish.line_opacity == 0.5);
	CHECK(read_json("{\"v\":1,\"pattern\":{\"kind\":\"flow\",\"lineColor\":\"#ff0000\"}}", &p) == LINK_READ && !p.finish.has_line_color);
	CHECK(read_json("{\"v\":1,\"pattern\":{\"kind\":\"squares\",\"lineColor\":\"#ff0000\"}}", &p) == LINK_READ && p.finish.has_line_color);
	/* A pattern that moves is read as it is when still. */
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\"]},\"motion\":{\"duration\":4,"
		"\"tracks\":[{\"property\":\"angle\",\"keys\":[{\"id\":\"a\",\"time\":0,\"value\":0}]}]}}", &p) == LINK_READ && p.left_out == LEFT_MOTION);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"waves\",\"margin\":20,\"borders\":[]},\"motion\":{\"tracks\":[]}}", &p) == LINK_READ &&
		p.left_out == LEFT_MARGIN);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"waves\",\"margin\":0,\"borders\":[]}}", &p) == LINK_READ && p.left_out == 0);
	/* What's done to the picture afterwards, printed or worn, isn't drawn. */
	CHECK(read_json("{\"v\":13,\"pattern\":{\"kind\":\"waves\",\"finishes\":[{\"id\":\"f1\",\"kind\":\"grain\"}]}}", &p) == LINK_READ &&
		p.left_out == LEFT_FINISH);
	CHECK(read_json("{\"v\":13,\"pattern\":{\"kind\":\"waves\",\"finishes\":[]}}", &p) == LINK_READ && p.left_out == 0);
	/* Newer than Skifte knows: a version, a kind, a style or another name it hasn't met. */
	CHECK(read_json("{\"v\":35,\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	/* Version 4 only added Nu Industrial: the others are as they were. */
	CHECK(read_json("{\"v\":4,\"pattern\":{\"kind\":\"nuIndustrial\",\"variant\":\"sheet\",\"colors\":[\"#000000\"]}}", &p) == LINK_READ &&
		p.kind == K_INDUSTRIAL && p.industrial.hero_count == 1 && p.industrial.composition == COMPOSED_AUTO);
	CHECK(read_json("{\"v\":4,\"pattern\":{\"kind\":\"nuIndustrial\",\"nuIndustrial\":{\"composition\":\"heap\"}}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":4,\"pattern\":{\"kind\":\"nuIndustrial\",\"nuIndustrial\":{\"heroes\":[{\"id\":\"a\"},{\"id\":\"a\"}]}}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":4,\"pattern\":{\"kind\":\"nuIndustrial\",\"nuIndustrial\":{\"fullness\":7}}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":4,\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\"],\"nuIndustrial\":{\"fullness\":0.5}},"
		"\"grid\":{\"enabled\":false,\"kindsAsOf\":4,\"ownTiles\":{}}}", &p) == LINK_READ && p.kind == K_WAVES);
	CHECK(read_json("{\"v\":4,\"pattern\":{\"kind\":\"contours\",\"variant\":\"outlined\","
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && !p.has_lines);
	/* Versions 5 to 8 only added kinds. One that repeats without a seam isn't drawn as if it didn't. */
	CHECK(read_json("{\"v\":8,\"pattern\":{\"kind\":\"waves\",\"repeats\":false}}", &p) == LINK_READ);
	CHECK(read_json("{\"v\":8,\"pattern\":{\"kind\":\"waves\",\"repeats\":true}}", &p) == LINK_OTHER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"spirals\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"variant\":\"zigzag\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"lineStyle\":\"wavy\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"variant\":\"\",\"colors\":[\"#000000\"]}}", &p) == LINK_READ);
	/* Not a link at all. */
	CHECK(read_json("{\"v\":\"two\",\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\"]}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":7,\"colors\":[\"#000000\"]}}", &p) == LINK_NOT);
	CHECK(link_read_how("https://linjal.app/patterns#!!!!", &p) == LINK_NOT);
}

/* As long as they get: all the hotspots and connections there can be. */
static void copies_a_full_heat_map(void) {
	static char link[LINK_ROOM], again[LINK_ROOM];
	Pattern p = pattern_random_of(3, K_HEATMAP), q;
	for (int i = 0; i < 12; i++) {
		p.heat.points[i] = hotspot_default();
		snprintf(p.heat.points[i].id, ID_ROOM, "p%d", i + 1);
		p.heat.points[i].x = i / 13.0;
	}
	p.heat.point_count = 12;
	for (int i = 0; i < 24; i++) {
		p.heat.connections[i] = connection_default();
		snprintf(p.heat.connections[i].id, ID_ROOM, "c%d", i + 1);
		p.heat.connections[i].stop_count = 2;
		p.heat.connections[i].stops[0] = (uint8_t)(i % 12);
		p.heat.connections[i].stops[1] = (uint8_t)((i + 5) % 12);
	}
	p.heat.connection_count = 24;
	CHECK(link_make(&p, 100, 1920, 1080, link) && link_read(link, &q) && q.heat.connection_count == 24);
	CHECK(link_make(&q, 100, 1920, 1080, again) && strcmp(link, again) == 0);
	/* And too long is refused, not cut short. */
	for (int i = 0; i < MOST_CONNECTIONS; i++) {
		p.heat.connections[i] = p.heat.connections[i % 24];
		p.heat.connections[i].stop_count = MOST_HOTSPOTS;
		memset(p.heat.connections[i].id, 'a', ID_ROOM - 1);
	}
	for (int i = 0; i < p.heat.point_count; i++) memset(p.heat.points[i].id, 'b', ID_ROOM - 1);
	p.heat.connection_count = MOST_CONNECTIONS;
	CHECK(!link_make(&p, 100, 1920, 1080, link));
}

/* Cards over each other are fine, but not with so many echoes that they'd take minutes. */
static void refuses_a_heap_of_cards(void) {
	static char link[LINK_ROOM];
	Pattern p = pattern_random_of(3, K_READOUTS), q;
	Readouts *r = &p.readouts;
	r->deals_cards = false, r->card_count = MOST_CARDS;
	for (int i = 0; i < MOST_CARDS; i++) {
		r->cards[i] = USUAL_CARD;
		snprintf(r->cards[i].id, ID_ROOM, "c%d", i + 1);
		r->cards[i].width = r->cards[i].height = 1;
	}
	r->echo_count = 2;
	CHECK(link_make(&p, 100, 1920, 1080, link) && link_read(link, &q) && q.readouts.card_count == MOST_CARDS);
	r->echo_count = 3;
	CHECK(link_make(&p, 100, 1920, 1080, link) && link_read_how(link, &q) == LINK_OTHER);
}

/* Figures over each other are fine as well, but not with so many copies that they'd take minutes. */
static void refuses_a_heap_of_figures(void) {
	static char link[LINK_ROOM];
	Pattern p = pattern_random_of(3, K_FIGURES), q;
	Figures *r = &p.figures;
	r->deals_cards = false, r->card_count = MOST_FIGURE_CARDS;
	for (int i = 0; i < MOST_FIGURE_CARDS; i++) {
		r->cards[i] = USUAL_FIGURE_CARD;
		snprintf(r->cards[i].id, ID_ROOM, "c%d", i + 1);
		r->cards[i].width = r->cards[i].height = 1;
	}
	r->copy_count = 1;
	CHECK(link_make(&p, 100, 1920, 1080, link) && link_read(link, &q) && q.figures.card_count == MOST_FIGURE_CARDS);
	r->copy_count = 2;
	CHECK(link_make(&p, 100, 1920, 1080, link) && link_read_how(link, &q) == LINK_OTHER);
}

/* Every link Linjal made for the fixtures reads, with nothing taken as newer. */
static void reads_every_fixture(void) {
	FILE *file = fopen("tests/fixtures/link.txt", "r");
	CHECK(file != NULL);
	if (!file) return;
	static char line[LINK_ROOM], link[LINK_ROOM + 32];
	int lines = 0;
	while (fgets(line, sizeof line, file)) {
		char *hash = strrchr(line, ' ');
		if (!hash) continue;
		snprintf(link, sizeof link, "https://linjal.app/patterns#%s", hash + 1);
		Pattern p;
		CHECK(link_read_how(link, &p) == LINK_READ);
		lines++;
	}
	fclose(file);
	CHECK(lines == 800);
}

int main(void) {
	reads_each_version();
	reads_every_fixture();
	copies_a_full_heat_map();
	refuses_a_heap_of_cards();
	refuses_a_heap_of_figures();
	copies_large_shares();
	reads_short_links();
	reads_its_own();
	reads_linjals();
	refuses_others();
	CHECK_DONE();
}
