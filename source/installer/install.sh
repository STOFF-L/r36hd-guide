#!/usr/bin/env bash
# TreeFrogUI Apps: installer for Linux. It never formats or repairs a card.
#   ./install.sh            install, or update what is on the card
#   ./install.sh update     update the apps, keep all settings
#   ./install.sh undo       remove the apps
#   ./install.sh clock      only put the time of this computer on the card
# Options: --card DIR  --backup full|quick|none  --backup-to DIR  --apps 1,3  --yes
set -u; export LC_ALL=C
NEW='@VERSION@'; HERE="$(cd "$(dirname "$0")" && pwd)"; FROM="$HERE/files/card"
MODE=install; CARD=; BACKUP=; TO=; APPS=; YES=
ID=(media-player pdf-reader calculator file-manager text-editor battery-care charging clock calendar dictionary)
NAME=('Movies and Music' 'PDF Reader' 'Calculator' 'File Manager' 'Text Editor' 'Battery Care' 'Charging' 'Clock' 'Calendar' 'Dictionary')
PROG=(video_player ebook '' '' '' '' '' '' '' '')

stop() { printf '\n\033[31mSTOPPED: %s\033[0m\n' "$*" >&2; exit 1; }
say() { printf '%s\n' "$*"; }
good() { printf '\033[32m%s\033[0m\n' "$*"; }
warn() { printf '\033[33m%s\033[0m\n' "$*"; }
ask() { # question, suggestion -> REPLY
    if [ -n "$YES" ]; then REPLY=$2; return; fi
    printf '%s [%s]: ' "$1" "$2"; IFS= read -r REPLY || REPLY=; REPLY=${REPLY%$'\r'}; [ -n "$REPLY" ] || REPLY=$2
}
yes_() { case "$REPLY" in [yY]*) return 0 ;; esac; return 1; }
while [ $# -gt 0 ]; do case "$1" in
    install|update|undo|clock) MODE=$1 ;;
    --card) CARD=${2:-}; shift ;; --backup) BACKUP=${2:-}; shift ;; --backup-to) TO=${2:-}; shift ;; --apps) APPS=${2:-}; shift ;; --yes) YES=1 ;;
    -h|--help) sed -n '2,7p' "$0"; exit 0 ;; *) stop "Unknown option: $1" ;; esac; shift; done
case "$BACKUP" in ''|full|quick|none) ;; *) stop "--backup must be full, quick or none" ;; esac

is_card() { [ -f "$1/cubegm/rockbox.sh" ] && [ -f "$1/cubegm/cores/frogui_libretro.so" ]; }
is_program() { [ "$(head -c 4 "$1" | od -An -tx1 | tr -d ' \n')" = 7f454c46 ]; }
aside() { # a damaged file of these apps goes into apps/damaged and is never touched again; nothing is repaired or deleted
    local n=0 d="$CARD/apps/damaged"; mkdir -p "$d" 2>/dev/null; while [ -e "$d/$(printf %03d $n) $(basename "$1")" ]; do n=$((n + 1)); done; mv "$1" "$d/$(printf %03d $n) $(basename "$1")" 2>/dev/null
}
broken() { [ -f "$1" ] && [ -r "$1" ] && ! cat "$1" >/dev/null 2>&1; }
put() { # from, to: the old file stays until the new one is complete and checked
    mkdir -p "$(dirname "$2")" || stop "No folder: $2"
    if broken "$2"; then aside "$2"; fi
    if [ -f "$2" ] && cmp -s "$1" "$2"; then return; fi
    cp "$1" "$2.new~" || { rm -f "$2.new~"; stop "Cannot write: $2 (is the card full or write-protected?)"; }
    cmp -s "$1" "$2.new~" || { rm -f "$2.new~"; stop "Copied wrongly: $2"; }
    mv -f "$2.new~" "$2" || stop "Cannot write: $2"
}
version_on() { # number of the app -> V ('' = not on the card; version 1.0 had no version file)
    V=; [ -f "$CARD/apps/${ID[$1]}/run.sh" ] || return 0
    V=$(tr -d ' \r\n' 2>/dev/null < <(cat "$CARD/apps/${ID[$1]}/version.txt" 2>/dev/null)); case "$V" in ''|*[!0-9.]*) V=1.0 ;; esac
}
older() { [ "$1" != "$2" ] && [ "$(printf '%s\n%s\n' "$1" "$2" | sort -t. -k1,1n -k2,2n -k3,3n | head -n 1)" = "$1" ]; }
rename_menu() { # file, name
    sed -E 's/("(app|system)\.rockbox"[[:space:]]*:[[:space:]]*)"[^"]*"/\1"'"$2"'"/g' "$1" > "$TMP/l.json" || return 1
    [ -s "$TMP/l.json" ] && put "$TMP/l.json" "$1" && grep -q '"app\.rockbox"' "$1"
}

