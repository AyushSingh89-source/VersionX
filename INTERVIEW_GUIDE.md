# VersionX interview guide

Start by running scripts/demo.py and opening [the diagrams](docs/architecture.md). For a live explanation, change one file twice with an add between edits. Show both diff modes, then commit and explain why one edit remains.

### 1. What problem does the index solve?
It freezes the bytes selected for the next snapshot. If I stage A, edit it again and commit, the index still points to the earlier blob. This lets me choose a coherent set of changes across several files.

### 2. Why a content address?
The key is derived from serialized bytes. A lookup splits the digest into a directory prefix and a filename. Reading recomputes the digest, so accidental corruption is detectable without consulting a central database.

### 3. Why SHA-256?
It gives a fixed 32-byte digest with widely available OpenSSL support. VersionX stores 64 lowercase hexadecimal digits for readability. Integrity checks alone cannot authenticate the author or protect a branch pointer from deliberate replacement.

### 4. Why include type and length?
The header separates object categories even for identical payloads. A reader can check that the requested kind and actual body length agree. Binary bytes never need a sentinel delimiter inside a blob.

### 5. What does deduplication actually save?
A thousand paths sharing one payload still need a thousand tree entries, but only one blob payload. The benchmark counts unique content bytes separately from index, tree, headers and filesystem allocation.

### 6. How do trees represent directories?
A tree maps immediate names to typed child IDs. For src/a.cpp, the root links to a src tree, which links to the file blob. Reusing a subtree is safe because changes produce new IDs.

### 7. What makes serialization deterministic?
Ordered maps emit sorted records and writers use binary mode with explicit LF. The same entries yield the same tree regardless of discovery order. Commit timestamps and parents are part of commit identity.

### 8. What is the cost of staging?
For F visited files, B bytes selected and depth D, scanning and hashing take roughly O(FD + B) plus ordered-map work up to O(F log F). Even a single-file add currently scans the directory hierarchy. Streaming and scoped enumeration are future optimizations.

### 9. Why does commit history form a DAG?
A commit refers only to already existing parent IDs. Each new node can point backward into existing history without updating those nodes. A merge adds a second outgoing parent edge. The first commit has none.

### 10. How is HEAD different from a branch?
HEAD stores a symbolic path such as refs/heads/main. That file holds the tip ID. Commit updates the tip while checkout changes the symbolic path. Detached HEAD is outside this format.

### 11. How expensive is branching?
Creating a branch writes one existing hash. Its payload size is independent of project size. Checking out that branch still requires inspecting local files, reading trees and installing changes.

### 12. Why use BFS for history?
A queue visits nearby ancestors first and a visited set avoids repeated work after a merge. With a balanced set this costs O((V+E) log V) plus object I/O and O(V) auxiliary storage. It does not guarantee timestamp order.

### 13. How do abbreviated IDs work?
The first two hex digits select a bucket. The resolver scans matching commit filenames and rejects multiple matches before loading the chosen object. A minimum of four digits limits very short prefixes. Full IDs skip enumeration.

### 14. How do you protect local work?
Checkout compares HEAD with the index and tracked disk bytes with the index. It then checks target paths against untracked files and reads target blobs before writing. Unrelated untracked files survive. A dirty tracked file blocks even an unrelated switch.

### 15. How does LCS find a diff?
Let L(i,j) be the remaining common subsequence length. Equal lines give 1 + L(i+1,j+1). Otherwise take max(L(i+1,j), L(i,j+1)). During traceback, skipping a left line deletes it and skipping a right line inserts it.

### 16. Why limit the LCS matrix?
For N and M lines it needs O(NM) cells and time assuming constant-cost line comparisons. Eight million unsigned cells occupy about 32 MB on this build. Long line comparisons and the original text require additional resources.

### 17. How would Myers improve this?
Myers searches an edit graph by increasing edit distance D, tracking the furthest point on each diagonal and extending runs of equal lines. O((N+M)D) time can be attractive for similar files. Reconstructing edits requires saved frontiers or divide and conquer. VersionX uses LCS only.

