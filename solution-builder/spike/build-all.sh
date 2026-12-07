#!/usr/bin/env sh
# Build every spike recipe for both architectures; packages go to <recipe>/out/.
#   VENDOR=... VENDOR_ID=... ./build-all.sh [recipe...]
set -eu
cd "$(dirname "$0")"
recipes=${*:-$(ls -d s*-*/ | tr -d /)}
for r in $recipes; do
	mkdir -p "$r/out"
	for arch in aarch64 armv7hf; do
		(cd "$r" && ARCH=$arch ./build.sh >"out/build-$arch.log" 2>&1) || { echo "FAIL $r $arch (see $r/out/build-$arch.log)"; exit 1; }
		cp "$r"/build/*.eap "$r/out/"
		echo "ok   $r $arch"
	done
done
