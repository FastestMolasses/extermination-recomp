#!/bin/bash
# sign_and_notarize.sh - sign Extermination.app with a Developer ID, notarize it with
# Apple, staple the ticket and remake the zip. The hook for a public release
# (docs/MACOS_APP.md "Signing"); it needs the user's Apple Developer account and is
# never run without these variables:
#
#   MACOS_SIGN_IDENTITY  the certificate's name in the keychain,
#                        e.g. "Developer ID Application: Name (TEAMID)"
#   APPLE_ID             the Apple ID that notarizes
#   APPLE_TEAM_ID        the team ID
#   APPLE_APP_PASSWORD   an app-specific password for that Apple ID
#   (or NOTARY_PROFILE   a profile saved with `xcrun notarytool store-credentials`,
#                        instead of the three above)
#
# Usage: tools/macos/sign_and_notarize.sh build/Extermination.app [build/Extermination-<v>-macos.zip]
# Hardened runtime, no entitlements: the app compiles its Metal shaders at run time
# (no JIT needed), reads the controller through GameController and plays movies with
# AVFoundation, none of which needs an entitlement.
set -euo pipefail

APP=${1:?usage: sign_and_notarize.sh <Extermination.app> [zip]}
ZIP=${2:-}
: "${MACOS_SIGN_IDENTITY:?set MACOS_SIGN_IDENTITY (the Developer ID Application certificate)}"
if [[ -z "${NOTARY_PROFILE:-}" ]]; then
    : "${APPLE_ID:?set APPLE_ID, APPLE_TEAM_ID and APPLE_APP_PASSWORD, or NOTARY_PROFILE}"
    : "${APPLE_TEAM_ID:?set APPLE_TEAM_ID}"
    : "${APPLE_APP_PASSWORD:?set APPLE_APP_PASSWORD}"
    AUTH=(--apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD")
else
    AUTH=(--keychain-profile "$NOTARY_PROFILE")
fi

codesign --force --options runtime --timestamp --sign "$MACOS_SIGN_IDENTITY" "$APP"
codesign --verify --strict --verbose=2 "$APP"

WORK=$(mktemp -d)
trap 'rm -rf "${WORK:?}"' EXIT
ditto -c -k --sequesterRsrc --keepParent "$APP" "$WORK/notarize.zip"
xcrun notarytool submit "$WORK/notarize.zip" "${AUTH[@]}" --wait
xcrun stapler staple "$APP"
spctl --assess --type execute --verbose "$APP"

if [[ -n "$ZIP" ]]; then
    rm -f "$ZIP"
    ditto -c -k --sequesterRsrc --keepParent "$APP" "$ZIP"
    echo "sign_and_notarize: $ZIP (signed, notarized, stapled)"
fi
