#!/usr/bin/env bash
# Builds the sound card: build/TraktorS4.driver. Installing it is ./install.sh
set -euo pipefail; cd "$(dirname "$0")"; B=build/TraktorS4.driver; rm -rf "$B"; mkdir -p "$B/Contents/MacOS"; cp Driver/Info.plist "$B/Contents/"
clang -bundle -O2 -Wall -Wno-unused -Wno-missing-braces -fvisibility=hidden -mmacosx-version-min=15.0 -arch arm64 -framework CoreAudio -framework CoreFoundation -o "$B/Contents/MacOS/TraktorS4" Driver/driver.c
ID=$(security find-identity -v -p codesigning | awk '/Apple Development/{print $2; exit}'); codesign --force --sign "${ID:--}" "$B"; clang -O2 -w -framework CoreAudio -framework CoreFoundation -o build/hosttest Driver/hosttest.c; echo "built $PWD/$B"
