export const meta = {
  name: 'bad-wallpapers',
  description: 'Study patterns of Skifte: which settings give good and bad wallpapers, then check each rule on fresh throws',
  phases: [
    { title: 'Study', detail: 'one agent per group of about 3 patterns, in four focus colour sets' },
    { title: 'Check', detail: 'fresh eyes: each rule on new throws in all colour sets' },
  ],
}
// args: {lab: 'the full path of python and lab.py', groups: [['A new pattern', 'another'], ...]}, about 3 patterns to a group
const GROUPS = args.groups, LAB = args.lab
const str = { type: 'string' }, strs = { type: 'array', items: str }, num = { type: 'number' }
const list = (properties, required) => ({ type: 'array', items: { type: 'object', properties, required } })
const SCHEMA = { type: 'object', required: ['patterns'], properties: { patterns: list({
  name: str,
  idea: { ...str, description: 'what this pattern is meant to look like at its best, one sentence' },
  verdict: { ...str, description: 'how it does now and what matters most, at most two plain sentences' },
  looked_at: { ...num, description: 'random wallpapers looked at' },
  bad_now: { ...num, description: 'percent of random wallpapers that are bad now' },
  bad_after: { ...num, description: 'percent that would still be bad with your rules' },
  works: list({ title: str, why: str, settings: str, examples: strs }, ['title', 'why', 'settings', 'examples']),
  fails: list({ title: str, why: str, rule: { ...str, description: 'EXPR for lab rule, true for the bad ones; empty if no setting tells' },
    sureness: { enum: ['sure', 'likely', 'taste'] }, hits_random: str, hits_marked_bad: str, hits_marked_good: str, examples: strs },
    ['title', 'why', 'rule', 'sureness', 'hits_random', 'hits_marked_bad', 'hits_marked_good', 'examples']),
  better: list({ title: str, why: str, settings: str, before: str, after: str }, ['title', 'why', 'settings', 'before', 'after']),
  questions: list({ question: str, examples: strs }, ['question', 'examples']),
}, ['name', 'idea', 'verdict', 'looked_at', 'bad_now', 'bad_after', 'works', 'fails', 'better', 'questions']) } }
const BASE = `Skifte is a Windows program that sets random wallpapers. Its owner wants only wallpapers that are, in their words, "clean, pleasing, full, appealing wallpapers, nice patterns which fit the design language of the pattern", without needless weirdness. They'll read the findings next to the pictures and say where you're right or wrong.

Your tool is ${LAB} (run it with --help first). It draws sheets as PNG; open each with Read and really look at every tile. Judge whole wallpapers as they'd look filling a monitor behind desktop icons. Tiles are small, so before you call something too faint, too busy or jagged, look at one with \`show\`. Thin lines and dither look worse in a small tile than on a screen.

What the owner's 4,000 marks and a review of all patterns taught: bad are corners that are all white or black, round glows from the very middle (to one side they're fine), chequerboards and repeating colours that outshine the pattern, spirals of colour, large empty or black areas in patterns meant to fill the screen, few and too aggressive waves, a pattern torn until nobody can tell what it is, random clutter that fights the pattern's idea. Good are smooth gradients, filled screens, calm order. They've changed their mind on Op art and Light bars: all of those were fine, whatever a mark says. Quiet or minimal by design (a poster with much space) is fine. Most of these patterns are liked, so a pattern with nothing wrong is a proper finding: don't invent faults. Colours themselves are mostly fine; judge how the settings use them.

Random throws already leave out what earlier rules caught. Work only with the lab: change no file in any repository, start no servers, run at most two lab commands at a time, and don't use the network. To write a scratch file of your own use your scratchpad directory.

Write for somebody who doesn't know the code: plain, short, concrete titles ("Few steep waves"). Examples are SPECs exactly as the lab takes them (like "Waves:Deep sea:8" or with changes after ";"), ones you looked at yourself, 2 to 4 for each finding. Counts as "12 of 300", from \`lab rule\`.`
const study = g => `${BASE}

Patterns to study: ${g.join(', ')}. For each:
1. \`lab options\` and \`lab marks\`: know its settings and the owner's taste. \`lab examples\`: what its makers picked by hand as its best. They show what the pattern is meant to be and which settings bring that out, so compare what's thrown with them. They aren't all to the owner's taste, some are best moving, and where the two differ the owner's marks count.
2. \`lab deal\` at least 60 random ones in the focus colours (--from 0, 20, 40), and more of a style or setting that looks doubtful (--where).
3. Test the settings: take two or three typical wallpapers and \`sweep\` every setting that random throws vary, over its range (several settings in one go where it makes sense), and each style. Also try those that random throws always leave at one value, and values just outside the usual range: one may look better than what's thrown now. Skip what plainly does nothing here.
4. For each way to be bad, find the setting or combination that causes it and write it as a rule. Run \`lab rule\` and look at both sheets: a rule is good when nearly all it hits is bad. If it hits an example of Linjal, look at that one closely: either the rule is too wide or the example wouldn't do as a wallpaper, and say which under "why". Narrow it until that's so. Don't chase a single unlucky wallpaper.
5. Report what works (2 to 4 entries: the settings to hone in on), what fails (most harmful first), what would be better with settings thrown differently ("better", with a before and an after SPEC; leave it empty if nothing is), and questions only where it's truly the owner's taste.`
const check = (g, found) => `${BASE}

Another reviewer studied these patterns: ${g.join(', ')}. Check their findings with fresh eyes and return the corrected full report in the same form. Their report:
${JSON.stringify(found)}

For each pattern:
1. Every entry under fails: run its rule on throws nobody has looked at (\`lab rule NAME EXPR --from 10000\`) and look at both sheets. Are the hits really bad as wallpapers, or only different? Drop it if they're mostly fine, narrow it if some are, and set sureness honestly. Replace the counts by yours.
2. One pass over all colour sets: \`lab deal NAME --set any --from 10000 --where 'not (RULE or RULE)'\` and again from 10100 (without --where if there are no rules), at least 40 wallpapers. What's still bad there? Add a finding if it has a cause that a rule can name. Estimate bad_now and bad_after from what you counted.
3. Draw each example with \`lab specs\` and see that it shows what it's said to show; replace those that don't. Check that each "better" really is better in two other wallpapers and colours, or drop it.
Keep titles and reasons short and plain. Keep all patterns, also those with nothing wrong.`
const results = await pipeline(GROUPS,
  g => agent(study(g), { label: `study: ${g.join(', ')}`, phase: 'Study', schema: SCHEMA }),
  (found, g) => found && agent(check(g, found), { label: `check: ${g.join(', ')}`, phase: 'Check', schema: SCHEMA })
    .then(r => r ? { checked: true, patterns: r.patterns } : { checked: false, patterns: found.patterns }, () => ({ checked: false, patterns: found.patterns })))
const missing = GROUPS.filter((g, i) => !results[i])
if (missing.length) log(`No result for: ${missing.flat().join(', ')}`)
return { missing: missing.flat(), groups: results.filter(Boolean) }
