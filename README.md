# VersionX

A local version control system written in C++17. VersionX answers a practical question. How can a developer save selected file versions, branch cheaply and reconcile independent edits without copying an entire project for each revision?

The engine uses std::filesystem, OpenSSL SHA-256, immutable objects and plain files. It has no Git or database dependency. Build with CMake and test with GoogleTest.

```mermaid
flowchart LR
  Files -->|add| Index -->|commit| Tree
  Tree --> Blobs
  HEAD --> Branch --> Commit --> Tree
  Commit --> Parents
```

[Architecture and six diagrams](docs/architecture.md) · [Implementation gates](docs/plan.md) · [34 interview questions](INTERVIEW_GUIDE.md) · [Resume bullets](docs/resume.md)

## Build

Install CMake 3.24+, a C++17 compiler and OpenSSL development files. CMake uses installed GoogleTest or downloads v1.17.0 for testing. For offline builds install GoogleTest first or set BUILD_TESTING=OFF.

- Debian 12 or Ubuntu 24.04 — install g++, cmake, make, libssl-dev and libgtest-dev.
- macOS — install Xcode command line tools, then brew install cmake openssl@3 googletest. Set OPENSSL_ROOT_DIR to the OpenSSL prefix if necessary.
- Windows — use a matching compiler and OpenSSL ABI. In an MSYS2 UCRT64 terminal install mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,openssl,gtest} with pacman. Use -G Ninja. For MSVC use the vcpkg toolchain as in CI.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
python scripts/demo.py build/vx
```

Add the directory containing vx to PATH. Multi-configuration generators put it under build/Release. On Windows keep the runtime DLLs available. The demo uses Python 3, launches separate CLI processes in a temporary directory and checks the merged file. The library tests require no Python.

Docker builds run the test suite in the builder stage. The final image uses /repo as the working directory.

```sh
docker build -t versionx .
docker run --rm versionx --version
docker run --rm -v "$PWD:/repo" versionx status
```

## Try it in an empty directory

```sh
vx init
vx config user.name "Ayush Singh"
vx config user.email "developer@example.com"
echo alpha > note.txt
vx add .
vx diff --staged
vx commit -m "Save alpha"
vx checkout -b topic
echo beta >> note.txt
vx diff
vx add note.txt
vx commit -m "Append beta"
vx checkout main
vx merge topic
vx log --graph
vx fsck
```

This workflow fast-forwards main. For a divergent history use [the demo](scripts/demo.py). For conflicts, inspect vx status, edit each unresolved file, run vx add PATH and finish with vx merge --continue. Abort discards tracked edits since the merge began.

## Commands

| Invocation | Effect |
|---|---|
| vx --help or vx --version | Print syntax or version |
| vx init | Create .versionx with an unborn main branch |
| vx config --list | Show local identity. Set user.name and user.email as above |
| vx add PATH | Stage a file, directory or . including missing tracked paths |
| vx status | Compare tip, index and disk |
| vx restore --staged PATH | Reset staged paths to the tip, preserving disk |
| vx restore PATH [--force] | Copy one indexed file to disk. Force permits overwriting edits |
| vx commit -m MESSAGE | Commit staged contents using a single-line message |
| vx log [--graph] or vx log --oneline | Traverse both parents, optionally printing edges or abbreviated IDs |
| vx show REV | Print metadata and first-parent diff |
| vx branch [NAME] or vx branch -d NAME | List, create or delete a noncurrent branch. Deletion can abandon history |
| vx checkout [-b] NAME | Switch to an existing or newly created branch |
| vx diff | Compare index with tracked disk files |
| vx diff --staged or vx diff REV REV | Compare tip with index or two snapshots |
| vx merge NAME | Fast-forward or merge a branch into the current branch |
| vx merge --abort or vx merge --continue | Restore starting snapshot or finish staged resolutions |
| vx reset --soft REV | Move current branch only |
| vx reset --mixed REV [--force] | Also replace index. Force allows losing staged content |
| vx reset --hard REV [--force] | Also restore tracked files. Force discards local tracked edits |
| vx revert REV | Append an inverse commit for a non-merge revision |
| vx tag [NAME [REV]] | List or create a lightweight tag |
| vx stash [save] or vx stash list | Save tracked edits or show stored entries |
| vx stash apply or vx stash pop | Restore latest stash on its clean original base. Pop also removes it |
| vx fsck | Check object digests, types, links and roots |
| vx gc --dry-run or vx gc | Preview or remove unreachable objects aged at least 30 days |

REV accepts HEAD, branch, tag or unique lowercase hash prefix of at least four characters. Branches take precedence over tags. Branch names use ASCII letters, digits, dot, underscore and hyphen. Errors return 1. Commands discover the repository from subdirectories.

Root .vxignore supports * and ? against relative paths or basenames, root directory prefixes ending in / and # comment lines. Wildcards can span separators. Already indexed files stay tracked.

## Measured performance

Single Windows x64 Release runs using MSYS2 GCC 16.1 and OpenSSL 3.6.5 in a sandbox. Times in milliseconds. Each temporary repository has ten distinct 1 KiB payloads repeated across a flat directory. The lookup column totals 100 verified blob reads. Diff scans after one file changes. Checkout returns to main after committing that change. Process startup and initial file generation are excluded.

| Files | Init | Add | Commit | 100 reads | Diff | Checkout before | Checkout after |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 11.5 | 70.3 | 35.0 | 21.2 | 25.3 | 372.3 | 75.4 |
| 1,000 | 8.6 | 409.3 | 191.2 | 17.6 | 204.9 | 3,176.7 | 524.0 |
| 10,000 | 8.9 | 3,910.5 | 1,784.0 | 17.1 | 2,391.3 | 36,806.1 | 5,386.2 |

At 10,000 files, 10,240,000 logical payload bytes shared 10,240 unique payload bytes. This synthetic 99.9% reduction excludes metadata, headers and filesystem overhead. Checkout now skips writing unchanged files after a clean check. These are individual observations subject to cache and host variability.

[Baseline CSV](docs/baseline.csv) · [Optimized CSV](docs/results.csv) · [Workload source](tests/benchmark.cpp)

```sh
cmake --build build --target benchmark --config Release
./build/benchmark 2> run.csv
```

## Differences from Git and limitations

VersionX has its own incompatible format, plain objects, a full index, conservative checkout and BFS parent-edge output. It has no network transport, detached HEAD, packs, reflog recovery, executable modes, symlink tracking, rename detection, hooks or Git interoperability. Each repository contains its complete local history. Remote synchronization remains future work.

- Use disposable or backed-up repositories. Per-file renames and a cooperative lock cannot guarantee rollback after a failed multi-file operation. Follow [recovery notes](docs/architecture.md). Do not open hostile repositories or allow concurrent external writers.
- Encoded objects are limited to 128 MiB, tree depth to 128 levels and LCS to eight million cells. Files are buffered in memory. No Myers implementation or comparison is claimed.
- Symlinks are skipped or rejected. File/directory transitions and case collisions may require manual handling. Portable ASCII names are safest. Empty directories and file permissions are outside the model.
- Complex merge histories pick one best base. Binary conflicts keep the local version. Revert conflicts stop before installation. Stash excludes untracked files and refuses a changed base.
- GC uses object modification age. Old objects may be eligible immediately after branch deletion or reset. Tag valuable revisions and preview before sweeping.
- Next priorities are transactional worktree recovery, streaming, broader fuzz and platform testing, then authenticated synchronization.

GitHub Actions defines Windows, Linux and macOS builds with Linux sanitizer flags and build artifacts. Local verification covered Windows. Docker and hosted CI results are pending.
