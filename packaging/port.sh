#!/bin/bash
# Twinana on BananaOS's Ports shelf: roms/ports/Twinana.sh, beside the Twinana folder. (On the Apps shelf the Store
# writes the start script itself.)
exec bash "$(cd "$(dirname "$0")" && pwd)/Twinana/launch.sh" "$@"
