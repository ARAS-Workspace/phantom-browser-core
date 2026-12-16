#!/usr/bin/env bash
# Collects the output of a release build in out/release/dist.
#   mac    the unsigned app and the packaging directory in one tar; signing and
#          notarization run on another machine (release-sign-mac.sh)
#   linux  the .deb, and a tar.xz with the same files
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/out/release"
DIST="$OUT/dist"

die() { echo "release-pack: $*" >&2; exit 1; }
say() { echo "release-pack: $*"; }

version="$(sed -n -E 's/^(MAJOR|MINOR|PATCH)=//p' "$ROOT/phantom/VERSION" | paste -sd. -)"
case "$version" in *[!0-9.]*|'') die "phantom/VERSION does not read as X.Y.Z: $version" ;; esac

rm -rf "$DIST"
mkdir -p "$DIST"

case "$(uname -s)" in
    Darwin)
        app="$OUT/Phantom Browser.app"
        packaging="$OUT/Phantom Browser Packaging"
        [ -d "$app" ] || die "no app at $app"
        [ -f "$packaging/sign_chrome.py" ] || die "no packaging directory, build chrome/installer/mac"
        tar -C "$OUT" -czf "$DIST/mac-unsigned.tar.gz" "Phantom Browser.app" "Phantom Browser Packaging"
        ;;
    Linux)
        set -- "$OUT"/phantom-browser-stable_*_amd64.deb
        [ $# -eq 1 ] && [ -f "$1" ] || die "expected one phantom-browser-stable deb in $OUT"
        name="PhantomBrowser-$version-linux-x64"
        cp "$1" "$DIST/$name.deb"
        stage="$(mktemp -d "$OUT/pack.XXXXXX")"
        dpkg-deb -x "$1" "$stage"
        [ -x "$stage/opt/phantom-browser/chrome" ] || die "the package has no /opt/phantom-browser/chrome"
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