set_clock() { # the console has no clock that runs while it is off: it starts with the time in this file
    local s f; s=$(date -d '+1 minute' '+%Y-%m-%d %H:%M:%S') || return 0; mkdir -p "$CARD/apps"
    for f in "$CARD/cubegm/time_save.txt" "$CARD/apps/set-time.txt"; do printf '%s\n' "$s" > "$f" && [ "$(cat "$f")" = "$s" ] || stop "Cannot write: $f"; done
    say "The clock of the console will start with the computer's time: ${s%:*}"
}

set_helper() { # on or off: one line in TreeFrogUI's start file starts the small helpers in apps/system: battery picture, Charging, back to My Apps
    local f="$CARD/cubegm/zhijack.sh" r=0; [ -f "$f" ] || return 1
    sed '/# MY-APPS/d' "$f" > "$TMP/z" || return 1; cp "$TMP/z" "$TMP/z2"
    if [ "$1" = on ]; then
        if [ "$(grep -cE $'^ITER=0\r?$' "$TMP/z")" = 1 ]; then put "$TMP/z" "$f.original"
            local line='[ -f /mnt/sdcard/apps/system/watch.sh ] && /bin/sh /mnt/sdcard/apps/system/watch.sh >/dev/null 2>&1 & [ -f /mnt/sdcard/apps/system/menu.sh ] && cp /mnt/sdcard/apps/system/menu.sh /tmp/tfm_menu && [ "$(tail -n 1 /tmp/tfm_menu)" = "# end" ] && chmod 700 /tmp/tfm_menu && PICOARCH=/tmp/tfm_menu # MY-APPS'
            while IFS= read -r l || [ -n "$l" ]; do case "$l" in ITER=0|$'ITER=0\r') printf '%s\n' "$line" ;; esac; printf '%s\n' "$l"; done < "$TMP/z" > "$TMP/z2"
        else r=1; fi
    fi
    [ -s "$TMP/z2" ] && put "$TMP/z2" "$f"; [ "$1" = on ] || rm -f "$f.original"; return $r
}
remove_app() { # id, name: the folder "data" with the settings stays
    rm -f "$CARD/roms/rockbox/$2.app" "$CARD/roms/rockbox/.res/$2.png"; [ -d "$CARD/apps/$1" ] || return 0
    find "$CARD/apps/$1" -mindepth 1 -maxdepth 1 ! -name data -exec rm -rf {} +; rmdir "$CARD/apps/$1" 2>/dev/null; return 0
}

