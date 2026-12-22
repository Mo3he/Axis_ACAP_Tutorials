#!/usr/bin/env sh
# Generate recipes and build every step, as CI does: the guide's code must
# build at every step, not only at the end.
#
#   generator/build-steps.sh [recipe.json...]     (default: recipes/*.json)
#   ARCHS="aarch64 armv7hf" ...                    (default: aarch64; armv7hf for the last step)
# Results: build-steps/<recipe>/; packages in build-steps/<recipe>/eap/.
set -eu
cd "$(dirname "$0")/.."

# GitHub limits downloads (429), and a run fetches the same sources many times.
build() {
	for wait in ${RETRY_WAITS:-60 180 300} no; do
		(cd "$1" && ARCH=$2 ./build.sh >"build-$2.log" 2>&1) && return 0
		if [ "$wait" = no ] || ! grep -q 'returned error: 429' "$1/build-$2.log"; then
			return 1
		fi
		echo "wait $(basename "$1") $2: too many downloads, again in $wait s"
		sleep "$wait"
	done
}

recipes=${*:-$(ls recipes/*.json)}
for r in $recipes; do
	name=$(basename "$r" .json)
	out="build-steps/$name"
	node generator/cli.mjs "$r" "$out" >/dev/null
	mkdir -p "$out/eap"
	steps=$(ls -d "$out"/*-step-* | sort -V)
	last=$(echo "$steps" | tail -1)
	for dir in $steps; do
		archs=${ARCHS:-aarch64}
		[ "$dir" = "$last" ] && [ -z "${ARCHS:-}" ] && archs="aarch64 armv7hf"
		for arch in $archs; do
			if build "$dir" "$arch"; then
				cp "$dir"/build/*.eap "$out/eap/$(basename "$dir")_$arch.eap"
				echo "ok   $(basename "$dir") $arch"
			else
				echo "FAIL $(basename "$dir") $arch (see $dir/build-$arch.log)"
				tail -n 40 "$dir/build-$arch.log" # CI keeps no files
				exit 1
			fi
		done
	done
done
