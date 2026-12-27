#!/usr/bin/env bash
# Puts the sound card "Traktor Kontrol S4" into macOS. macOS asks for the password; the sound of the whole Mac stops for a second or two.
#   ./install.sh          ./install.sh --remove
set -euo pipefail; cd "$(dirname "$0")"; T=/Library/Audio/Plug-Ins/HAL/TraktorS4.driver; S="$PWD/build/TraktorS4.driver"
if [ "${1:-}" = "--remove" ]; then C="rm -rf '$T' && killall coreaudiod"; W="remove"; else [ -d "$S" ] || S="$PWD/S4.app/Contents/Resources/TraktorS4.driver"; [ -d "$S" ] || { ./driver.sh; S="$PWD/build/TraktorS4.driver"; }; codesign --verify --strict "$S"; C="rm -rf '$T' && cp -R '$S' '$T' && chown -R root:wheel '$T' && killall coreaudiod"; W="install"; fi
osascript -e "do shell script \"$C\" with prompt \"S4 wants to $W the sound card Traktor Kontrol S4.\" with administrator privileges"; echo "$W: done"
