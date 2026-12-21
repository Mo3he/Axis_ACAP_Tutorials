#!/usr/bin/env sh
# Generate recipes and build every step, as CI does: the guide's code must
# build at every step, not only at the end.
#
#   generator/build-steps.sh [recipe.json...]     (default: recipes/*.json)
#   ARCHS="aarch64 armv7hf" ...                    (default: aarch64; armv7hf for the last step)
# Results: build-steps/<recipe>/; packages in build-steps/<recipe>/eap/.
set -eu
cd "$(dirname "$0")/.."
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
			if (cd "$dir" && ARCH=$arch ./build.sh >"build-$arch.log" 2>&1); then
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
