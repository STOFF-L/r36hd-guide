#!/bin/sh
# Builds the four apps. Run it in Git Bash on Windows from this folder. See README.md for what must be here first.
set -e
cd "$(dirname "$0")"; ROOT=$PWD; Z=$ROOT/dl/mupdf/thirdparty/zlib
mkdir -p ffb/zl; cd ffb/zl
for f in adler32 compress crc32 deflate inffast inflate inftrees trees uncompr zutil; do ../bin/mcc -O2 -w -I"$Z" -c "$Z/$f.c" -o $f.o; done
../bin/mar rcs libz.a *.o; cd "$ROOT"
sh ffb/configure-ffmpeg.sh
python ffb/build-ffmpeg.py 4
python media/build.py lib
ls -la media/out
