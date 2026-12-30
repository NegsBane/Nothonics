// eagletwoheaded: the eagle with a broader body and two heads, after its own sheet. How to build it again: bird.cjs beside this
require('./eagle.cjs')('eagletwoheaded', { heads: 2, apart: 130, wing: 66, wide: 1.26, legs: 16, fan: 3, slim: .92 }, process.argv[2] ? process.argv.slice(2) : null);
