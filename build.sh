#!/usr/bin/env sh
#
# Build one or more lessons into ./out as installable .eap packages.
#
#   ./build.sh 02-classify          # one lesson
#   ./build.sh all                  # every lesson
#   ./build.sh                      # list the lessons
#
# Environment:
#   RUNTIME=docker|podman   force a container runtime (default: auto-detect)
#   ARCH=aarch64|armv7hf    target architecture (default: aarch64)
#   VENDOR_ID=<id>          your Developer Mode vendorId (needed on AXIS OS 13)

set -eu

REPO_ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
RUNTIME=${RUNTIME:-}
ARCH=${ARCH:-aarch64}
VENDOR_ID=${VENDOR_ID:-}

list_lessons() {
	for dir in "$REPO_ROOT"/lessons/[0-9][0-9]-*/; do
		[ -f "$dir/Dockerfile" ] && basename "$dir"
	done
}

if [ $# -eq 0 ]; then
	echo "Usage: ./build.sh <lesson|all>"
	echo
	echo "Lessons:"
	list_lessons | sed 's/^/  /'
	exit 1
fi

if [ -z "$RUNTIME" ]; then
	if command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; then
		RUNTIME=docker
	elif command -v podman >/dev/null 2>&1; then
		RUNTIME=podman
	else
		echo "Error: neither Docker nor Podman is available. See docs/00-setup.md" >&2
		exit 1
	fi
fi

if [ "$1" = all ]; then
	set -- $(list_lessons)
fi

mkdir -p "$REPO_ROOT/out"

for lesson in "$@"; do
	lesson=${lesson%/}
	lesson=${lesson#lessons/}
	if [ ! -f "$REPO_ROOT/lessons/$lesson/Dockerfile" ]; then
		echo "Error: no lesson called '$lesson'. Run ./build.sh to list them." >&2
		exit 1
	fi

	tag="acap-tutorial-$lesson-$ARCH"
	echo "==> Building $lesson for $ARCH with $RUNTIME"
	# The build context is the repository root so lessons can share lessons/common.
	# The SDK image is only published for x86-64; Apple silicon and other ARM
	# computers run it through emulation.
	"$RUNTIME" build \
		--platform linux/amd64 \
		--build-arg ARCH="$ARCH" \
		--build-arg VENDOR_ID="$VENDOR_ID" \
		--target build \
		-f "$REPO_ROOT/lessons/$lesson/Dockerfile" \
		-t "$tag" \
		"$REPO_ROOT"

	container=$("$RUNTIME" create --platform linux/amd64 "$tag")
	staging="$REPO_ROOT/out/.staging"
	rm -rf "$staging"
	mkdir -p "$staging"
	"$RUNTIME" cp "$container:/opt/app/." "$staging/"
	"$RUNTIME" rm "$container" >/dev/null
	find "$staging" -maxdepth 1 -name '*.eap' -exec mv {} "$REPO_ROOT/out/" \;
	rm -rf "$staging"
done

echo
echo "Packages in ./out:"
ls -1 "$REPO_ROOT"/out/*.eap
