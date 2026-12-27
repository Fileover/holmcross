#!/bin/bash
# page.sh -- puts all that is given away of a version into one folder, with the text of a page for it: the version, sizes and checksums filled in
#
#     port/setup/page.sh        after make-setup.sh (all systems) and port/android/sign-apk.sh ... build/android/release/holmcross-kit.apk
#
# -> build/release: the four downloads of Setup, Holmcross-android.apk, SHA256SUMS.txt and PAGE.md. It publishes nothing.
set -e
cd "$(dirname "$0")/../.."
version="$(sh port/package/version.sh)"
setup=build/port/setup; apk=build/android/release/holmcross-kit.apk; to=build/release
files="Holmcross-setup-linux.tar.gz Holmcross-setup-windows.zip Holmcross-setup-mac.tar.gz Holmcross-setup-mac-intel.tar.gz"
for file in $files; do
    [ -e "$setup/$file" ] || { echo "page: $setup/$file is not there: make-setup.sh" >&2; exit 1; }
done
[ -e $apk ] || { echo "page: $apk is not there: make-apk.sh kit, then sign-apk.sh" >&2; exit 1; }
# an app of another version than the downloads is not what the page says
for list in linux/files android/assets; do
    grep -q "^version	$version\$" $setup/$list/parts.txt || { echo "page: $setup/$list is not of version $version" >&2; exit 1; }
done
rm -rf $to; mkdir -p $to
for file in $files; do
    cp $setup/$file $to/
done
cp $apk $to/Holmcross-android.apk
cd $to
sha256sum $files Holmcross-android.apk > SHA256SUMS.txt
sed -e '1,/-->/d' -e "s/@VERSION@/$version/g" -e '/^@SUMS@$/{r SHA256SUMS.txt
    d}' ../../port/setup/PAGE.md > PAGE.md
size() {
    sed -i "s/@SIZE $1@/$(stat -c %s "$2" | awk '{ printf "%.0f MB", $1 / 1000000 }')/" PAGE.md
}
size linux Holmcross-setup-linux.tar.gz
size windows Holmcross-setup-windows.zip
size mac Holmcross-setup-mac.tar.gz
size mac-intel Holmcross-setup-mac-intel.tar.gz
size android Holmcross-android.apk
if grep -n '@[A-Z]' PAGE.md; then
    echo "page: something was not filled in" >&2
    exit 1
fi
ls -l
sed -n '/^| for/,/^$/p; /^## Checksums/,$p' PAGE.md
