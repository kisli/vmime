#!/bin/sh
#
# Runs the integration tests: builds them, starts fresh servers, runs the
# tests and stops the servers (see README.md)
#
# Usage: run.sh [--keep] <build-dir>
#
#   --keep: do not stop the servers at the end
#

set -eu

usage() {
	echo "Usage: $0 [--keep] <build-dir>" >&2
	exit 2
}

keep=0

if [ "${1:-}" = "--keep" ]; then
	keep=1
	shift
fi

[ $# -eq 1 ] || usage

testsDir="$(cd "$(dirname "$0")" && pwd)"
srcDir="$(cd "$testsDir/../.." && pwd)"
buildDir="$1"

compose() {
	docker compose -f "$testsDir/compose.yml" "$@"
}

# Build the tests (the other options of the build directory are kept)
cmake -S "$srcDir" -B "$buildDir" -DVMIME_BUILD_TESTS=ON -DVMIME_BUILD_INTEGRATION_TESTS=ON
cmake --build "$buildDir" --target run-integration-tests --parallel "$(nproc)"

# Certificates of the servers, generated again if they expire within a day
if ! openssl x509 -checkend 86400 -noout -in "$testsDir/certs/server.crt" > /dev/null 2>&1; then
	"$testsDir/gen-certs.sh"
fi

if [ $keep -eq 0 ]; then
	trap 'compose down' EXIT
fi

# Fresh servers: empty mailboxes, and the current certificates
compose up -d --wait --build --force-recreate

# Run the tests, with the protocol trace in a file
trace="$buildDir/integration-trace.log"
status=0

VMIME_INTEGRATION_TRACE=1 "$buildDir/build/bin/run-integration-tests" 2> "$trace" || status=$?

if [ $status -ne 0 ]; then
	compose logs
	echo "Protocol trace: $trace" >&2
fi

exit $status
