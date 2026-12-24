#!/bin/bash
# The handheld's build (one for the RG DS and the RG DS Plus) as a zip: for a release, which the BananaOS Store installs
# (the Twinana folder of it, onto the Apps shelf) and the app updates itself from, and for the card's roms/ports by hand.
# Run in WSL/Ubuntu 24.04 after tools/setup-build.sh:   bash packaging/build-bundle.sh
# Out: dist/Twinana-<version>-aarch64.zip, dist/ffmpeg-<version>.tar.xz (its source, which goes into the release beside it)
# and dist/symbols/twinana-<version> (unstripped, to read a crash.log with)
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; cd "$HERE"
ENV_DIR="${ENV_DIR:-$HOME/.cache/banana-twitch}"; export ENV_DIR
T=aarch64-linux-gnu
python3 -I tools/check-lang.py > "$ENV_DIR/log/lang.log" || { cat "$ENV_DIR/log/lang.log" >&2; echo "translations not whole: no bundle made" >&2; exit 1; }
make -j"${JOBS:-6}" ARCH=arm64 all > "$ENV_DIR/log/bundle.log" 2>&1 || { grep -E 'error|\*\*\*' -A3 "$ENV_DIR/log/bundle.log" | head -40; echo "build failed: no bundle made" >&2; exit 1; }

VERSION=$(cat VERSION)
OUT="$ENV_DIR/bundle"; B="$OUT/Twinana"; S="$B/share/twinana"
rm -rf "$OUT"; mkdir -p "$B/bin" "$B/lib" "$S/fonts" "$S/licenses" dist/symbols
$T-strip --strip-unneeded -o "$B/bin/twinana" "$ENV_DIR/obj-arm64/twinana"
cp "$ENV_DIR/obj-arm64/twinana" "dist/symbols/twinana-$VERSION"
cp "$ENV_DIR/obj-arm64/menutrim" "$B/bin/"
# FFmpeg is the only library BananaOS doesn't have; it stays apart from the binary, so that anyone can put another build
# of it in lib/ (LGPL). Real files under the names asked for: the card is exFAT, which has no links
for l in libavcodec.so.61 libavformat.so.61 libavutil.so.59 libswresample.so.5; do
	$T-strip --strip-unneeded -o "$B/lib/$l" "$(readlink -f "$ENV_DIR/ff-arm64/lib/$l")"
done
# BananaOS has no fonts
cp assets/fonts/*.ttf "$ENV_DIR/fonts/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc" "$ENV_DIR/fonts/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf" "$S/fonts/"
cp -r assets/lang assets/pinyin "$S/"
cp packaging/licenses/* third_party/LICENSE-* "$S/licenses/"
cp LICENSE "$S/licenses/GPL-3.0.txt"
cp "$ENV_DIR"/ffmpeg-*/COPYING.LGPLv2.1 "$S/licenses/FFmpeg-LGPL-2.1.txt"
cp tools/setup-build.sh "$S/licenses/FFmpeg-build.sh"
cp "$ENV_DIR/fonts/usr/share/doc/fonts-noto-cjk/copyright" "$S/licenses/NotoSansCJK.txt"
cp "$ENV_DIR/fonts/usr/share/doc/fonts-noto-color-emoji/copyright" "$S/licenses/NotoColorEmoji.txt"
# (a name of its own: the Store copies every app's picture into one folder)
cp packaging/twinana-tile.png "$S/"
cp packaging/launch.sh packaging/run.sh packaging/put.sh "$B/"; echo "$VERSION" > "$B/VERSION"
cp packaging/port.sh "$OUT/Twinana.sh"
mkdir -p "$OUT/media/box"; cp packaging/twinana-tile.png "$OUT/media/box/Twinana.png"

# nothing of the computer it's built on goes along
if grep -rlF "$HOME" "$OUT" >&2; then echo "the files above name $HOME: no bundle made" >&2; exit 1; fi

# what the handheld must have: only BananaOS's own libraries, and nothing newer than its glibc 2.41 and GCC 14's libstdc++
python3 -I - "$B" $T <<'P'
import glob, os, re, subprocess, sys
b, t = sys.argv[1:]
ours = {os.path.basename(p) for p in glob.glob(b + '/lib/*')}
system = re.compile(r'(ld-linux-aarch64|libc|libm|libstdc\+\+|libgcc_s|libSDL2-2\.0|libSDL2_ttf-2\.0|libcurl)\.so')
limit = {'GLIBC': (2, 41), 'GLIBCXX': (3, 4, 33), 'CXXABI': (1, 3, 15), 'GCC': (14,)}
top, bad = {}, []
for f in sorted(glob.glob(b + '/bin/*')) + sorted(glob.glob(b + '/lib/*')):
    d = subprocess.run([t + '-readelf', '-dVW', f], capture_output=True, text=True, check=True).stdout
    for n in re.findall(r'NEEDED.*\[(.*?)\]', d):
        if n not in ours and not system.match(n): bad.append(f'{os.path.basename(f)} needs {n}')
    for name, v in re.findall(r'Name: ([A-Z]+)_([\d.]+)', d):
        if name.startswith('LIB'): continue  # (FFmpeg's own)
        n = tuple(map(int, v.split('.')))
        top[name] = max(top.get(name, (0,)), n)
        if name not in limit or n > limit[name]: bad.append(f'{os.path.basename(f)} needs {name}_{v}')
print('newest needed:', ', '.join(f"{k} {'.'.join(map(str, v))}" for k, v in sorted(top.items())))
if bad: sys.exit('not for BananaOS: ' + '; '.join(bad))
P

# (python's zip: no zip program needed, and the execute bits are set here whatever disk this is on)
python3 -I - "$OUT" "$HERE/dist/Twinana-$VERSION-aarch64.zip" <<'P'
import hashlib, os, sys, time, zipfile
out, dest = sys.argv[1:]
with zipfile.ZipFile(dest + '.new', 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for d, dirs, files in os.walk(out):
        dirs.sort()
        for f in sorted(files):
            p = os.path.join(d, f)
            i = zipfile.ZipInfo(os.path.relpath(p, out).replace(os.sep, '/'), time.localtime()[:6])
            i.create_system, i.compress_type = 3, zipfile.ZIP_DEFLATED
            i.external_attr = (0o100755 if f.endswith('.sh') or '/bin/' in p else 0o100644) << 16
            z.writestr(i, open(p, 'rb').read())
os.replace(dest + '.new', dest)
print(os.path.basename(dest), f'{os.path.getsize(dest) / 1e6:.1f} MB, sha256', hashlib.sha256(open(dest, 'rb').read()).hexdigest())
P
cmp -s "$ENV_DIR/ffmpeg.tar.xz" dist/ffmpeg-7.1.1.tar.xz || cp "$ENV_DIR/ffmpeg.tar.xz" dist/ffmpeg-7.1.1.tar.xz
du -sh "$B" | cut -f1