list_files() { (cd "$1" 2>/dev/null && find . "${@:2}" -type f -printf '%P\t%s\n') | sort; }
backup() {
    local d=${TO:-}; [ -n "$d" ] || { ask $'\nFolder for the backup? Press Enter for this one' "$HOME/TreeFrogUI SD card backup/$(date '+%Y-%m-%d %H-%M-%S')"; d=$REPLY; }
    case "$d" in /*|[A-Za-z]:*) ;; *) d="$PWD/$d" ;; esac
    case "$d/" in "$CARD"/*) stop 'The backup must be on the computer, not on the card itself.' ;; esac
    if [ -d "$d" ] && [ -n "$(ls -A "$d")" ]; then stop "This folder is not empty: $d"; fi
    local jobs=() j need free
    if [ "$1" = full ]; then
        while IFS= read -r -d '' j; do j=${j#"$CARD"/}; case "$j" in 'System Volume Information'|'$RECYCLE.BIN'|.Trash-*|lost+found) ;; *) jobs+=("$j") ;; esac; done < <(find "$CARD" -mindepth 1 -maxdepth 1 -print0 | sort -z)
    else
        for j in cubegm/saves cubegm/cores/.pcsx4all picoarch frogui/lang apps roms/rockbox; do [ -d "$CARD/$j" ] && jobs+=("$j"); done
        while IFS= read -r -d '' j; do jobs+=("${j#"$CARD"/}"); done < <(find "$CARD" "$CARD/cubegm" "$CARD/frogui" -maxdepth 1 -type f -print0 2>/dev/null)
    fi
    say 'Measuring ...'; need=$(cd "$CARD" && du -ck -- "${jobs[@]}" 2>/dev/null | tail -n 1 | cut -f 1)
    mkdir -p "$d" || stop "This folder cannot be made: $d"; free=$(df -Pk "$d" | tail -n 1 | sed -E 's/^.*[[:space:]]([0-9]+)[[:space:]]+[0-9]+%.*$/\1/')
    [ $((need + need / 50 + 200000)) -le "$free" ] || { rmdir "$d" 2>/dev/null; stop "The backup needs $((need / 1024)) MB, but only $((free / 1024)) MB are free there. Nothing was changed on the card."; }
    say "Backing up $((need / 1024)) MB. This can take a long time. Do not take the card out."
    local n=0; : > "$TMP/a"; : > "$TMP/b"
    for j in "${jobs[@]}"; do
        n=$((n + 1)); [ "$1" = quick ] && [ -f "$CARD/$j" ] || printf '  %3d of %d  %s\n' "$n" "${#jobs[@]}" "$j"
        mkdir -p "$(dirname "$d/$j")"; cp -R --preserve=timestamps -- "$CARD/$j" "$(dirname "$d/$j")/" 2>> "$TMP/errors"
        if [ -d "$CARD/$j" ]; then list_files "$CARD/$j" | sed "s|^|$j/|" >> "$TMP/a"; list_files "$d/$j" | sed "s|^|$j/|" >> "$TMP/b"
        else printf '%s\t%s\n' "$j" "$(stat -c %s "$CARD/$j")" >> "$TMP/a"; [ -f "$d/$j" ] && printf '%s\t%s\n' "$j" "$(stat -c %s "$d/$j")" >> "$TMP/b"; fi
    done
    sort "$TMP/a" > "$TMP/a2"; sort "$TMP/b" > "$TMP/b2"; comm -23 "$TMP/a2" "$TMP/b2" > "$TMP/missing"
    if [ -s "$TMP/missing" ] || [ -s "$TMP/errors" ]; then
        cat "$TMP/missing" "$TMP/errors" > "$d/NOT IN THIS BACKUP.txt" 2>/dev/null
        warn "Part of the card could not be read. The names are in: $d/NOT IN THIS BACKUP.txt"
        ask 'Install anyway? y or n' n; yes_ || stop 'You chose not to continue. Nothing was changed on the card.'
    else good "The backup is complete: $d"; fi
}

install_apps() { # numbers
    [ -d "$FROM" ] || stop 'The folder "files/card" is missing. Unpack the whole ZIP first.'
    grep -q 'app\.rockbox' "$CARD/cubegm/cores/frogui_libretro.so" || stop 'This version of TreeFrogUI has no Rockbox entry in its Apps list. Update TreeFrogUI first. Nothing was changed.'
    local i f id free need had=; for i in "${!ID[@]}"; do version_on $i; [ -n "$V" ] && had=1; done
    need=$(du -sk "$HERE/files" | cut -f 1); need=$((need + $# * 4000 + 60000)); free=$(df -Pk "$CARD" | tail -n 1 | sed -E 's/^.*[[:space:]]([0-9]+)[[:space:]]+[0-9]+%.*$/\1/')
    [ "$need" -le "$free" ] || stop 'Not enough room on the card. Nothing was copied.'
    # settings, lists and pictures of the apps that cannot be read any more would lock the card on the console (Linux makes it read only)
    while IFS= read -r -d '' f; do if broken "$f"; then if aside "$f"; then warn "Damaged, put into apps/damaged: ${f#"$CARD"/}. The app makes a new one."; else warn "Damaged: ${f#"$CARD"/}"; fi; fi; done < <(for d in "$CARD"/apps/*/data; do [ -d "$d" ] && find "$d" -type f -not -path '*/Trash/*' -print0; done; [ -d "$CARD/apps" ] && find "$CARD/apps" -maxdepth 1 -type f -print0)
    say ''; say 'Copying. Do not take the card out.'
    for i in "$@"; do id=${ID[$i]}; say "  ${NAME[$i]}"
        while IFS= read -r -d '' f; do put "$f" "$CARD/${f#"$FROM"/}"; done < <(find "$FROM/apps/$id" -type f -print0)
        for f in "$HERE"/files/fonts/*; do case "$id:$f" in clock:*/DroidSans*|calendar:*/DroidSans*|dictionary:*/DroidSans*|charging:*/DroidSans*) continue ;; esac; put "$f" "$CARD/apps/$id/fonts/$(basename "$f")"; done
        put "$FROM/roms/rockbox/${NAME[$i]}.app" "$CARD/roms/rockbox/${NAME[$i]}.app"; put "$FROM/roms/rockbox/.res/${NAME[$i]}.png" "$CARD/roms/rockbox/.res/${NAME[$i]}.png"
        [ "$id" = pdf-reader ] && for f in "$FROM"/roms/Ebook/*; do [ -e "$CARD/roms/Ebook/$(basename "$f")" ] || put "$f" "$CARD/roms/Ebook/$(basename "$f")"; done
    done
    for f in "$FROM"/apps/system/*; do put "$f" "$CARD/apps/system/$(basename "$f")"; done; rm -f "$CARD/apps/charging/watch.sh" "$CARD/apps/charging/charge_watch"
    put "$FROM/apps/my-apps.sh" "$CARD/apps/my-apps.sh"; put "$FROM/roms/rockbox/Rockbox.app" "$CARD/roms/rockbox/Rockbox.app"; mkdir -p "$CARD/roms/videos" "$CARD/roms/music" "$CARD/roms/Ebook"
    # TreeFrogUI's own entries open the new apps. The original programs stay next to them.
    for i in "$@"; do [ -n "${PROG[$i]}" ] || continue; f="$CARD/cubegm/${PROG[$i]}"; [ -f "$f" ] || continue
        is_program "$f" && put "$f" "$f.original"; [ -f "$f.original" ] && put "$FROM/apps/${ID[$i]}/open-from-menu.sh" "$f"; done
    # The entry Rockbox of the Apps list becomes My Apps. Rockbox itself stays in there.
    f="$CARD/cubegm/rockbox.sh"; grep -q MY-APPS "$f" || put "$f" "$f.original"; put "$FROM/apps/my-apps.sh" "$f"
    local names=0; for f in "$CARD"/frogui/lang/builtin/*.json; do [ -f "$f" ] || continue; [ -f "$CARD/apps/original names/$(basename "$f")" ] || put "$f" "$CARD/apps/original names/$(basename "$f")"; rename_menu "$f" 'My Apps' && names=1; done
    [ $names = 1 ] || warn 'The Apps list still shows the old name "Rockbox". Your apps are in there.'
    # was in 2.0 and 2.1, taken out: nobody could show that the cable is harmless
    if [ -f "$CARD/apps/usb-connection/run.sh" ]; then remove_app usb-connection 'USB Connection'; warn 'USB Connection was taken out: it is not proven that the cable is harmless. Use a card reader.'; fi
    set_helper on || warn 'This version of TreeFrogUI starts differently. The apps work, but the big battery picture stays, Charging does not open by itself and the menu does not return to My Apps.'
    put "$FROM/apps/version.txt" "$CARD/apps/version.txt"; set_clock; say 'Writing everything to the card ...'; sync
    good "READY. All files were checked. Version on the card: $NEW"; [ -n "$had" ] && say 'Your settings, bookmarks, playlists and positions were kept.'
    say '1. Eject the card in your file manager, then take it out.'; say '2. Console: open Apps, press Down until you see My Apps.'
}
undo_apps() {
    local i f k n was; for i in 0 1; do f="$CARD/cubegm/${PROG[$i]}"; [ -f "$f.original" ] || continue
        is_program "$f.original" || stop "The saved original is damaged: $f.original. Nothing more was changed."; is_program "$f" || put "$f.original" "$f"; rm -f "$f.original"; done
    f="$CARD/cubegm/rockbox.sh"; if [ -f "$f.original" ]; then grep -q MY-APPS "$f" && put "$f.original" "$f"; rm -f "$f.original"; fi
    for k in "$CARD/apps/original names"/*.json; do [ -f "$k" ] || continue; n="$CARD/frogui/lang/builtin/$(basename "$k")"
        if [ -f "$n" ] && grep -Eq '"app\.rockbox"[[:space:]]*:[[:space:]]*"My Apps"' "$n"; then
            sed -E 's/("(app|system)\.rockbox"[[:space:]]*:[[:space:]]*)"[^"]*"/\1"My Apps"/g' "$k" > "$TMP/k.json"
            if cmp -s "$TMP/k.json" "$n"; then put "$k" "$n"; else was=$(sed -nE 's/.*"app\.rockbox"[[:space:]]*:[[:space:]]*"([^"]*)".*/\1/p' "$k" | head -n 1); was=$(printf '%s' "$was" | sed 's/[&\\|/]/\\&/g'); rename_menu "$n" "$was"; fi
        fi; rm -f "$k"; done
    set_helper off; for i in "${!ID[@]}"; do remove_app "${ID[$i]}" "${NAME[$i]}"; done; remove_app usb-connection 'USB Connection'
    rm -f "$CARD/roms/rockbox/Rockbox.app" "$CARD/apps/my-apps.sh" "$CARD/apps/version.txt" "$CARD/apps/set-time.txt"; for f in watch.sh menu.sh back.so charge_watch; do rm -f "$CARD/apps/system/$f"; done; rmdir "$CARD/apps/system" 2>/dev/null
    for f in "$CARD/roms/rockbox/.res" "$CARD/apps/original names" "${ID[@]/#/$CARD/apps/}" "$CARD/apps"; do rmdir "$f" 2>/dev/null; done; sync
    good 'DONE. TreeFrogUI is as it was before.'; say 'Your films, music and books were not touched. Bookmarks and settings stay in the folder "apps" on the card. You may delete that folder.'
}

