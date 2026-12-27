#!/bin/sh
# licences.sh FOLDER ZIG -- the licences of all that is in the app for Android, for its page "Licences"; for port/setup/make-setup.sh, in the image wildarms-kit
set -e
sh port/package/licences.sh "$1"
cp "$2/LICENSE" "$1/zig.txt"
cp /opt/zig/lib/libcxx/LICENSE.TXT "$1/llvm.txt"
cp /opt/zig/lib/libc/musl/COPYRIGHT "$1/musl-wabt.txt"
cp /opt/android/licences/bionic.txt /opt/android/licences/apache.txt "$1/"
cat >> "$1/README.txt" <<'END'

And only for building the game on the device:

zig.txt             zig 0.17.1, the compiler, cut to what Android needs; it has in it:
llvm.txt            clang, lld and the libraries of LLVM 22, which also are in WASI's
musl-wabt.txt       musl, in WABT's programs
bionic.txt          Android's C library: its headers and the names of its functions
apache.txt          the Apache License 2.0: Android's header for Java (jni.h)
END
