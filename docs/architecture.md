# Following a change through VersionX

The executable translates exceptions into exit code 1. The library exposes a small Repo context holding root and metadata paths. Free functions share immutable inputs by reference. This keeps algorithms callable from GoogleTest without spawning a process. The CLI demo covers process boundaries.

```mermaid
flowchart LR
  Disk[Working files] -->|add| Index[Persistent path map]
  Index -->|commit| Tree[Root tree]
  Tree --> Commit
  Commit -->|publish ID| Branch
  Branch -->|restore --staged| Index
  Index -->|restore| Disk
```

**src/repo.cpp** discovers the nearest root and serializes commands by creating a lock directory. A scope guard removes it on ordinary exit or exception. Initialization builds a sibling and renames it. A file update writes a sibling temporary file, closes it and renames it. An interrupted command can leave a lock or temporary file. Check for a running writer and back up the repository before manually clearing stale state. Rename protects individual files. There is no multi-file journal or power-loss guarantee.

**src/storage.cpp** computes the SHA-256 digest of the complete encoded object. Two files with equal bytes use one blob. Two subdirectories with identical names and child IDs use one tree. Updating one leaf changes the IDs on its path to the root.

```mermaid
flowchart TD
 C[Commit] --> R[Root tree]
 R -->|src| S[Subtree]
 R -->|copy.txt| B[One blob]
 S -->|original.txt| B
```

### Format

Object path is .versionx/objects/HH/REST using the first two lowercase hex characters as HH. Object bytes begin with ASCII type, a space, decimal body length in bytes and LF. Blob bodies are raw bytes. The other bodies use key, tab, value, LF records sorted by key. Trees map each immediate child name to b or t followed by 64 hex digits. Commits use tree, author, time (Unix seconds), message and optional parent and second fields. Object IDs are implicit. The index stores slash-separated paths and blob IDs. Configuration stores user.name and user.email. Metadata records exclude tabs and newlines in values. This encoding is specific to VersionX.

**src/state.cpp** compares a flattened snapshot to the index for staged changes and the index to a fresh scan for local changes. File contents are captured at add time. A commit reads the index and checks its blobs. No database or Git executable participates.

```mermaid
flowchart RL
 M[Merge] --> L[Local]
 M --> I[Incoming]
 L --> A[Earlier commit]
 I --> A
```

**src/history.cpp** traverses both parents breadth first using a visited set. A branch file contains one ID or is empty before the first commit. Checkout checks for dirty tracked paths, file collisions and invalid objects before installing files. A clean checkout skips writes for identical IDs. HEAD moves after the index.

```mermaid
flowchart LR
 HEAD --> main[refs/heads/main]
 main --> M[Merge]
 topic[refs/heads/topic] --> I[Incoming]
 M --> I
```

**src/diff.cpp** stores suffix LCS lengths. Equal lines extend the diagonal by one. Otherwise the larger of skipping a left or right line wins. Traceback groups consecutive differences into half-open base ranges plus replacement lines. Retaining newline bytes makes the final newline significant. Ties favor deletion.

**src/merge.cpp** intersects ancestor sets, eliminates common nodes that are parents of other common nodes and picks the first remaining node in local BFS order. A common node's parents are also common, so immediate-parent elimination removes all older candidates. Multiple best bases are simplified to one.

```mermaid
flowchart TD
 L[Local ancestry] --> X[Intersection]
 I[Incoming ancestry] --> X
 X --> F[Remove older common parents]
 F --> B[First remaining base]
```

```mermaid
flowchart TD
 B[Base file] --> A[Edits to local]
 B --> D[Edits to incoming]
 A --> U[Sort by base range]
 D --> U
 U -->|disjoint or identical| M[Combined file]
 U -->|overlap| C[Manual resolution]
 C -->|add and continue| P[Two-parent commit]
 M --> P
```

An unchanged side yields to the changed side. Equal outcomes need no choice. Otherwise non-overlapping text edits may compose. Binary conflicts retain the local side and report the incoming blob ID in status. MERGE holds start, incoming and outstanding paths prefixed with !. While merging, add only handles unresolved paths. Explicitly adding a binary path accepts its current bytes or deletion. Text containing the opening marker remains unresolved. Abort reinstalls the start snapshot and discards tracked edits made during resolution.

**src/undo.cpp** uses the same three-way operation with a selected commit as base, current HEAD as local and the selected commit's parent as incoming. A conflict stops before modifying the index or working files.

**src/maintenance.cpp** scans objects and typed edges for fsck. GC starts from refs, index, stash trees and active merge IDs, also preserving objects newer than 30 days and their dependencies. It refuses to sweep when logs contain unknown roots. This is object age, not time since becoming unreachable. A newly reset old commit can therefore already be eligible. Tag important commits and inspect the dry run first. Stashes save separate index and worktree tree IDs against a fixed base.
