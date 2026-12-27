#ifndef ASCII_H
#define ASCII_H
#include <stdint.h>

#include "basics.h"

/* What only ASCII goes by (AsciiSchema in Linjal's schema.ts). */
enum AsciiScene { ASCII_PLANET, ASCII_FIRE, ASCII_RAIN, ASCII_DONUT, ASCII_LINKS, ASCII_CUBE, ASCII_GEM, ASCII_SEA, ASCII_TUNNEL, ASCII_CLOUDS,
	ASCII_GALAXY, ASCII_LAVA, ASCII_MOUNTAINS, ASCII_HEART, ASCII_EYE, ASCII_RIPPLES, ASCII_HEAD, ASCII_SCENES };
enum AsciiSet { TYPED_CLASSIC, TYPED_CODE, TYPED_DOTS, TYPED_BLOCKS, TYPED_BINARY, TYPED_NUMBERS, TYPED_LETTERS, TYPED_SLASHES, TYPED_BRACKETS,
	TYPED_ARROWS, TYPED_CARDS, TYPED_STARS, ASCII_SETS };
enum { PICKED_BRIGHTNESS, PICKED_CHANCE };
enum { TYPED_AUTO, TYPED_LIGHT, TYPED_SHADOW };
enum { COLORED_BRIGHTNESS, COLORED_DOWN, COLORED_ACROSS, COLORED_ROUND, COLORED_CHANCE };
enum { MOST_ASCII_SCENES = 12 };

typedef struct {
	char id[ID_ROOM];
	int scene;
	double x, y, size, strength, angle, pace;
} AsciiPart;

typedef struct {
	bool deals_scenes; /* the style's own, as the seed has it: then `scenes` aren't there */
	bool is_bold, has_accent;
	int characters, picked_by, typed, color_by, scene_count;
	double character_scale, letter_spacing, line_spacing, brightness, contrast, fade, backlight, glow_strength, glow_reach, swell, edge_strength,
		unrest, dust, loss, chunk, glitch, wave, twist, mirror_count, bulge, beat_count;
	AsciiPart scenes[MOST_ASCII_SCENES];
} Ascii;

extern const AsciiPart USUAL_ASCII_PART;

/* The characters of a keyboard, ~ for a degree sign and ^ for a times sign, and their outlines one after another: 1,000 units to a character's height, y down, from
 * the middle of its cell. Steps are as in lettering.h. First comes the bold one, and after its end how much further on
 * each point of the thin one lies, from how much the one before did; or, where the end has 1 in it, the thin one whole. */
extern const char ASCII_TYPED[];
extern const uint8_t ASCII_STEPS[];

#endif
