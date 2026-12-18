#!/usr/bin/env bash
# Signs, notarizes and packages the app of release-pack.sh. Runs away from the
# build machine and needs no source tree: the tar carries the signing scripts.
#
#   release-sign-mac.sh UNSIGNED_TAR VERSION OUTPUT_DIR
#
# IDENTITY is the signing identity, "Developer ID Application" by default.
# NOTARY_PROFILE names a notarytool keychain profile and NOTARY_KEYCHAIN the
# keychain that holds it; without a profile nothing is sent to Apple.
# DEVELOPMENT=1 with IDENTITY=- signs ad hoc. Such an app does not start: the
# hardened runtime loads a library only from the same team.
#
# sign_chrome.py signs the app. The disk image comes from hdiutil and not from
# its pkg-dmg, which leaves Finder attributes on each file of the app, and
# codesign --strict refuses those.
set -euo pipefail

die() { echo "release-sign: $*" >&2; exit 1; }
say() { echo "release-sign: $*"; }

[ $# -eq 3 ] || die "usage: release-sign-mac.sh UNSIGNED_TAR VERSION OUTPUT_DIR"
tarball="$1"; version="$2"; output="$3"
identity="${IDENTITY:-Developer ID Application}"
case "$version" in *[!0-9.]*|'') die "not a version: $version" ;; esac
[ -f "$tarball" ] || die "no file at $tarball"

notary=()
if [ -n "${NOTARY_PROFILE:-}" ]; then
    notary=(--keychain-profile "$NOTARY_PROFILE")
    [ -z "${NOTARY_KEYCHAIN:-}" ] || notary+=(--keychain "$NOTARY_KEYCHAIN")
fi

mkdir -p "$output"
work="$(mktemp -d "$output/sign.XXXXXX")"
mkdir "$work/input" "$work/signed" "$work/image"
tar -C "$work/input" -xzf "$tarball"

# The app: signed, notarized and stapled.
arguments=(--identity "$identity" --disable-packaging --input "$work/input" --output "$work/signed")
[ -z "${DEVELOPMENT:-}" ] || arguments+=(--development)
if [ ${#notary[@]} -gt 0 ]; then
    arguments+=(--notarize staple)
    for argument in "${notary[@]}"; do arguments+=("--notary-arg=$argument"); done
fi
python3 "$work/input/Phantom Browser Packaging/sign_chrome.py" "${arguments[@]}"
signed="$(find "$work/signed" -maxdepth 2 -name 'Phantom Browser.app' -type d)"
[ -d "$signed" ] || die "expected one signed app, found: $signed"

# The disk image: the app beside a link to /Applications.
case "$(lipo -archs "$signed/Contents/MacOS/Phantom Browser")" in
    arm64) cpu="arm64" ;;
    x86_64) cpu="x64" ;;
    *) die "the app is neither arm64 nor x86_64" ;;
esac
dmg="$output/PhantomBrowser-$version-mac-$cpu.dmg"
ditto "$signed" "$work/image/Phantom Browser.app"
ln -s /Applications "$work/image/Applications"
hdiutil create -quiet -volname "Phantom Browser" -srcfolder "$work/image" -ov -fs HFS+ -format ULMO "$dmg"
if [ "$identity" = - ]; then
    codesign --sign - "$dmg"
else
    codesign --sign "$identity" --timestamp "$dmg"
fi
if [ ${#notary[@]} -gt 0 ]; then
    xcrun notarytool submit "$dmg" "${notary[@]}" --wait
    xcrun stapler staple "$dmg"
fi

# The checks read the image that will be handed out, not the working copy. A
# mount point on another volume than the system one is refused.
mount="$(mktemp -d /tmp/phantom-image.XXXXXX)"
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$mount" "$dmg"
app="$mount/Phantom Browser.app"
status=0
codesign --verify --deep --strict --verbose=1 "$app" || status=1
codesign -dvv "$app" 2>&1 | grep -E '^(Identifier|TeamIdentifier|Authority|Timestamp|CodeDirectory)' || true
if [ ${#notary[@]} -gt 0 ]; then
    xcrun stapler validate "$app" || status=1
    xcrun stapler validate "$dmg" || status=1
    spctl --assess --type execute --verbose=2 "$app" || status=1
    spctl --assess --type open --context context:primary-signature --verbose=2 "$dmg" || status=1
fi
if [ "$cpu" = x64 ] && ! arch -x86_64 /usr/bin/true 2> /dev/null; then
    say "this machine does not run an x86_64 app, --version is left to mac-check"
elif [ "$identity" != - ]; then
    "$app/Contents/MacOS/Phantom Browser" --version || status=1
fi
hdiutil detach -quiet "$mount" || hdiutil detach -quiet -force "$mount"
rmdir "$mount"
[ "$status" = 0 ] || die "the signed image failed a check"

rm -rf "$work"
shasum -a 256 "$dmg"
say "done"
