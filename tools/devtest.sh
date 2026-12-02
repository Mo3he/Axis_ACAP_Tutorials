#!/usr/bin/env bash
#
# Device-test the lesson packages: install each one on real cameras, run it,
# and check that it does what its lesson says. Writes device-tests.json in the
# format ../acap-sign.sh expects before it publishes a release.
#
#   tools/devtest.sh out/ CAM1 [CAM2 ...]
#
# Each CAM is user:password@address, optionally https://user:password@address.
# Packages for an architecture none of the cameras has are recorded as built
# but not device-tested (static_only).

set -uo pipefail
export CAM_QUIET=1 # cam.sh: no request echo in test output

[ $# -ge 2 ] || {
	sed -n '3,12p' "$0" | sed 's/^# \{0,1\}//'
	exit 1
}
DIR=$1
shift
CAMS=("$@")
FAILURES=()
DEVICES='[]'

sha256_of() { shasum -a 256 "$1" 2>/dev/null | cut -d' ' -f1 || sha256sum "$1" | cut -d' ' -f1; }

check() {
	local label=$1
	shift
	if "$@"; then
		echo "    ok   $label"
	else
		echo "    FAIL $label"
		FAILURES+=("$CAM_NAME: $label")
	fi
}

camera() {
	local spec=$1 scheme=http
	case "$spec" in https://*)
		scheme=https
		spec=${spec#https://}
		;;
	esac
	export CAM_SCHEME=$scheme CAM_INSECURE=1
	export CAM_USER=${spec%%:*}
	local rest=${spec#*:}
	export CAM_PASS=${rest%@*} CAM=${rest##*@}
}

cam() { "$(dirname "$0")/cam.sh" "$@"; }
api() { curl -sk --anyauth -u "$CAM_USER:$CAM_PASS" "$CAM_SCHEME://$CAM$1"; }

# Waits up to $3 seconds for the app's own log to contain a line matching $2.
log_has() {
	local app=$1 pattern=$2 wait=${3:-20} i
	for ((i = 0; i < wait; i += 2)); do
		cam logs "$app" 400 | grep "$app\[" | grep -q -- "$pattern" && return 0
		sleep 2
	done
	return 1
}

tested_archs=()
for spec in "${CAMS[@]}"; do
	camera "$spec"
	info=$(cam info) || {
		FAILURES+=("$CAM: cannot reach the camera")
		continue
	}
	arch=$(sed -n 's/.*Architecture=//p' <<<"$info")
	model=$(sed -n 's/.*ProdFullName=//p' <<<"$info")
	firmware=$(sed -n 's/.*Firmware.Version=//p' <<<"$info")
	soc=$(sed -n 's/.*Soc=//p' <<<"$info")
	CAM_NAME="$model ($soc, AXIS OS $firmware)"
	tested_archs+=("$arch")
	echo "== $CAM_NAME"

	for eap in "$DIR"/*_"$arch".eap; do
		[ -f "$eap" ] || continue
		app=$(tar xzf "$eap" -O manifest.json | sed -n 's/.*"appName": *"\([^"]*\)".*/\1/p' | head -1)
		echo "  -- $(basename "$eap") ($app)"
		# A copy with other vendor details can't be upgraded in place.
		cam remove "$app" >/dev/null 2>&1
		check "installs" sh -c "'$(dirname "$0")/cam.sh' install '$eap' | grep -q ': OK'"
		check "starts" sh -c "'$(dirname "$0")/cam.sh' start '$app' | grep -q ': OK'"
		case "$app" in
		tut_hello)
			check "lists larod devices" log_has tut_hello "larod devices:"
			check "finishes" log_has tut_hello "Done. Next"
			;;
		tut_params)
			check "reads its settings" log_has tut_params "Settings: Enabled="
			cam set tut_params Message "devtest $$" >/dev/null
			check "reacts to a changed setting" log_has tut_params "Message='devtest $$'"
			cam set tut_params Message "Hello from parameters" >/dev/null
			;;
		tut_events)
			check "sends its switch state" log_has tut_events "Switch is now"
			check "declares its events" sh -c "curl -sk --anyauth -u '$CAM_USER:$CAM_PASS' -H 'Content-Type: application/soap+xml' \
				-d '<s:Envelope xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\"><s:Body><GetEventInstances xmlns=\"http://www.axis.com/vapix/ws/event1\"/></s:Body></s:Envelope>' \
				'$CAM_SCHEME://$CAM/vapix/services' | grep -q '<tut_events'"
			;;
		tut_webui)
			check "listens on loopback" log_has tut_webui "Web API listening"
			check "answers through the reverse proxy" sh -c "curl -sk --anyauth -u '$CAM_USER:$CAM_PASS' '$CAM_SCHEME://$CAM/local/tut_webui/api/status' | grep -q '\"uptime\"'"
			check "refuses requests without login" sh -c "[ \"\$(curl -sk -o /dev/null -w '%{http_code}' '$CAM_SCHEME://$CAM/local/tut_webui/api/status')\" = 401 ]"
			;;
		tut_debug)
			cam set tut_debug Bug none >/dev/null
			check "runs its heartbeat" log_has tut_debug "Heartbeat 1:"
			;;
		*)
			check "has a test" false
			;;
		esac
		cam stop "$app" >/dev/null 2>&1
	done
	DEVICES=$(jq --arg m "$model" --arg s "$soc" --arg f "$firmware" --arg a "$arch" \
		'. + [{model: $m, soc: $s, firmware: $f, arch: $a}]' <<<"$DEVICES")
done

static_only=()
for eap in "$DIR"/*.eap; do
	arch=${eap%.eap}
	arch=${arch##*_}
	[[ " ${tested_archs[*]} " == *" $arch "* ]] || static_only+=("$(basename "$eap")")
done

packages=$(for f in "$DIR"/*.eap; do jq -n --arg n "$(basename "$f")" --arg s "$(sha256_of "$f")" '{name: $n, sha256: $s}'; done | jq -s .)
failures=$(printf '%s\n' "${FAILURES[@]+"${FAILURES[@]}"}" | jq -R . | jq -s 'map(select(length > 0))')
jq -n --argjson packages "$packages" --argjson devices "$DEVICES" --argjson failures "$failures" \
	--arg static "${static_only[*]+"no test device for: ${static_only[*]}"}" \
	--arg at "$(date -u +%FT%TZ)" --arg host "$(hostname)" \
	'{repo: "Axis_ACAP_Tutorials", passed: ($failures | length == 0), tested_at: $at, host: $host,
	  packages: $packages, devices: $devices, failures: $failures, static_only: $static}' >"$DIR/device-tests.json"

echo
if [ ${#FAILURES[@]} -eq 0 ]; then
	echo "PASSED: $DIR/device-tests.json"
else
	printf 'FAILED:\n'
	printf '  %s\n' "${FAILURES[@]}"
	exit 1
fi
