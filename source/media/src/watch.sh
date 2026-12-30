#!/bin/sh
# Started once by cubegm/zhijack.sh when the console starts: hides the big battery picture of the console and opens Charging when the charger is connected.
# It runs from memory, so the card stays free for the USB mode of TreeFrogUI.
B=/mnt/sdcard/apps/system/charge_watch
[ -f "$B" ] && cp "$B" /tmp/tfm_watch && chmod 700 /tmp/tfm_watch || exit 0
cd / && unset LD_LIBRARY_PATH && exec /tmp/tfm_watch
