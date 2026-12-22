#!/usr/bin/env bash
# Device-test one built step of a recipe on a camera, through the ACAP hub:
# remove an older copy, install the step, run its suite, remove it again.
#
#   tools/devtest-hub.sh <recipe> <step> <arch> <camera-ip> [leave-out]
#   e.g. tools/devtest-hub.sh s1-color-overlay 4 aarch64 192.168.0.155
#        tools/devtest-hub.sh s26-plc-tags 3 aarch64 192.168.0.221 'overlay|events'
#
# leave-out: a pattern of tests to skip, for a step without the last parts.
# Build first (generator/build-steps.sh recipes/<recipe>.json). The hub runs
# the suites it has itself: make them with generator/make-suite.mjs into
# tools/devtest/suites of the workspace (WORKSPACE, default two folders up),
# push, and update the hub. KEEP=1 leaves the app on the camera.
#
# Runs for different cameras can go at the same time.
set -euo pipefail
cd "$(dirname "$0")/.."
[ $# -ge 4 ] || {
	sed -n '2,16p' "$0"
	exit 2
}
RECIPE=$1 STEP=$2 ARCH=$3 IP=$4 LEAVE_OUT=${5:-}
WORKSPACE=${WORKSPACE:-../..}
HUB=$WORKSPACE/tools/hub.sh
APP=$(jq -r .appName "recipes/$RECIPE.json")
STEPS=build-steps/$RECIPE
# Step 1 is the empty app; each part adds one step.
ALL=$(($(jq '.components | length' "recipes/$RECIPE.json") + 1))
[ "$STEP" -ge "$ALL" ] || [ -n "$LEAVE_OUT" ] || {
	echo "step $STEP of $ALL doesn't have all parts: use step $ALL, or name the tests to leave out" >&2
	exit 2
}
PACKAGE=$STEPS/eap/$APP-step-${STEP}_$ARCH.eap
SUITE=$WORKSPACE/tools/devtest/suites/$APP/test_$APP.py
[ -f "$PACKAGE" ] && [ -f "$SUITE" ] || {
	echo "missing: $PACKAGE or $SUITE" >&2
	exit 2
}

# job <api path> <json>: starts a hub job, waits for it (at most 20 minutes),
# prints its last line and fails if it failed.
job() {
	local id state status=running
	id=$("$HUB" post "$1" "$2" | jq -r .id)
	for _ in $(seq 600); do
		sleep 2
		state=$("$HUB" get "/api/job?id=$id" 2>/dev/null) || continue
		status=$(jq -r .status <<<"$state")
		[ "$status" = running ] || [ "$status" = queued ] || break
	done
	jq -r '(.log | map(select(test(" E  | FAILED| ERROR "))) | .[]), .last' <<<"$state"
	[ "$status" = ok ]
}
remove() {
	job /api/app "$(jq -nc --arg ip "$IP" --arg app "$APP" '{ip: $ip, action: "remove", app: $app}')"
}

SCRATCH=$(mktemp -d)
trap 'rm -rf "$SCRATCH"' EXIT
NAME=$(jq -r '.acapPackageConf.setup | (.friendlyName | gsub(" "; "_")) + "_" + (.version | gsub("\\."; "_"))' \
	"$STEPS/$APP-step-$STEP/app/manifest.json")_$ARCH.eap
cp "$PACKAGE" "$SCRATCH/$NAME"
"$HUB" upload "$SCRATCH/$NAME" >/dev/null
TESTS=$(sed -nE 's/^def (test_[a-z0-9_]+).*/\1/p' "$SUITE" | grep -vE "${LEAVE_OUT:-^$}" |
	jq -Rnc --arg f "test_$APP.py" '[inputs | $f + "::" + .]')

remove >/dev/null || true # there may be no older copy
job /api/eap/install "$(jq -nc --arg ip "$IP" --arg name "$NAME" '{ip: $ip, name: $name}')"
result=0
job /api/tests/run "$(jq -nc --arg ip "$IP" --arg app "$APP" --argjson ids "$TESTS" '{ip: $ip, app: $app, ids: $ids}')" || result=1
[ -n "${KEEP:-}" ] || remove
exit $result
