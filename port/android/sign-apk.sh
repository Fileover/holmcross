#!/bin/bash
# sign-apk.sh -- signs an app that make-apk.sh has made with the lasting key, the one of the apps that others get
#
#     KEY=FOLDER port/android/sign-apk.sh IN.apk OUT.apk             FOLDER has holmcross.p12 and password.txt; it is never in the repository, nor below build/
#     KEY=FOLDER OLD=OTHER.p12 port/android/sign-apk.sh ...          also for a device that has the app with the throwaway key: Android then takes this one for an update, and
#                                                                    the player's files stay. Only for such a device: afterwards it takes those with the lasting key alone.
#
# In the image wildarms-apk. Android updates an app only when the new one has the same key, so everything that is given away has this one, from the first on.
set -e -o pipefail
[ $# = 2 ] && [ -e "$KEY/holmcross.p12" ] && [ -e "$KEY/password.txt" ] || { sed -n 2,8p "$0"; exit 2; }
lasting=(--ks "$KEY/holmcross.p12" --ks-pass "file:$KEY/password.txt")
if [ "$OLD" ]; then
    line=$(mktemp -u); trap 'rm -f "$line"' EXIT
    apksigner rotate --out "$line" --old-signer --ks "$OLD" --ks-pass pass:throwaway --set-rollback false --new-signer "${lasting[@]}"
    apksigner sign --ks "$OLD" --ks-pass pass:throwaway --next-signer "${lasting[@]}" --lineage "$line" --rotation-min-sdk-version 30 --min-sdk-version 30 --out "$2" "$1"
else
    apksigner sign "${lasting[@]}" --min-sdk-version 30 --out "$2" "$1"
fi
rm -f "$2.idsig"
apksigner verify --print-certs --min-sdk-version 30 "$2" | grep -i "SHA-256 digest"
ls -l "$2"
