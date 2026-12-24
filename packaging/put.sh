#!/bin/bash
# Puts the update it came with in place: put.sh <the app's folder>, run by launch.sh from .update/Twinana.
# The files are copied over the old ones, never moved, and VERSION goes last. So whatever a power cut or a pulled card
# leaves half done, the update is still whole in .update, .update/ready still says so, and the next start, which runs
# nothing of the app before this, does it all again.
shopt -s globstar dotglob nullglob
drop() { rm -f "$D/.update/ready"; sync; rm -rf "$D/.update"; sync; }
bytes() { [ ! -f "$1" ] || stat -c %s "$1"; }
put() {
	local D="$1" N="$1/.update/Twinana" from have new f more=0 most=0 room files=()
	from="$(head -n 1 "$D/.update/ready")"; new="$(cat "$N/VERSION")"; have="$(tr -d '\0' < "$D/VERSION" 2>/dev/null)"
	case "$have" in *[!0-9.]*) have= ;; esac	# (not a version at all: what a power cut can leave of the file)
	# another version, copied here by hand since the download: that one stays
	if [ -n "$have" ] && [ "$have" != "$from" ] && [ "$have" != "$new" ]; then drop; return; fi
	cd "$N" || return
	for f in **; do
		[ -f "$f" ] || continue
		cmp -s "$f" "$D/$f" && continue
		files+=("$f")
		more=$((more + $(bytes "$f") - $(bytes "$D/$f") + 0))	# (in the order they're copied: at its most, not at the end)
		[ "$more" -gt "$most" ] && most=$more
	done
	# no room for what it's larger by: the old version, untouched, starts instead, and the app can say so when it's asked
	# to download it again. (One already begun goes on.)
	room=$(df -Pk "$D" | awk 'END { print $4 }')
	if [ ! -e "$D/.update/begun" ] && [ "$((most / 1024 + 4096))" -gt "${room:-0}" ]; then echo "update: not enough space" >&2; drop; return; fi
	: > "$D/.update/begun"; sync
	for f in "${files[@]}"; do
		case "$f" in VERSION | launch.sh) continue ;; esac
		mkdir -p "$D/$(dirname "$f")"
		cp -f "$f" "$D/$f" || { echo "update: $f couldn't be written" >&2; return; }
	done
	# what the new version no longer has
	cd "$D" || return
	for f in bin/** lib/** share/**; do
		[ ! -f "$f" ] || [ -e "$N/$f" ] || rm -f "$f"
	done
	chmod 755 "$D"/*.sh "$D"/bin/* 2>/dev/null
	sync
	if ! cmp -s "$N/launch.sh" "$D/launch.sh"; then
		cp -f "$N/launch.sh" "$D/launch.sh.new" && sync && chmod 755 "$D/launch.sh.new" && mv -f "$D/launch.sh.new" "$D/launch.sh" && sync || return
	fi
	cp -f "$N/VERSION" "$D/VERSION.new" && sync && mv -f "$D/VERSION.new" "$D/VERSION" && sync || return
	echo "update: $new is in place"
	drop
}
put "$1"
exit
