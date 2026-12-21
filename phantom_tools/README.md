# phantom_tools: development and release line

The scripts here build this tree in two ways. The development build serves the
IDE, the debugger, the tests and a fast incremental loop. The release build is
what the release workflow packages. Each has its own flags and build directory.

|                 | development                                                  | release (`--release`)                                        |
|-----------------|--------------------------------------------------------------|--------------------------------------------------------------|
| flags           | `flags-dev.gn`: DCHECK on, LTO and PGO off, `symbol_level=2` | `flags-release-mac.gn`, `flags-release-linux.gn`: official, LTO, PGO, no proprietary codecs |
| build directory | `out/dev`                                                    | `out/release`; `out/release-x64` (mac) and `out/release-arm64` (linux) for the other architecture |

## Scripts

    phantom_tools/core-sync.sh [--release [--cpu arm64|x64]] [verify deps configure compdb]
    phantom_tools/core-build-mac.sh [--release [--cpu arm64|x64]] [-j N] [target...]
    phantom_tools/core-gate-linux.sh [gen check]
    phantom_tools/bump.sh [patch|minor|major]

Stages of `core-sync.sh`:

- **verify** checks the host (Xcode, metal).
- **deps** fetches the depot_tools commit that `DEPS` pins, then runs `gclient sync`.
  If the marker (`phantom_tools/.deps/staging/deps-synced-at`) matches HEAD and the
  dependency trees are in place, it does nothing.
- **configure** runs `gn gen` for `out/dev` with `--fail-on-unused-args` and
  `--export-compile-commands="$COMPDB_TARGETS"`, on every call. ninja regenerates
  `build.ninja` on its own when a gn file changes, but the rule it uses carries
  neither flag, so a run from here is what keeps `compile_commands.json` and the
  unused-argument check current. The arguments file is rewritten only when it
  differs.

  `COMPDB_TARGETS` decides which targets the compilation database covers, and it
  defaults to `chrome`. Without it `gn` writes a command for every target it knows,
  including tests and fuzzers that never ran, and the IDE then reports every file
  those targets would have generated as missing. The list is written into `args.gn`
  as a comment, so changing it re-runs `gn gen`. Widen it when a test binary joins
  the loop, for example `"chrome unit_tests"`.
- **compdb** links `compile_commands.json` at the root of the tree. This is what
  gives the IDE a real understanding of the code.

The build scripts run `prune-builtin-extensions` before ninja. ninja leaves a file
that was taken out of the tree in the build directory; the script removes such
files from the uBlock Origin and NoScript directories there.

`IDE.md` is the CLion how-to: what to set before opening the project, how to open
it, and how to build and debug from inside the IDE.

## Versioning

`phantom/VERSION` holds the Phantom Browser version as `MAJOR=`, `MINOR=` and
`PATCH=` lines, the format `build/util/version.py` reads; a blank or comment
line breaks the build. The settings About page and `chrome://version` show it
next to the Chromium version. `chrome/VERSION` holds the Chromium version, the
one the user agent, the app bundle and the framework path carry.

    phantom_tools/bump.sh [patch|minor|major]

`bump.sh` refuses a tree with changes, rewrites `phantom/VERSION` and commits
`Bump: vX.Y.Z` with that file alone. It prints the push and the signed tag
commands and runs neither. patch is a Phantom change or release, minor a new
Chromium base or an upstream security update, major a change that breaks
profile or user data compatibility.

## Why `.deps/src` is a symlink

Chromium's `DEPS` file writes its paths with a `src/` prefix and does not set
`use_relative_paths`, so gclient's solution name **has to be `src`**. This checkout
sits under a different directory name, so `phantom_tools/.deps/src` is created as a
symlink to the root of this tree and gclient works through it. `core-sync.sh` asserts
that the link really resolves to the root.

`.deps/` is local and is not committed (`phantom_tools/.gitignore`). The dependency
trees gclient leaves in the tree, `out/`, and the generated `compile_commands.json`
are listed in this repository's own `.gitignore`, under a block that names them.
This is a fork: upstream reaches this tree through a loop we control, not through a
merge, so that file is ours to edit.

## The linux gate

This tree is built for mac. Linux is verified, not built: a linux link on a mac
host is not a configuration chromium supports, and the value we want does not
need one.

    phantom_tools/core-gate-linux.sh gen    # gn gen out/dev-linux, target_os=linux
    phantom_tools/core-gate-linux.sh check  # gn check over the same directory

