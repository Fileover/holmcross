#!/bin/bash
# make-apk.sh -- the app for Android
#
#     port/android/make-apk.sh            build/android/holmcross.apk, FOR YOUR OWN DEVICE ONLY: the game itself is compiled in it (build/port/wasm/android/libgame.so), so it is never passed on
#     port/android/make-apk.sh kit        build/android/holmcross-kit.apk, which builds the game on the device from the player's own disc image; not one byte of the game is in it
#     port/android/make-apk.sh kittest    build/android/kittest.apk, the same under another name, which lies beside the player's own and leaves it alone (port/tests/android_build.py)
#     port/android/make-apk.sh zigtest    build/android/zigtest.apk, the small app that tries zig on the device; nothing of the game is in that one
#
# In the image wildarms-apk (port/docker/Dockerfile.apk). Before the first: "make -C port WASM=1" in wildarms-wasm and "make -f port/wasm/host.mk HOST=android ..." in wildarms-android.
# Before kit and kittest: "port/setup/make-setup.sh android" in wildarms-kit. Everything is written below build/, which is never committed, the key too. That key is made here at the first
# time and is a throwaway one: Android updates an app only when the new one has the same key. What others get is signed with the lasting one, by sign-apk.sh, which also takes a device over from this one.
set -e -o pipefail
cd "$(dirname "$0")/../.."
what=${1:-holmcross}; name=$what; out=build/android; kit=build/port/setup/android; more=--debug-mode; key=$out/key/throwaway.p12; work=$out/work-$what
case $what in
holmcross) wants=build/port/wasm/android/libgame.so; programs=$wants; name=holmcross ;;
kit)       wants=$kit/assets/parts.txt; programs=$kit/programs/lib*.so; name=holmcross-kit; more= ;;          # nobody looks into the app of a player, not adb either
kittest)   wants=$kit/assets/parts.txt; programs=$kit/programs/lib*.so; name=kittest; more="$more --rename-manifest-package app.holmcross.kittest" ;;
zigtest)   app=port/android/zigtest; java=; libraries=$work/libzig.so ;;
*)         sed -n 2,8p "$0"; exit 2 ;;
esac
[ $what = zigtest ] || { app=port/android/app; java=/opt/apk/sdl2/java; libraries="$programs /opt/apk/sdl2/libSDL2.so"; }
[ $what = zigtest ] || [ -e $wants ] || { echo "no $wants: the top of $0 says what comes before" >&2; exit 1; }
rm -rf "$work"; mkdir -p "$work"/{classes,dex,assets,res/mipmap-xxxhdpi,res/mipmap-anydpi,res/values} $out/key; cp $app/AndroidManifest.xml "$work/"
version=$(sed -n 's/^#define GAME_VERSION  *"\(.*\)"/\1/p' port/sys/places.h)

if [ $what = zigtest ]; then
    # zig, and what it needs of its folder lib/ for Android; our kit takes the place of the C libraries that it has itself (port/android/kit.py)
    tar xf /opt/apk/zig.tar.xz -C "$work"; mv "$work"/zig-* "$work/zig"; mv "$work/zig/zig" "$work/libzig.so"
    ( cd "$work/zig" && rm -rf doc README.md LICENSE lib/{docs,init,build-web,lldb,libcxx,libcxxabi,libtsan,fuzzer.zig,libc} && cp -r /opt/apk/kit android && cp ../../../../$app/piece.c . )
    python3 -I - "$work/zig" "$work/assets/tools.zip" <<'PYEND'
import sys, zipfile
from pathlib import Path
with zipfile.ZipFile(sys.argv[2], 'w', zipfile.ZIP_STORED) as to:        # the package itself is what makes it smaller
    for path in sorted(p for p in Path(sys.argv[1]).rglob('*') if p.is_file()):
        to.write(path, path.relative_to(sys.argv[1]).as_posix())
PYEND
else
    cp -r $app/res "$work/"
    if [ $what = holmcross ]; then mkdir "$work/assets/licences"; cp LICENSE "$work/assets/licences/LICENSE.txt"; echo "This app is for one device only." > "$work/assets/licences/README.txt"; else cp -r $kit/assets/. "$work/assets/"; fi
    cp /opt/apk/sdl2/LICENSE.txt "$work/assets/licences/SDL2.txt"
    mkdir "$work/assets/words"; cp port/words/setup-*.txt "$work/assets/words/"            # Words.java
    [ $what != kittest ] || sed -i 's/android:label="Holmcross"/android:label="Holmcross Test"/' "$work/AndroidManifest.xml"
    python3 port/tools/makeicon.py --android "$work/res/mipmap-xxxhdpi/ground.png" "$work/res/mipmap-xxxhdpi/figure.png"
    cat > "$work/res/mipmap-anydpi/icon.xml" <<'E'
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android"><background android:drawable="@mipmap/ground" /><foreground android:drawable="@mipmap/figure" /></adaptive-icon>
E
fi

echo "Java"
# android.* from Android's own names, java.* from the JDK's list of Java 8, which Android has all of
javac -nowarn -Xlint:-options --release 8 -cp /opt/apk/android-35.jar -d "$work/classes" $(find $app $java -name '*.java') 2> "$work/said" || { cat "$work/said" >&2; exit 1; }
java -cp /opt/apk/r8.jar com.android.tools.r8.D8 --release --min-api 30 --lib /usr/lib/jvm/java-21-openjdk-amd64 --lib /opt/apk/android-35.jar --output "$work/dex" $(find "$work/classes" -name '*.class')

echo "package"
/opt/apk/aapt2 compile --dir "$work/res" -o "$work/res.zip"
/opt/apk/aapt2 link -o "$work/unsigned.apk" -I /opt/apk/android-35.jar --manifest "$work/AndroidManifest.xml" -A "$work/assets" --min-sdk-version 30 --target-sdk-version 35 \
    -0 .xz $more --version-code "$(echo "$version" | awk -F. '{ print $1 * 10000 + $2 * 100 + $3 }')" --version-name "$version" "$work/res.zip"
python3 -I - "$work/unsigned.apk" "$work/dex/classes.dex" $libraries <<'PYEND'
import sys, zipfile
from pathlib import Path
with zipfile.ZipFile(sys.argv[1], 'a', zipfile.ZIP_DEFLATED) as to:
    to.write(sys.argv[2], 'classes.dex')
    for path in sys.argv[3:]:
        to.write(path, 'lib/arm64-v8a/' + Path(path).name)
PYEND

[ -e $key ] || keytool -genkeypair -keystore $key -storetype PKCS12 -storepass throwaway -alias holmcross -keyalg RSA -keysize 3072 -validity 3650 -dname "CN=Holmcross test" 2>/dev/null
zipalign -f 4 "$work/unsigned.apk" "$work/aligned.apk"
apksigner sign --ks $key --ks-pass pass:throwaway --min-sdk-version 30 --out $out/$name.apk "$work/aligned.apk"
rm -rf "$work" $out/$name.apk.idsig
ls -l $out/$name.apk
port/android/check-apk.py $out/$name.apk
[ $what != holmcross ] || echo "For your own device only: the game is in it."
