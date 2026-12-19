import { seededRandom } from "../src/lib/math.ts";
for (const n of [0, 1, 2, 22, 33, 64, 65, 500, 1600]) {
	for (const seed of [1, 2, 3]) {
		const next = seededRandom(seed);
		const order = Array.from({ length: n }, (_, i) => i).sort(() => next() - 0.5);
		console.log(n, seed, next().toFixed(17), ...order);
	}
}
// Partly sorted numbers, which take the long steps that wholly random answers seldom do.
for (const seed of [1, 2, 3]) {
	const next = seededRandom(seed);
	const list = Array.from({ length: 900 }, (_, i) => (i % 300) * 4 + Math.floor(next() * 9));
	let count = 0;
	const order = list.map((_, i) => i).sort((a, b) => { count++; return list[a] - list[b]; });
	console.log("runs", seed, count, ...order);
}
