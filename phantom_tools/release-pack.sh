#!/usr/bin/env bash
# Collects the output of a release build in its dist directory: out/release/dist,
# or out/release-CPU/dist with the --cpu of the other architecture (arm64 on linux,
# x64 on mac).
#   mac    the unsigned app and the packaging directory in one tar; signing and
#          notarization run on another machine (release-sign-mac.sh)
#   linux  the .deb, and a tar.xz with the same files
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

die() { echo "release-pack: $*" >&2; exit 1; }
say() { echo "release-pack: $*"; }

case "$(uname -s)" in Darwin) cpu="arm64" ;; *) cpu="x64" ;; esac
if [ "${1-}" = "--cpu" ]; then cpu="${2-}"; fi
case "$(uname -s)-$cpu" in
    Darwin-arm64) OUT="$ROOT/out/release" ;;
    Darwin-x64) OUT="$ROOT/out/release-x64" ;;
    Linux-x64) OUT="$ROOT/out/release"; deb_arch="amd64" ;;
    Linux-arm64) OUT="$ROOT/out/release-arm64"; deb_arch="arm64" ;;
    *) die "no release package for $(uname -s) with --cpu $cpu" ;;
esac
DIST="$OUT/dist"

version="$(sed -n -E 's/^(MAJOR|MINOR|PATCH)=//p' "$ROOT/phantom/VERSION" | paste -sd. -)"
case "$version" in *[!0-9.]*|'') die "phantom/VERSION does not read as X.Y.Z: $version" ;; esac
chromium="$(sed -n -E 's/^(MAJOR|MINOR|BUILD|PATCH)=//p' "$ROOT/chrome/VERSION" | paste -sd. -)"

# ninja leaves a file that was taken out of the tree in an output directory that
# is built again, so the package is compared with the list of the tree.
check_builtin_extensions() {
    local name expected found
    for name in noscript ublock_origin; do
        expected=$(( $(grep -c "^  \"$name/" "$ROOT/third_party/$name/${name}_files.gni") + 2 ))
        found=$(( $(find "$1/$name" -type f | wc -l) ))
        [ "$found" -eq "$expected" ] \
            || die "$1/$name holds $found files, expected $expected; remove $OUT and build again"
    done
}

rm -rf "$DIST"
mkdir -p "$DIST"

case "$(uname -s)" in
    Darwin)
        app="$OUT/Phantom Browser.app"
        packaging="$OUT/Phantom Browser Packaging"
        [ -d "$app" ] || die "no app at $app"
        [ -f "$packaging/sign_chrome.py" ] || die "no packaging directory, build chrome/installer/mac"
        check_builtin_extensions "$app/Contents/Frameworks/Phantom Browser Framework.framework/Versions/Current/Resources"
        tar -C "$OUT" -czf "$DIST/mac-unsigned.tar.gz" "Phantom Browser.app" "Phantom Browser Packaging"
        ;;
    Linux)
        # The output directory can have the packages of earlier versions.
        set -- "$OUT/phantom-browser-stable_$chromium-${version}_$deb_arch.deb"
        [ -f "$1" ] || die "no $1"
        name="PhantomBrowser-$version-linux-$cpu"
        stage="$(mktemp -d "$OUT/pack.XXXXXX")"
        dpkg-deb -x "$1" "$stage"
        [ -x "$stage/opt/phantom-browser/chrome" ] || die "the package has no /opt/phantom-browser/chrome"
        check_builtin_extensions "$stage/opt/phantom-browser/resources"
        cp "$1" "$DIST/$name.deb"
        mv "$stage/opt/phantom-browser" "$stage/$name"
        # The archive runs from any directory without root, so the sandbox helper
        # carries no setuid bit there; the browser uses user namespaces.
        chmod 0755 "$stage/$name/chrome-sandbox"
        tar -C "$stage" --owner=0 --group=0 -cJf "$DIST/$name.tar.xz" "$name"
        rm -rf "$stage"
        ;;
    *) die "unknown host $(uname -s)" ;;
esac

( cd "$DIST" && if command -v sha256sum > /dev/null; then sha256sum ./*; else shasum -a 256 ./*; fi )
say "version $version, files in ${DIST#"$ROOT"/}"