### 18. Why preserve line endings?
Splitting off every newline would make a file ending in LF look identical to one missing it. Keeping terminators in line tokens makes the difference visible and enables exact reconstruction of unchanged regions.

### 19. How does a fast-forward work?
If the current tip is the common base, the incoming tip already contains the current history. Install its snapshot and update the current branch pointer. No extra merge node is needed.

### 20. How is the common ancestor selected?
Intersect both reachable sets, then eliminate parents of common commits. The survivors have no newer common descendant. Local BFS breaks ties. This avoids choosing an older shortcut parent solely because it was visited first.

### 21. Why are three versions needed?
If local contains X and incoming contains Y, two versions alone cannot say which changed. If the base was X, incoming changed it and Y wins. If the base was Z, both changed and the line edits need comparison.

### 22. What happens on conflicting insertions?
Two different insertions at the same base position have no obvious ordering. VersionX treats them conservatively as a conflict. Identical replacements at the same range can be applied once.

### 23. How do users finish a conflict?
Status lists unresolved paths. Edit the file, remove the markers, add it and run merge --continue. The persisted MERGE record prevents an ordinary commit bypassing the second parent. Abort discards tracked resolution edits.

### 24. Why avoid binary conflict markers?
Markers can corrupt a binary format. A NUL byte triggers the binary heuristic. VersionX keeps local bytes and records the incoming ID. The user chooses a replacement manually. Some binary formats contain no NUL and evade this heuristic.

### 25. What changes with each reset mode?
Soft moves the branch. Mixed also replaces the index, leaving disk bytes alone. Hard also installs the target tree. The latter two check for potentially discarded work and accept an explicit force option.

### 26. How can revert preserve later edits?
Treat the selected snapshot as the base and its parent as the desired change. Merge that inverse into the current snapshot. Independent later edits survive, conflicts stop the operation and a successful revert appends a commit.

### 27. What does an atomic rename guarantee?
A completed sibling file replaces a target at publication time on supported filesystems. Readers avoid a half-written target. A crash can still leave temporary files, lost buffered writes or different files at different transaction stages.

### 28. Why RAII for locking?
Directory creation acts as the exclusive acquisition step. The lock destructor runs on ordinary return and stack unwinding, avoiding duplicated cleanup code. Process termination may skip the destructor and leave a stale lock.

### 29. What does fsck verify beyond hashes?
It validates typed edges and root references. A valid commit digest does not prove its referenced tree still exists. A scan maps IDs to types, then checks links. With ordered maps this costs roughly O(bytes + (V+E) log V) and O(V+E) metadata space.

### 30. How does garbage collection avoid deleting shared data?
Mark all roots and follow references with a visited set. A blob shared by an abandoned commit and a live tree remains marked. Recent objects also become roots. Sweep only old unmarked IDs after checking the graph.

### 31. Why store two stash trees?
One captures selected changes and the other captures tracked disk content. Restoring only disk bytes would lose the staged boundary. Apply and pop require a clean original base. Pop drops the entry after restoration.

### 32. What risks remain for untrusted input?
Path checks reject traversal, reserved components and symlinks. Files and diff matrices have limits. A hostile process can still race checks, and a highly shared tree can expand substantially. Stronger isolation would require handle-relative access and aggregate expansion budgets.

### 33. What would you improve before synchronization?
Add transaction recovery, stricter schema validation and stress tests. Then negotiate missing IDs, validate received objects in quarantine, authenticate peers and conditionally publish refs only after verifying ancestry and the expected old tip. No transport currently ships.

### 34. How did measurements change the implementation?
The initial installer rewrote even unchanged files. After clean checkout verified the working tree, comparing old and new IDs allowed skipping identical writes. A timestamp regression test checks the behavior. The benchmark still includes scanning and validation, so switching is not constant time.
