#!/usr/bin/env bash
# Bumps the Phantom Browser product version and commits it. phantom/VERSION is
# the single source: MAJOR=, MINOR= and PATCH= lines in this order, the format
# build/util/version.py reads, which rejects blank and comment lines. The
# Chromium version in chrome/VERSION is not touched. Push and the tag are done
# by hand; the script prints both commands.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION_FILE="$ROOT/phantom/VERSION"
VERSION_RE=$'^MAJOR=(0|[1-9][0-9]*)\nMINOR=(0|[1-9][0-9]*)\nPATCH=(0|[1-9][0-9]*)$'

die() { echo "bump: $*" >&2; exit 1; }
say() { echo "bump: $*"; }

usage() {
    echo "usage: bump.sh [patch|minor|major]"
    echo
    echo "patch (default)  0.1.0 -> 0.1.1  a Phantom change or release"
    echo "minor            0.1.0 -> 0.2.0  a new Chromium base or an upstream security update"
    echo "major            0.1.0 -> 1.0.0  a change that breaks profile or user data compatibility"
}

# Sets MAJOR, MINOR and PATCH from phantom/VERSION; anything but the three lines
# is red.
read_version() {
    local text
    text="$(<"$VERSION_FILE")"
    [[ "$text" =~ $VERSION_RE ]] || die "$VERSION_FILE is not the three lines MAJOR=, MINOR=, PATCH="
    MAJOR="${BASH_REMATCH[1]}"
    MINOR="${BASH_REMATCH[2]}"
    PATCH="${BASH_REMATCH[3]}"
}

chromium_version() {
    local key value major="" minor="" build="" patch=""
    while IFS='=' read -r key value; do
        case "$key" in
            MAJOR) major="$value" ;;
            MINOR) minor="$value" ;;
            BUILD) build="$value" ;;
            PATCH) patch="$value" ;;
        esac
    done < "$ROOT/chrome/VERSION"
    echo "$major.$minor.$build.$patch"
}

main() {
    local part="${1:-patch}"
    case "$part" in
        patch|minor|major) ;;
        -h|--help) usage; exit 0 ;;
        *) usage; die "unknown part: $part" ;;
    esac
    [ $# -le 1 ] || { usage; die "takes one argument at most"; }
    [ -f "$VERSION_FILE" ] || die "no $VERSION_FILE"
    [ -z "$(git -C "$ROOT" status --porcelain)" ] \
        || die "the tree has changes; the bump commit carries phantom/VERSION alone"

    read_version
    local current="$MAJOR.$MINOR.$PATCH"
    case "$part" in
        major) MAJOR=$((MAJOR + 1)); MINOR=0; PATCH=0 ;;
        minor) MINOR=$((MINOR + 1)); PATCH=0 ;;
        patch) PATCH=$((PATCH + 1)) ;;
    esac
    local next="$MAJOR.$MINOR.$PATCH"

    printf 'MAJOR=%s\nMINOR=%s\nPATCH=%s\n' "$MAJOR" "$MINOR" "$PATCH" > "$VERSION_FILE"
    read_version
    [ "$MAJOR.$MINOR.$PATCH" = "$next" ] || die "phantom/VERSION reads back as $MAJOR.$MINOR.$PATCH, not $next"
    [ "$(git -C "$ROOT" status --porcelain)" = " M phantom/VERSION" ] \
        || die "changes besides phantom/VERSION"

    git -C "$ROOT" add phantom/VERSION
    git -C "$ROOT" commit -q -m "Bump: v$next"

    local chromium
    chromium="$(chromium_version)"
    say "$current -> $next (Chromium $chromium)"
    echo
    echo "Next, by hand:"
    echo "  git -C \"$ROOT\" push origin phantom"
    echo "  git -C \"$ROOT\" tag -s v$next -m \"Phantom Browser $next (Chromium $chromium)\""
    echo "  git -C \"$ROOT\" push origin v$next"
}

main "$@"
