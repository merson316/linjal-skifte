import { hashToUnit, seededRandom } from "../src/lib/math.ts";
for (const seed of [0, 1, 4294967295, 999999999 * 2654435761 + 17]) {
	const next = seededRandom(seed);
	console.log(seed, ...Array.from({ length: 5 }, () => next().toFixed(17)));
}
for (const x of [-0.5, 2.5, -2.5, 0.49]) console.log("round", Math.round(x) + 0);
for (const t of ["", "1:0", "4138:27"]) console.log("hash", hashToUnit(t).toFixed(17));
