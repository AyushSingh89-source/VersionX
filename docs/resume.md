# Resume bullets

- Built VersionX, a C++17 version control CLI with OpenSSL SHA-256 content addressing, recursive snapshot trees and persistent staging, storing 10,000 synthetic files as 10 unique blob payloads.
- Implemented commit DAG traversal, LCS-based diffs and three-way merging with conflict recovery, validated through 13 GoogleTest cases and a multi-process CLI demo.
- Reduced measured checkout time from 36.81 s to 5.39 s for a one-file change in a 10,000-file Windows benchmark by skipping unchanged writes after worktree validation.
