#!/bin/bash
# Runs a program built for this computer with the private libraries: tools/wsl-run.sh <unit|probe|twinana> [args]
ENV_DIR="${ENV_DIR:-$HOME/.cache/banana-twitch}"
P=$1; shift
export TWINANA_ASSETS="${TWINANA_ASSETS:-$(cd "$(dirname "$0")/../assets" && pwd)}"
export LD_LIBRARY_PATH="$ENV_DIR/ff-amd64/lib:$ENV_DIR/amd64/usr/lib/x86_64-linux-gnu:$ENV_DIR/amd64/usr/lib/x86_64-linux-gnu/pulseaudio"
exec "$ENV_DIR/obj-amd64/$P" "$@"
