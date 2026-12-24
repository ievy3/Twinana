#!/bin/bash
# Prepares the build environment in WSL/Ubuntu 24.04 without root: everything goes under $ENV_DIR, nothing is installed
# into the system. Needs g++, aarch64-linux-gnu-g++ (gcc 13, glibc 2.39: older than BananaOS's 2.41), make, curl, and
# apt that knows the arm64 packages: docs/build.md has the commands for all of it.
#   $ENV_DIR/amd64   SDL2, SDL2_ttf for a run on this computer
#   $ENV_DIR/arm64   the same to link against for the handheld (BananaOS brings its own at run time)
#   $ENV_DIR/ff-*    FFmpeg cut down to H.264 + AAC in MPEG-TS/fMP4, shared libraries (LGPL)
# The parts don't depend on each other and run at the same time; each leaves a stamp, so a second run is instant.
set -euo pipefail
ENV_DIR="${ENV_DIR:-$HOME/.cache/banana-twitch}"
FFMPEG_VERSION=7.1.1
JOBS="${JOBS:-4}"
missing=""
for p in g++ aarch64-linux-gnu-g++ make curl; do command -v $p > /dev/null || missing="$missing $p"; done
dpkg --print-foreign-architectures | grep -qx arm64 || missing="$missing arm64-packages"
[ -z "$missing" ] || { echo "missing:$missing (docs/build.md says how to get them)" >&2; exit 1; }
mkdir -p "$ENV_DIR/log"; cd "$ENV_DIR"

debs() { # arch packages...: the packages and whatever of their needs isn't on the system, unpacked into $ENV_DIR/arch
	local arch=$1; shift
	[ -f "$arch/.stamp" ] && return 0
	mkdir -p "$arch/debs"; local names=() p
	for p in "$@"; do names+=("$p:$arch"); done
	# (--print-uris only prints: no root, no change to the system)
	apt-get --print-uris -y --no-install-recommends install "${names[@]}" 2>/dev/null | awk -F"'" '/^.http/ {print $2}' | sort -u > "$arch/uris"
	for p in "$@"; do apt-get --print-uris download "$p:$arch" 2>/dev/null | awk -F"'" '/http/ {print $2}'; done >> "$arch/uris"
	sort -u -o "$arch/uris" "$arch/uris"
	(cd "$arch/debs" && xargs -P 6 -n 4 curl -fsSL --retry 2 --remote-name-all < ../uris)
	for p in "$arch"/debs/*.deb; do dpkg -x "$p" "$arch"; done
	touch "$arch/.stamp"
}

fonts() {
	[ -f fonts/.stamp ] && return 0
	mkdir -p fonts/debs
	(cd fonts/debs && apt-get download fonts-noto-cjk fonts-noto-color-emoji >/dev/null 2>&1)
	for p in fonts/debs/*.deb; do dpkg -x "$p" fonts; done
	touch fonts/.stamp
}

# (hevc: FFmpeg 7.1's h264 decoder calls a function that is only built with it. -z defs: such a hole fails here, at the
# link, and not on the handheld. The prefix is written into the libraries: not the builder's home folder)
ffmpeg_build() { # name configure-args...
	local name=$1; shift
	[ "$(cat "ff-$name/.stamp" 2>/dev/null)" = "$FFMPEG_VERSION h264,hevc,aac 2" ] && return 0
	mkdir -p "build-ff-$name"; cd "build-ff-$name"
	"../ffmpeg-$FFMPEG_VERSION/configure" --prefix=/ --enable-shared --disable-static --disable-everything \
		--disable-autodetect --disable-programs --disable-doc --disable-network --disable-avdevice --disable-avfilter \
		--disable-swscale --disable-postproc --disable-debug --enable-pthreads \
		--enable-decoder=h264,hevc,aac --extra-ldsoflags=-Wl,-z,defs --enable-parser=h264,aac --enable-demuxer=mpegts,mov,aac "$@"
	# (the map, too: one file's whole path would be in an assertion. Not through configure, which keeps its arguments in
	# the library as well)
	local here=(ECFLAGS="-ffile-prefix-map=$ENV_DIR/=")
	make -j"$JOBS" "${here[@]}"; make install "${here[@]}" DESTDIR="$ENV_DIR/ff-$name"
	echo "$FFMPEG_VERSION h264,hevc,aac 2" > "../ff-$name/.stamp"; cd ..
}
ffmpeg_all() {
	if [ ! -d "ffmpeg-$FFMPEG_VERSION" ]; then
		curl -fsSL "https://ffmpeg.org/releases/ffmpeg-$FFMPEG_VERSION.tar.xz" -o ffmpeg.tar.xz
		mkdir -p ff-src && tar -xJf ffmpeg.tar.xz -C ff-src && mv "ff-src/ffmpeg-$FFMPEG_VERSION" . && rmdir ff-src
	fi
	(ffmpeg_build amd64 --disable-x86asm) > log/ff-amd64.log 2>&1 & local a=$!
	(ffmpeg_build arm64 --enable-cross-compile --cross-prefix=aarch64-linux-gnu- --arch=aarch64 --target-os=linux --cpu=cortex-a55) > log/ff-arm64.log 2>&1 & local b=$!
	wait $a; wait $b
}

declare -A pid
run() { local n=$1; shift; "$@" > "log/$n.log" 2>&1 & pid[$n]=$!; }
run amd64 debs amd64 libsdl2-dev libsdl2-2.0-0 libsdl2-ttf-dev libsdl2-ttf-2.0-0
run arm64 debs arm64 libsdl2-dev libsdl2-2.0-0 libsdl2-ttf-dev libsdl2-ttf-2.0-0 libcurl4-openssl-dev libcurl4t64
run fonts fonts
run ffmpeg ffmpeg_all
bad=0
for n in "${!pid[@]}"; do if wait "${pid[$n]}"; then echo "ok   $n"; else echo "FAIL $n (see $ENV_DIR/log/$n.log)"; bad=1; fi; done
exit $bad
