#!/bin/sh
# Adds HiDPI sizes for the built-in panel (BOE, vendor 9e5, product 691). Run with sudo, then restart. Undo: sudo sh install-hidpi.sh undo
[ "$(id -u)" = 0 ] || { echo "Run with sudo"; exit 1; }
H=$(cd "$(dirname "$0")" && pwd); D=/Library/Displays/Contents/Resources/Overrides/DisplayVendorID-9e5; F=$D/DisplayProductID-691
W=/Library/Preferences/com.apple.windowserver.plist
if [ "$1" = undo ]; then rm -f "$F"; rmdir "$D" 2>/dev/null; defaults delete "$W" DisplayResolutionEnabled 2>/dev/null; echo "Removed. Restart."; exit 0; fi
[ -e "$F" ] && ! cmp -s "$F" "$H/DisplayProductID-691" && { echo "A different override already exists: $F"; exit 1; }
mkdir -p "$D" && cp -X "$H/DisplayProductID-691" "$F" && chown root:wheel "$D" "$F" && chmod 755 "$D" && chmod 644 "$F" || exit 1
defaults write "$W" DisplayResolutionEnabled -bool true; echo "Done. Restart."
