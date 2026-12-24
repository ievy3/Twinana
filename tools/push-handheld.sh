#!/bin/bash
# Installs the newest dist/Twinana-<version>-aarch64.zip on a handheld over SSH, onto its Apps shelf, with the handheld's
# own BananaOS Store (from WSL or Git Bash):   bash tools/push-handheld.sh root@<handheld-ip> [remove]
# The Store tool gets a catalog of this one app, made of packaging/store/catalog-entry.json with the zip beside it as its release,
# and a data folder of its own: the Store's own list and its state aren't touched. Settings are elsewhere and stay.
set -euo pipefail
HOST="${1:-}"; [ -n "$HOST" ] || { echo "usage: tools/push-handheld.sh root@<handheld-ip> [remove]" >&2; exit 2; }
HERE="$(cd "$(dirname "$0")/.." && pwd)"
V="$(cat "$HERE/VERSION")"; DO="install twinana --version $V"; [ "${2:-}" != remove ] || DO="remove twinana"
ZIP="$HERE/dist/Twinana-$V-aarch64.zip"
[ -f "$ZIP" ] || { echo "no bundle: run packaging/build-bundle.sh first" >&2; exit 1; }
PY=	# (Windows has a "python3" that only opens its shop)
for p in python3 python py; do if "$p" -c 'import zipfile' > /dev/null 2>&1; then PY=$p; break; fi; done
[ -n "$PY" ] || { echo "needs Python 3" >&2; exit 1; }
T=/data/.twinana-push	# (on the card: /tmp is memory)
# (as a tar stream: every BusyBox has tar)
"$PY" -I -c '
import hashlib, io, json, sys, tarfile, time
entry, zipped, icon, version = sys.argv[1:]
data = open(zipped, "rb").read()
app = json.load(open(entry, encoding="utf-8"))
app.update(icon="icon.png", screenshots=[], release={"url": "app.zip", "version": version, "sha256": hashlib.sha256(data).hexdigest(), "size": len(data)})
with tarfile.open(fileobj=sys.stdout.buffer, mode="w|") as t:
    for name, b in (("catalog.json", json.dumps({"schema": 1, "name": "Twinana", "apps": [app]}).encode()), ("icon.png", open(icon, "rb").read()), ("app.zip", data)):
        h = tarfile.TarInfo(name)
        h.size, h.mtime = len(b), int(time.time())
        t.addfile(h, io.BytesIO(b))
' "$HERE/packaging/store/catalog-entry.json" "$ZIP" "$HERE/packaging/store/icon.png" "$V" | ssh -o ConnectTimeout=10 "$HOST" "set -e
	store=/usr/share/banana/apps/store/rocknixds-store
	[ -f \$store ] || { echo 'no BananaOS Store on this handheld' >&2; exit 1; }
	trap 'cd /; rm -rf $T; sync' EXIT; trap 'exit 1' HUP INT TERM
	rm -rf $T; mkdir -p $T/data; cd $T; tar -xf -
	pid=\$(ps -o pid,comm | awk '\$2==\"twinana\"{print \$1}')
	if [ -n \"\$pid\" ]; then kill -TERM \$pid; for i in 1 2 3 4 5 6 7 8 9 10; do kill -0 \$pid 2>/dev/null || break; sleep 0.5; done; fi
	export RNDS_STORE_PLATFORM=banana RNDS_STORE_CATALOG=$T/catalog.json RNDS_STORE_DATA=$T/data
	python3 \$store refresh || true
	python3 \$store $DO"
