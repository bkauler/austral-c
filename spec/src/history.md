# History {#history}

**The Austral Language Specification.** By Fernando Borretti, 2021–2026.
Published by the Austral project, <https://austral-lang.org/>. The version used
here is from <https://github.com/austral/austral.github.io>, commit 7e7e323.

**The austral-c Language Specification.** 2026–2027. By Fernando Borretti, modified
by the austral-c project. Published at <https://github.com/bkauler/austral-c>.
Changes:

1. `is`, the full stop after `end module`, the word `body`, and the `module`
   and `end module` lines are optional. Examples were updated to match, without
   the indentation inside modules.
2. Semicolons are no longer required: a statement ends at the end of its line.
   They were removed from the examples and the maths.
3. The [syntax rationale](#rationale-syntax) was revised to match.
4. The [grammar](#syntax) was rewritten from the austral-c parser.
5. `end` can name what it closes, and the examples and maths now do so.
6. A section on [the module line](#module-line) was added. In the
   [module examples](#module-examples), stray commas in a record were removed, a missing universe was added,
   and `pragma Unsafe_Module` was moved above the `module` line.
7. `n-1`, without spaces, is a subtraction.

The pseudo-code in the rationale, which is not Austral, was left as it was.