TMP=$(mktemp -d) || stop 'No temporary folder'; trap 'rm -rf "$TMP"' EXIT
say "Apps for TreeFrogUI, version $NEW: $MODE"
if [ -n "$CARD" ]; then CARD=${CARD%/}; is_card "$CARD" || stop "There is no TreeFrogUI on $CARD"
else
    found=(); while IFS= read -r d; do d=$(printf '%b' "$d"); is_card "$d" && found+=("$d"); done < <(cut -d ' ' -f 2 /proc/mounts 2>/dev/null | sort -u)
    [ ${#found[@]} -gt 0 ] || stop 'No SD card with TreeFrogUI found. Open the card in your file manager first (that mounts it), then start again. Or use: ./install.sh --card /path/of/the/card'
    [ ${#found[@]} -eq 1 ] || stop "More than one card found: ${found[*]}. Take out the others, or use --card."
    CARD=${found[0]}
fi
say "SD card found: $CARD"
if ! ( : > "$CARD/write.test~" ) 2>/dev/null; then stop 'The card cannot be written. Your Linux may have mounted it read-only because it has errors, or the lock of the adapter is on. Nothing was changed.'; fi; rm -f "$CARD/write.test~"
if [ "$MODE" = clock ]; then set_clock; sync; good 'READY. Eject the card, put it into the console and switch it on soon. It can be a minute wrong: correct it in the app Clock with the button X.'; exit 0; fi
if [ "$MODE" = undo ]; then ask 'Remove the apps and bring back the original ones? y or n' y; yes_ || stop 'Nothing was changed.'; undo_apps; exit 0; fi

say ''; have=(); miss=(); newer=
for i in "${!ID[@]}"; do version_on $i; if [ -z "$V" ]; then miss+=($i); t="not on the card  (new: $NEW)"; else have+=($i); t=$V; older "$V" "$NEW" && t="$V  ->  $NEW"; older "$NEW" "$V" && newer=1; fi; printf '  %2d  %-18s %s\n' $((i + 1)) "${NAME[$i]}" "$t"; done
if [ -n "$newer" ]; then ask "The card has a NEWER version than this download. Go back to $NEW? y or n" n; yes_ || stop 'The card has a newer version than this download. Nothing was changed.'; fi
if [ "$MODE" = update ] && [ ${#have[@]} -eq 0 ]; then warn 'There are no apps on this card yet, so this is a first installation.'; MODE=install; fi
if [ -z "$BACKUP" ]; then
    warn $'\nBACK UP FIRST. If something goes wrong, only a backup brings your games and saved games back.'
    say '  1  Full backup of all files'; say '  2  Quick backup: only saved games, settings, the apps and the files that are changed'; say '  3  No backup, I already have one'
    d=1; [ "$MODE" = update ] && d=2; while :; do ask 'Your choice: 1, 2 or 3' $d; case "$REPLY" in 1) BACKUP=full ;; 2) BACKUP=quick ;; 3) BACKUP=none ;; *) continue ;; esac; break; done
fi
pick=()
if [ -n "$APPS" ]; then IFS=, read -ra q <<< "${APPS// /}"; for x in "${q[@]}"; do case "$x" in [1-9]|10) pick+=($((x - 1))) ;; *) stop "--apps: numbers from 1 to 10" ;; esac; done
elif [ "$MODE" = update ]; then pick=("${have[@]}"); if [ ${#miss[@]} -gt 0 ]; then ask $'\nAlso add the apps you do not have yet? y or n' y; yes_ && pick+=("${miss[@]}"); fi
else while :; do ask $'\nWhich apps? Press Enter for all, or type numbers, for example 1,3' 1,2,3,4,5,6,7,8,9,10; pick=(); ok=1; IFS=, read -ra q <<< "${REPLY// /}"; for x in "${q[@]}"; do case "$x" in [1-9]|10) pick+=($((x - 1))) ;; *) ok= ;; esac; done; [ -n "$ok" ] && [ ${#pick[@]} -gt 0 ] && break; done; fi
[ "$BACKUP" = none ] || backup "$BACKUP"
install_apps "${pick[@]}"