`flags-dev-linux.gn` carries the arguments; `flags-dev.gn` is left alone, since
it holds `use_system_xcode=false`, which only means something on mac.
`out/dev-linux` holds ninja files and nothing else, well under a gigabyte.

Run it before every deletion package. `gn gen` reads every BUILD.gn with
target_os="linux" and resolves every label, which is where two defects appeared
that the mac gates had stayed silent about: a `//media/gpu/chromeos` label with
no BUILD.gn behind it any more, and an unconditional sources row in `ui/aura`,
a file the mac configuration does not load at all because `use_aura` is false
there.

## Linux CI

A push to `ci/build` builds and tests this tree on the self-hosted linux x64
runner (`.github/workflows/phantom-linux-build.yml`). The machine keeps the tree
at `/srv/phantom/core` and the test runs under `/srv/phantom/ci`.

    phantom_tools/core-sync-linux.sh [--release [--cpu x64|arm64]] [verify deps configure]
    phantom_tools/core-build-linux.sh [--release [--cpu x64|arm64]] [-j N] [target...]
    phantom_tools/core-test.sh [-j N] [-b N] [-r N] [-R N] [-C N] [--base DIR] FILTER_JSON RESULT_DIR
    phantom_tools/core-ci-test.sh RUN_NAME

- `core-sync-linux.sh` does for `out/ci` what `core-sync.sh` does for `out/dev`,
  with `flags-ci-linux.gn` and a gclient checkout limited to linux x64 and arm64.
- `core-test.sh` runs the binaries of a filter file under `testing/xvfb.py` and
  keeps the launcher's summaries. A test counts by its last run. With `--base`
  the run fails only on tests that are red now and were not red in the earlier
  run. `-R` runs the failed tests once more with N jobs; `-C` runs the new red
  tests once more, one per process and one at a time, before the verdict.
- `core-ci-test.sh` runs the two CI suites, `ci-filter-unit.json` (`-b 10`) and
  `ci-filter-browser.json` (`-R 8`), each against the last green run of that
  suite (`/srv/phantom/ci/taban-<suite>`), and moves the base of a green suite
  to the new run.

browser_tests runs 32 browsers on one virtual display, and some tests fail only
there. A test that fails beside the others and passes on its own is listed as
flaky and does not fail the run.

The machine's AppArmor profile allows the namespace sandbox to the binaries in
`out/ci` and to no other output directory.

## Releases

A tag `vX.Y.Z` that matches `phantom/VERSION` starts
`.github/workflows/phantom-release.yml`. A push to `ci/release` runs the same jobs
as a trial and creates no GitHub release.

| job           | machine                                         | result                                        |
|---------------|-------------------------------------------------|-----------------------------------------------|
| `mac-build`   | self-hosted mac, tree at `~/phantom/core`       | unsigned app and the packaging scripts for arm64, then for x64 |
| `mac-sign`    | GitHub-hosted `xcode-27`                        | a signed and notarized `.dmg` for each        |
| `mac-check`   | GitHub-hosted `xcode-27` and `macos-15-intel`   | each `.dmg` opened and the browser run once   |
| `linux-build` | self-hosted linux x64, tree at `/srv/phantom/core` | `.deb` and `.tar.xz` for x64, then for arm64 |
| `linux-check` | GitHub-hosted `ubuntu-26.04` and `ubuntu-24.04-arm` | each `.deb` installed, each `.tar.xz` unpacked, the browser run once from both |
| `release`     | GitHub-hosted                                   | draft release with `SHA256SUMS`, tags only    |

The self-hosted machines get no secret. The Developer ID certificate and the
notary account are read in `mac-sign`, on a machine that is discarded after the job.

    phantom_tools/release-pack.sh [--cpu x64|arm64]
    phantom_tools/release-sign-mac.sh UNSIGNED_TAR VERSION OUTPUT_DIR

Chromium brings a linux toolchain for x64 hosts only, so the x64 machine
cross-builds the arm64 package in `out/release-arm64`. The Apple silicon mac
cross-builds the Intel app in `out/release-x64`.

`release-pack.sh` collects the output in the `dist` directory of the build.
`release-sign-mac.sh` names the `.dmg` after the architecture of the app. It
signs with `IDENTITY` and notarizes when `NOTARY_PROFILE` names a notarytool
keychain profile. `DEVELOPMENT=1 IDENTITY=-` gives an ad hoc signed image for a
local check.

The `.deb` installs an AppArmor profile that allows the namespace sandbox. The
`.tar.xz` has none, so it needs a distribution that does not restrict user
namespaces.
