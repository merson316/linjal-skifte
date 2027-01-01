#ifndef KINDS_H
#define KINDS_H
#include "link_parts.h"
#include "num.h"
#include "pattern.h"

/* The kinds whose settings are in files of their own, <kind>_own.c. For each:
 * - _default: as they are when nothing is said.
 * - _throw: thrown at random with all that goes with them; `thrown` is what each setting's own throw
 *   is made from, and `in_set` leaves the pattern the colours it has.
 * - _from: out of a link's pattern, whose kind, style, colours and so on have been read before.
 * - _put: into a link, from the comma before their name. */

Sashiko sashiko_default(void);
void sashiko_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead sashiko_from(const Members *top, Pattern *pattern);
void sashiko_put(Writer *w, const Pattern *pattern);

Ridgelines ridgelines_default(void);
void ridgelines_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead ridgelines_from(const Members *top, int version, Pattern *pattern);
void ridgelines_put(Writer *w, const Pattern *pattern);

Weave weave_default(void);
void weave_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead weave_from(const Members *top, Pattern *pattern);
void weave_put(Writer *w, const Pattern *pattern);

OneLine one_line_default(void);
void one_line_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead one_line_from(const Members *top, Pattern *pattern);
void one_line_put(Writer *w, const Pattern *pattern);

OpArt op_art_default(void);
void op_art_throw(Pattern *pattern, Rng *rng, bool in_set); /* all of it at once */
enum LinkRead op_art_from(const Members *top, Pattern *pattern);
void op_art_put(Writer *w, const Pattern *pattern);

City city_default(void);
void city_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead city_from(const Members *top, Pattern *pattern);
void city_put(Writer *w, const Pattern *pattern);

PixelLand pixel_land_default(void);
void pixel_land_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead pixel_land_from(const Members *top, Pattern *pattern);
void pixel_land_put(Writer *w, const Pattern *pattern);

Guilloche guilloche_default(void);
void guilloche_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead guilloche_from(const Members *top, Pattern *pattern);
void guilloche_put(Writer *w, const Pattern *pattern);

Engraving engraving_default(void);
void engraving_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead engraving_from(const Members *top, Pattern *pattern);
void engraving_put(Writer *w, const Pattern *pattern);

Botanical botanical_default(void);
void botanical_wear(Pattern *pattern); /* puts the colours of a set that any kind takes where plants have them */
void botanical_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead botanical_from(const Members *top, Pattern *pattern);
void botanical_put(Writer *w, const Pattern *pattern);

Spectrogram spectrogram_default(void);
void spectrogram_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead spectrogram_from(const Members *top, Pattern *pattern);
void spectrogram_put(Writer *w, const Pattern *pattern);

Scanlines scanlines_default(void);
void scanlines_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead scanlines_from(const Members *top, Pattern *pattern);
void scanlines_put(Writer *w, const Pattern *pattern);
/* Puts colours that weren't made for it in the order a screen takes them in: the one that stands out most against the
 * ground is its light, and the one that does least hangs under that. */
void scanlines_take_colors(Pattern *pattern);

Growth growth_default(void);
void growth_throw(Pattern *pattern, uint32_t thrown);
enum LinkRead growth_from(const Members *top, Pattern *pattern);
void growth_put(Writer *w, const Pattern *pattern);

SplitColor split_color_default(void);
void split_color_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead split_color_from(const Members *top, Pattern *pattern);
void split_color_put(Writer *w, const Pattern *pattern);

LightBars light_bars_default(void);
void light_bars_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead light_bars_from(const Members *top, Pattern *pattern);
void light_bars_put(Writer *w, const Pattern *pattern);

GlassLights glass_lights_default(void);
void glass_lights_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead glass_lights_from(const Members *top, Pattern *pattern);
void glass_lights_put(Writer *w, const Pattern *pattern);

Ascii ascii_default(void);
void ascii_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead ascii_from(const Members *top, Pattern *pattern);
void ascii_put(Writer *w, const Pattern *pattern);

Readouts readouts_default(void);
void readouts_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead readouts_from(const Members *top, Pattern *pattern);
void readouts_put(Writer *w, const Pattern *pattern);

Figures figures_default(void);
void figures_throw(Pattern *pattern, Rng *rng, bool in_set); /* all of it at once */
enum LinkRead figures_from(const Members *top, Pattern *pattern);
void figures_put(Writer *w, const Pattern *pattern);

Turing turing_default(void);
void turing_throw(Pattern *pattern, Rng *rng, bool in_set); /* all of it at once */
enum LinkRead turing_from(const Members *top, Pattern *pattern);
void turing_put(Writer *w, const Pattern *pattern);

Circuit circuit_default(void);
void circuit_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set); /* all of it at once */
enum LinkRead circuit_from(const Members *top, Pattern *pattern);
void circuit_put(Writer *w, const Pattern *pattern);

Coral coral_default(void);
void coral_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead coral_from(const Members *top, Pattern *pattern);
void coral_put(Writer *w, const Pattern *pattern);

Map map_default(void);
void map_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead map_from(const Members *top, Pattern *pattern);
void map_put(Writer *w, const Pattern *pattern);
Flux flux_default(void);
void flux_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead flux_from(const Members *top, Pattern *pattern);
void flux_put(Writer *w, const Pattern *pattern);
Carved carved_default(void);
void carved_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead carved_from(const Members *top, Pattern *pattern);
void carved_put(Writer *w, const Pattern *pattern);
BlackHole black_hole_default(void);
void black_hole_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead black_hole_from(const Members *top, Pattern *pattern);
void black_hole_put(Writer *w, const Pattern *pattern);
Folded folded_default(void);
void folded_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead folded_from(const Members *top, Pattern *pattern);
void folded_put(Writer *w, const Pattern *pattern);
Wireframe wireframe_default(void);
void wireframe_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead wireframe_from(const Members *top, Pattern *pattern);
void wireframe_put(Writer *w, const Pattern *pattern);
Marbling marbling_default(void);
void marbling_throw(Pattern *pattern, Rng *rng, bool in_set); /* all of it at once */
enum LinkRead marbling_from(const Members *top, Pattern *pattern);
void marbling_put(Writer *w, const Pattern *pattern);
MidCentury mid_century_default(void);
void mid_century_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead mid_century_from(const Members *top, Pattern *pattern);
void mid_century_put(Writer *w, const Pattern *pattern);
Petals petals_default(void);
void petals_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead petals_from(const Members *top, Pattern *pattern);
void petals_put(Writer *w, const Pattern *pattern);
Metro metro_default(void);
void metro_throw(Pattern *pattern, uint32_t thrown, Rng *rng, bool in_set);
enum LinkRead metro_from(const Members *top, Pattern *pattern);
void metro_put(Writer *w, const Pattern *pattern);

#endif
