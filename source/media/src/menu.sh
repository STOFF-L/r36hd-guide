#!/bin/sh
# zhijack.sh of TreeFrogUI starts the menu and the games through this short script. It is copied to memory when the console starts.
# After one of the apps closed, the menu opens in Apps > My Apps again. Everything else is passed on without any change.
P=/mnt/sdcard/cubegm/picoarch
B=/mnt/sdcard/apps/system/back.so
case "$1" in */frogui_libretro.so)
	rm -f /tmp/tfm_back_now
	if [ -s /tmp/tfm_back ] && [ -f "$B" ]; then
		mv /tmp/tfm_back /tmp/tfm_back_now
		export LD_PRELOAD="$B"
	fi ;;
esac
exec "$P" "$@"
# end
