#!/usr/bin/env bash
# Device-test built recipes on the test cameras, through the device-test
# harness on the build host (g3): one harness run per camera and package.
# Afterwards every tested camera is checked for leftover test apps, and the
# scratch folder on g3 is deleted.
#
#   tools/devtest-g3.sh <camera-ip>=<package.eap>[,<package.eap>...] ...
#   e.g. tools/devtest-g3.sh 192.168.0.155=build-steps/s1-color-overlay/eap/color_overlay-step-4_aarch64.eap
#
# The suites come from generator/make-suite.mjs (build-steps/suites); SUITES
# and REPO test another repo's apps the same way (e.g. a track's lessons). The
# harness's device list gives each camera's user and notes; a camera not in
# it needs CAMERA_<ip with _>="<ip> <arch> <user> <note>".
set -euo pipefail
cd "$(dirname "$0")/.."
HOST=${DEVTEST_HOST:-moshe@192.168.2.14}
SCRATCH=sb-devtest-$$
[ $# -gt 0 ] || {
	sed -n '2,13p' "$0"
	exit 2
}

ssh -o BatchMode=yes "$HOST" "rm -rf ~/$SCRATCH && mkdir -p ~/$SCRATCH/eap && cp -a ~/acap/tools/devtest ~/$SCRATCH/devtest"
rsync -a "${SUITES:-build-steps/suites}/" "$HOST:$SCRATCH/devtest/suites/"
rsync -a tools/leftover-apps.py "$HOST:$SCRATCH/"
# ssh joins its arguments into one command line: quote them for the remote shell.
remote() {
	local script=$1
	shift
	ssh -o BatchMode=yes "$HOST" "bash -s -- $(printf '%q ' "$@")" <<<"$script"
}
# The test logs come back (LOGS, default build-steps/devtest-logs) before the
# scratch folder goes, so failures can be read afterwards.
LOGS=${LOGS:-build-steps/devtest-logs}
cleanup() {
	mkdir -p "$LOGS"
	rsync -a --include='*/' --include='pytest-*.log' --include='run.log' --exclude='*' "$HOST:$SCRATCH/" "$LOGS/" 2>/dev/null || true
	ssh -o BatchMode=yes "$HOST" "rm -rf ~/$SCRATCH" || true
}
trap cleanup EXIT

APPS=$(node -e 'const fs=require("fs");console.log(fs.readdirSync("recipes").filter(f=>f.endsWith(".json")).map(f=>JSON.parse(fs.readFileSync("recipes/"+f)).appName).join(","))')
status=0
for spec in "$@"; do
	ip=${spec%%=*}
	override_var="CAMERA_${ip//./_}"
	line=${!override_var:-}
	IFS=, read -r -a packages <<<"${spec#*=}"
	for package in "${packages[@]}"; do
		rsync -a "$package" "$HOST:$SCRATCH/eap/"
		# The harness checks that the version it's given is the package's.
		version=$(tar xzf "$package" -O manifest.json | sed -n 's/.*"version": *"\([^"]*\)".*/\1/p' | head -1)
		echo "######## $ip $(basename "$package")"
		remote "$(
			cat <<'REMOTE'
set -uo pipefail
ip=$1 version=$2 line=$3 package=$4 scratch=$5 repo=$6
cd ~/"$scratch"
conf=conf-$ip
mkdir -p "$conf"
ln -sf ~/.config/acap-build/device.pw "$conf/device.pw"
if [ -n "$line" ]; then
	echo "$line" >"$conf/devices.conf"
else
	grep -E "^$ip " ~/.config/acap-build/devices.conf >"$conf/devices.conf" || { echo "no camera $ip in devices.conf"; exit 1; }
fi
ACAP_DEVTEST_CONF=$PWD/$conf ACAP_BUILD_DIR=$PWD/work-$ip devtest/acap-devtest.sh "$repo" "$version" "$package" >run.log 2>&1
rc=$?
grep -E "ok   test|FAIL|removed|^==.*:" run.log
exit $rc
REMOTE
		)" "$ip" "$version" "$line" "eap/$(basename "$package")" "$SCRATCH" "${REPO:-Axis_ACAP_Tutorials}" || status=1
	done
	# Nothing of ours may stay on the camera.
	remote "$(
		cat <<'REMOTE'
ip=$1 line=$2 scratch=$3
user=$(if [ -n "$line" ]; then echo "$line"; else grep -E "^$ip " ~/.config/acap-build/devices.conf; fi | awk '{print $3}')
DEV_IP=$ip DEV_USER=$user DEV_PW="$(cat ~/.config/acap-build/device.pw)" SB_APPS=$4 docker run --rm --network host \
	-e DEV_IP -e DEV_USER -e DEV_PW -e SB_APPS -e PYTHONPATH=/devtest/py -v "$HOME/$scratch:/sb:ro" -v "$HOME/$scratch/devtest:/devtest:ro" \
	acap-devtest-py python /sb/leftover-apps.py
REMOTE
	)" "$ip" "$line" "$SCRATCH" "$APPS" || status=1
done
exit $status
