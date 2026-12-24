#include "engraving_parts.h"

/* How dark each place in an engraving is: what each light gives it, what stands in that light's way, what the page throws
 * back up, and how closed in it is by what's beside it. Linjal's patternEngravingLight.ts. */

double toned(const Engraving *e, double dark) { return clamp(0.5 + (dark - 0.5) * e->contrast - e->brightness * 0.5, 0, 1); }

double open_at(const Form *forms, int count, const Form *own, Spot at, Spot facing) {
	double open = 1;
	for (const Form *form = forms; form < forms + count; form++) {
		const Reach *reach = &form->reach;
		const double near = (reach->max_x - reach->min_x + reach->max_y - reach->min_y) / 2 + HAIR;
		if (at.x < reach->min_x - near || at.x > reach->max_x + near || at.y < reach->min_y - near || at.y > reach->max_y + near) continue;
		double most = 0;
		for (int i = 0; i < form->shade_count; i++) {
			const Ball *ball = &form->shades[i];
			const double dx = ball->x - at.x, dy = ball->y - at.y, dz = ball->z - at.z, r = ball->r;
			const double faced = dx * facing.x + dy * facing.y + dz * facing.z;
			if (faced <= 0) continue;
			/* Where two things touch, a place may lie a hair inside the other: as shut in as on it. */
			const double square = dx * dx + dy * dy + dz * dz, far = square > r * r ? square : r * r, shut = faced * r * r / (far * sqrt(far));
			if (shut > most) most = shut;
		}
		open *= 1 - fmin(most, 1) * (form == own ? 0.75 : 1);
	}
	return open;
}

double reached_by(const Form *forms, int count, double shadows, const Light *light, const Form *own, Spot at) {
	const double lx = light->x - at.x, ly = light->y - at.y, lz = light->z - at.z, length = sqrt(lx * lx + ly * ly + lz * lz);
	const double far = length > 0 ? length : 1, ux = lx / far, uy = ly / far, uz = lz / far;
	double seen = 1;
	for (const Form *form = forms; form < forms + count; form++) {
		double most = 0;
		for (int i = 0; i < form->shade_count; i++) {
			const Ball *ball = &form->shades[i];
			const double dx = ball->x - at.x, dy = ball->y - at.y, dz = ball->z - at.z, r = ball->r;
			const double ahead = dx * ux + dy * uy + dz * uz, past = form == own ? ahead - r * 0.2 : ahead;
			if (past <= 0 || ahead > far + r) continue;
			const double aside = dx * dx + dy * dy + dz * dz - ahead * ahead, soft = r * 0.12 + ahead * 0.09;
			if (aside >= (r + soft) * (r + soft)) continue;
			/* It comes into the light's way little by little. */
			const double stands = smooth((r + soft - sqrt(fmax(aside, 0))) / (2 * soft)) * fmin(past / (r * 0.3), 1);
			if (stands > most) most = stands;
		}
		seen *= 1 - most * shadows;
	}
	return seen;
}

/* How bright one light makes a place that faces a way, `seen` of it getting there. */
double given_by(const Light *light, double unit, Spot at, Spot n, double open, double seen, double gloss) {
	const double lx = light->x - at.x, ly = light->y - at.y, lz = light->z - at.z, length = sqrt(lx * lx + ly * ly + lz * lz);
	const double far = length > 0 ? length : 1, ux = lx / far, uy = ly / far, uz = lz / far;
	const double facing = ux * n.x + uy * n.y + uz * n.z;
	/* What's thrown back at the side away from the light, which keeps it round. */
	double bright = 0.16 * fmax(-(ux * n.x + uy * n.y) * 0.8 - n.z * 0.25 + 0.1, 0) * open;
	if (facing > 0) {
		const double away = far / unit * 0.75;
		bright += facing * seen * 1.75 / (1 + away * away);
		/* Where it sends the light straight at whoever looks, the paper is left bare. */
		const double half = sqrt(ux * ux + uy * uy + (uz + 1) * (uz + 1));
		if (gloss > 0 && half > 0) bright += seen * pow(fmax((ux * n.x + uy * n.y + (uz + 1) * n.z) / half, 0), 40) * gloss;
	}
	return bright * light->strength;
}

int shading_count(const Plate *plate, int count, int shades) {
	if (*plate->work > MOST_SHADED) return 0;
	*plate->work += shades * (plate->light_count + 1.0);
	return count;
}

Lit lit_form(const Plate *plate, const Form *form) {
	Lit lit = {.plate = plate, .form = form};
	for (int i = 0; i < plate->light_count; i++) {
		lit.lights[i] = plate->lights[i];
		/* In a sky the light is as far before each thing as before the next. */
		if (plate->is_outdoors) lit.lights[i].z += form->shades[0].z;
	}
	return lit;
}

double dark_at(const Lit *lit, Spot at, Spot n, double shut) {
	const Plate *plate = lit->plate;
	const Engraving *e = plate->e;
	const Form *own = lit->form, *forms = plate->is_outdoors ? own : plate->forms;
	const int count = shading_count(plate, plate->is_outdoors ? 1 : plate->form_count, plate->is_outdoors ? own->shade_count : plate->shade_count);
	const double open = open_at(forms, count, own, at, n), darkness = own->own->darkness;
	double bright = AMBIENT * open;
	for (int i = 0; i < plate->light_count; i++) {
		const Light *light = &lit->lights[i];
		const bool is_lit = (light->x - at.x) * n.x + (light->y - at.y) * n.y + (light->z - at.z) * n.z > 0;
		const double seen = is_lit ? reached_by(forms, count, e->shadow_strength, light, own, at) : 0;
		bright += given_by(light, plate->unit, at, n, open, seen, own->heap ? 0 : 2.5);
	}
	double dark = dark_of(bright * (1 - shut * 0.55));
	dark = toned(e, darkness >= 0 ? dark + (1 - dark) * darkness * 0.7 : dark * (1 + darkness * 0.85));
	if (own->heap && own->own->flatness > 0) {
		/* The lower and longer a cloud lies, the softer, gathering towards its foot. */
		const double tall = own->reach.max_y - own->reach.min_y, down = clamp((at.y - own->reach.min_y) / (tall > 0 ? tall : 1), 0, 1);
		dark = lerp(dark, 0.08 + 0.5 * down * down, own->own->flatness * 0.75);
	}
	/* Lifted a little, or in a pale ink they'd only be half lit against the cloth. */
	return plate->is_pale ? 1 - pow(dark, 1.35) : dark;
}
