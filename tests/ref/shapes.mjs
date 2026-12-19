import { makePattern, randomPattern } from "../src/doc/patterns-open.ts";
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
const outlinesOf = (shape) => {
	const at = new Map(shape.points.map((p) => [p.id, [p.x, p.y]]));
	const outlines = [];
	let end = null;
	for (const edge of shape.edges) {
		if (edge.a !== end) outlines.push([]);
		const [a, b] = [at.get(edge.a), at.get(edge.b)];
		const [out, into] = [edge.handleA, edge.handleB];
		outlines.at(-1).push(...(out || into
			? flat(a, [a[0] + (out?.[0] ?? 0), a[1] + (out?.[1] ?? 0)], [b[0] + (into?.[0] ?? 0), b[1] + (into?.[1] ?? 0)], b)
			: [a]));
		end = edge.b;
	}
	return outlines;
};
for (const kind of ["waves", "peaks", "steps", "bubbles", "rings", "dots", "blobs", "wash"]) {
	for (const [w, h] of [[1920, 1080], [1080, 1920]]) {
		for (let seed = 1; seed <= 10; seed++) {
			const { shapes } = makePattern({ ...randomPattern(seed), kind, box: { minX: 0, minY: 0, maxX: w, maxY: h } });
			console.log(kind, w, h, seed, shapes.length);
			for (const { fill, opacity, ...shape } of shapes) {
				if (fill.kind === "radial") {
					console.log("radial", fill.stops[0].color.slice(0, 7) + "ff", fill.gradientCenter[0] * w,
						fill.gradientCenter[1] * h, fill.gradientRadius * Math.max(w, h));
					continue;
				}
				const outlines = outlinesOf(shape), all = outlines.flat();
				console.log("fill", full(fill.color), opacity, outlines.length, all.length,
					all.reduce((s, p) => s + p[0], 0), all.reduce((s, p) => s + p[1], 0),
					all.reduce((s, p) => s + p[0] * p[1], 0) / 1000, ...all.slice(0, 6).flat());
			}
		}
	}
}
