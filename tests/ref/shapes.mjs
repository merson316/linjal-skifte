import { APART } from "../src/doc/patternParts.ts";
import { makePattern, PATTERN_KINDS, randomPattern, takesOutlines } from "../src/doc/patterns.ts";
const full = (c) => (c.length === 7 ? `${c}ff` : c);
// The same cutting of curves as scene.c: to within 0.05 of where they lie.
const flat = ([ax, ay], [bx, by], [cx, cy], [dx, dy]) => {
	const bend = Math.max(Math.hypot(ax - 2 * bx + cx, ay - 2 * by + cy), Math.hypot(bx - 2 * cx + dx, by - 2 * cy + dy));
	const n = Math.max(Math.ceil(Math.sqrt((bend * 0.75) / 0.05)), 1);
	return Array.from({ length: n }, (_, i) => {
		const t = i / n, u = 1 - t;
		const mix = (a, b, c, d) => u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * c + t * t * t * d;
		return [mix(ax, bx, cx, dx), mix(ay, by, cy, dy)];
	});
};
const partsOf = ({ points, edges }) => {
	const at = new Map(points.map((p) => [p.id, [p.x, p.y]]));
	return edges.filter((edge) => !edge.isHidden).map((edge) => {
		const [a, b] = [at.get(edge.a), at.get(edge.b)];
		const [out, into] = [edge.handleA, edge.handleB];
		return { edge, to: b, spots: out || into
			? flat(a, [a[0] + (out?.[0] ?? 0), a[1] + (out?.[1] ?? 0)], [b[0] + (into?.[0] ?? 0), b[1] + (into?.[1] ?? 0)], b)
			: [a] };
	});
};
const outlinesOf = (shape) => {
	const outlines = [];
	let end = null;
	for (const { edge, spots } of partsOf(shape)) {
		if (edge.a !== end) outlines.push([]);
		outlines.at(-1).push(...spots);
		end = edge.b;
	}
	return outlines;
};
// Sums over sides, which don't depend on their order or on which way they run.
const sums = (sides) => sides.reduce(([length, x, y], [a, b]) => {
	const l = Math.hypot(b[0] - a[0], b[1] - a[1]);
	return [length + l, x + (l * (a[0] + b[0])) / 2000, y + (l * (a[1] + b[1])) / 2000];
}, [0, 0, 0]);
const areaOf = (o) => o.reduce((s, a, i) => s + a[0] * o[(i + 1) % o.length][1] - o[(i + 1) % o.length][0] * a[1], 0) / 2;
for (const { id: kind, family } of PATTERN_KINDS) {
	if (family === "mesh") continue;
	for (const [w, h] of [[1920, 1080], [1080, 1920]]) {
		for (let seed = 1; seed <= 12; seed++) {
			const p = randomPattern(seed, kind);
			if (takesOutlines(p)) p.hasLines = seed % 3 === 0;
			const { shapes } = makePattern({ ...p, box: { minX: 0, minY: 0, maxX: w, maxY: h } });
			const lines = [];
			for (const shape of shapes) {
				const { fill, stroke, opacity } = shape;
				if (fill?.kind === "radial") {
					lines.push(["radial", fill.stops[0].color.slice(0, 7) + "ff", fill.gradientCenter[0] * w,
						fill.gradientCenter[1] * h, fill.gradientRadius * Math.max(w, h)]);
					continue;
				}
				if (fill) {
					const outlines = outlinesOf(APART.get(shape.edges[0]?.id) ?? shape), all = outlines.flat();
					lines.push(["fill", full(fill.color), opacity, outlines.length, all.length,
						Object.values(shape.surfaces).filter((one) => one === null).length,
						outlines.reduce((s, o) => s + Math.abs(areaOf(o)), 0),
						...sums(outlines.flatMap((o) => o.map((a, i) => [a, o[(i + 1) % o.length]])))]);
				}
				if (stroke.enabled) {
					const sides = partsOf(shape).flatMap(({ spots, to }) => spots.map((a, i) => [a, spots[i + 1] ?? to]));
					lines.push(["line", opacity, stroke.width, stroke.cap, stroke.dashLength, stroke.dashGap,
						stroke.widthProfile.length, ...(stroke.paint.kind === "linear"
							? [stroke.paint.gradientAngle, ...stroke.paint.stops.map((stop) => full(stop.color))] : [full(stroke.paint.color)]),
						...sums(sides)]);
				}
			}
			console.log(kind, w, h, seed, lines.length);
			lines.forEach((line, i) => {
				if (i < 16 || i >= lines.length - 6) console.log(...line);
			});
		}
	}
}
