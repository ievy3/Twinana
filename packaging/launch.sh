#!/bin/bash
# Twinana's start: the Store's tile on the Apps shelf runs it, and so does Twinana.sh on the Ports shelf.
# An update the app has downloaded and checked (src/update.cpp) waits in .update; the new version's own put.sh puts it in
# place here, while nothing of the app is open. This file stays this small and as it is from one version to the next, so
# that no power cut can catch it half written. (Braces: the shell has read all of it before anything is replaced.)
{
	D="$(cd "$(dirname "$0")" && pwd)"
	[ -s "$D/.update/ready" ] && bash "$D/.update/Twinana/put.sh" "$D"
	exec bash "$D/run.sh" "$@"
}
