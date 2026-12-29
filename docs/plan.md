# Implementation gates
Use C++17, a library with a thin executable, and isolated temporary repositories. Each step extends the cumulative GoogleTest suite. Build, exercise vx, run CTest and record results before advancing.

1. Discover ancestors, initialize via a temporary directory, serialize writers with a directory lock and validate local identity. Check nested access and repeat initialization.
2. Encode typed length-prefixed objects and sorted directory trees. Test SHA vectors, binary round trips, duplicate writes and tampering.
3. Reuse sorted path maps for the index and snapshots. Compare HEAD/index/disk and prove commits exclude later edits.
4. Traverse parent edges once, resolve prefixes and preflight checkout. Test dirty and untracked protection.
5. Compute bounded LCS edit intervals and render numbered changes. Test additions, deletions and binary handling.
6. Walk both ancestor sets and combine independent edits. Persist unresolved paths and test abort, continue and both parents.
7. Separate reference, index and worktree updates. Test reset modes, restore and inverse commits.
8. Validate object links and references, add lightweight tags and assess further extensions after local checks. Defer network operations pending stability.
9. Repeat tests, package CI and Docker builds, measure synthetic workloads and document internals, demo, interview answers and verified resume claims.

Gate 1 passed on Windows. Initialization and configuration passed. Next, persist snapshots.

Gate 2 passed on Windows. Typed objects and recursive tree reconstruction passed. Next, compare the three file states.

Gate 3 passed on Windows. Staged bytes, deletions, ignore patterns and unstaging passed. Next, branch safety.

Gate 4 passed on Windows. Branch restoration, history and overwrite checks passed. Next, render LCS intervals.

Gate 5 passed on Windows. LCS, binary detection, show and staged deletion passed. Next, merge parent histories.

Gate 6 passed on Windows. Fast-forward, separate line edits, two parents and conflict recovery passed. Next, distinguish pointer moves from inverse commits.

Gate 7 passed on Windows. Reset, restore and history-preserving revert passed. Next, protect roots and verify object edges.

Gate 8 passed on Windows. Tags, stashes, graph verification, interrupted writes and retention were exercised.

Gate 9 passed locally with 13 GoogleTest cases and a separate process demo. Baseline and optimized CSV files contain all three sizes. Docker Desktop was unavailable and hosted CI, Linux sanitizers, macOS and remote synchronization remain unverified or deferred.
