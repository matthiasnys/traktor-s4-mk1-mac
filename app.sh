#!/usr/bin/env bash
# Builds S4.app here, with the sound card inside. ./install.sh puts the sound card into macOS.
set -euo pipefail; cd "$(dirname "$0")"; swift build -c release; ./driver.sh; A=S4.app; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; mkdir -p "$W/$A/Contents/MacOS" "$W/$A/Contents/Resources"; cp .build/release/S4 "$W/$A/Contents/MacOS/S4"; cp -R build/TraktorS4.driver mixxx/S4-MK1.js mixxx/S4-MK1.midi.xml mixxx/buttons.json "djay/Traktor Kontrol S4 MK1.djayMidiMapping" "$W/$A/Contents/Resources/"
I="$W/S4.iconset"; mkdir "$I"; for s in 16 32 128 256 512; do sips -z $s $s docs/logo.png --out "$I/icon_${s}x$s.png" >/dev/null; sips -z $((s*2)) $((s*2)) docs/logo.png --out "$I/icon_${s}x$s@2x.png" >/dev/null; done; iconutil -c icns -o "$W/$A/Contents/Resources/S4.icns" "$I"
cat > "$W/$A/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd"><plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>com.nysstudio.s4</string><key>CFBundleName</key><string>S4</string><key>CFBundleExecutable</key><string>S4</string><key>CFBundleIconFile</key><string>S4</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleShortVersionString</key><string>0.1</string><key>CFBundleVersion</key><string>$(date +%Y%m%d%H%M)</string><key>LSMinimumSystemVersion</key><string>15.0</string><key>NSHighResolutionCapable</key><true/><key>LSApplicationCategoryType</key><string>public.app-category.music</string></dict></plist>
P
ID=$(security find-identity -v -p codesigning | awk '/Apple Development/{print $2; exit}'); codesign --force --sign "${ID:--}" "$W/$A"; rm -rf "$A"; mv "$W/$A" .; echo "built $PWD/$A"
