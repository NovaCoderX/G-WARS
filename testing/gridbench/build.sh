#!/bin/bash
# Builds the game against NovaMesa for the host and for m68k-linux (see README.md).
#
#   NOVAMESA=/path/to/NovaMesa ./build.sh [game-tree [tag]]
#
# Gives out/bench_<tag> (host) and out/bench_<tag>_m060 (to run on NovaMesa's emu68model).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
GAME=$(cd "${1:-$HERE/../..}" && pwd)
TAG=${2:-new}
NOVAMESA=$(cd "${NOVAMESA:?set NOVAMESA to a NovaMesa checkout}" && pwd)
MB=$NOVAMESA/test/hostbench
mkdir -p "$HERE/out/inc"
ln -sfn "$NOVAMESA/include" "$HERE/out/inc/GL"
ln -sfn /usr/include/SDL "$HERE/out/inc/SDL"

build() { # tag, C compiler, C++ compiler, Mesa's tag, link flags
	local obj=$HERE/out/obj_$1
	[ -d "$MB/out/obj_$4" ] || (cd "$MB" && CC="$2" LDFLAGS="$5" TAG=$4 ./build.sh)
	mkdir -p "$obj"
	# A changed header rebuilds everything.
	if [ -n "$(find "$GAME/include" "$HERE/stub" "$HERE/build.sh" -newer "$obj/stamp" 2>/dev/null)" ]; then rm -f "$obj"/*.o; fi
	touch "$obj/stamp"
	local flags="-O2 -g -w -fno-access-control -include sys/types.h -include limits.h -include string -include SDL/SDL_mixer.h -I$HERE/stub -I$GAME/include -I$HERE/out/inc -I$MB/stub -I$NOVAMESA/include -I$NOVAMESA/test/emu68model"
	for f in "$HERE/bench.cpp" "$GAME"/src/[!p]*.cpp "$GAME"/src/play/*.cpp "$GAME"/src/menu/*.cpp; do
		o=$obj/$(basename "$f" .cpp).o
		[ "$o" -nt "$f" ] && continue
		rm -f "$o"	# so a file that fails to compile fails the link
		$3 $flags -c "$f" -o "$o" &
		while [ "$(jobs -r | wc -l)" -ge "$(nproc)" ]; do sleep 0.05; done
	done
	wait
	$3 "$obj"/*.o "$MB/out/obj_$4"/*.o -lm $5 -o "$HERE/out/bench_$1"
	echo "built out/bench_$1"
}

F060="-m68060 -fno-optimize-sibling-calls"
build "$TAG" gcc g++ host ""
build "${TAG}_m060" "m68k-linux-gnu-gcc $F060" "m68k-linux-gnu-g++ $F060" m060 -static
