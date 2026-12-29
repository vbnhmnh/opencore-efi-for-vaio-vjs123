#!/bin/sh
# Restart the Bluetooth service right after wake, so the mouse reconnects quickly.
# Run: sudo sh bluetooth/restart-on-wake.sh      Undo: sudo sh bluetooth/restart-on-wake.sh undo
L=vaio.btwake; P=/Library/LaunchDaemons/$L.plist; X=/usr/local/libexec/$L.sh
body(){ cat <<'B'
#!/bin/sh
# On wake macOS drops the Intel Bluetooth USB device, and bluetoothd keeps the dead one until it aborts.
PATH=/usr/bin:/bin:/usr/sbin:/sbin
wake(){ sysctl -n kern.waketime | tr -dc '0-9,' | cut -d, -f1; }
pid(){ pgrep -x bluetoothd | head -1; }
last=$(wake); p=$(pid)
while sleep 3; do
  now=$(wake); d=$((now-last)); [ "$d" -lt 0 ] && d=$((-d))
  if [ "$d" -gt 10 ]; then        # a small change is only a clock correction
    last=$now; sleep 6            # let the USB device come back first
    if [ -n "$p" ] && [ "$(pid)" = "$p" ]; then kill "$p"; logger -t vaio.btwake "bluetoothd restarted after wake"; fi
  fi
  p=$(pid)
done
B
}
[ "$1" = show ] && { body; exit 0; }
[ "$(id -u)" = 0 ] || { echo "run it with sudo"; exit 1; }
launchctl bootout system/$L 2>/dev/null
if [ "$1" = undo ]; then rm -f "$P" "$X"; echo "Removed"; exit 0; fi
mkdir -p /usr/local/libexec && body > "$X" && chown root:wheel "$X" && chmod 755 "$X" || { echo "Stopped: cannot write files"; exit 1; }
cat > "$P" <<B
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>$L</string>
<key>ProgramArguments</key><array><string>/bin/sh</string><string>$X</string></array>
<key>RunAtLoad</key><true/><key>KeepAlive</key><true/><key>ProcessType</key><string>Background</string>
</dict></plist>
B
chown root:wheel "$P"; chmod 644 "$P"; plutil -lint -s "$P" || { rm -f "$P" "$X"; echo "Stopped: bad plist"; exit 1; }
sleep 1; launchctl bootstrap system "$P" && sleep 1 && launchctl print system/$L | grep -q 'state = running' && echo "Done, no restart needed" || { launchctl bootout system/$L 2>/dev/null; rm -f "$P" "$X"; echo "Stopped: could not start, removed"; exit 1; }
