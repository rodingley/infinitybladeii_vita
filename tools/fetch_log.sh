#!/bin/sh
# make log: the game's log (and the one before it), crash dumps and the
# screenshots taken since the last time, from the Vita over VitaShell's FTP
# (press SELECT in VitaShell first). Each screenshot and crash dump is deleted
# from the Vita once it is safely in build/.
# usage: fetch_log.sh <Vita IP> <build folder>
ip="$1"
out="$2"
base="ftp://$ip:1337"
data="ux0:/data/InfinityBladeII"

curl() { command curl --connect-timeout 30 --speed-limit 1 --speed-time 20 "$@"; }

curl --fail -sS -o "$out/log.txt.part" "$base/$data/log.txt" && mv "$out/log.txt.part" "$out/log.txt" || {
    rm -f "$out/log.txt.part"
    echo "Couldn't get the log from the Vita at $ip. Close the game, open VitaShell, press SELECT,"
    echo "and keep VitaShell on screen while make log runs."
    exit 1
}
curl --fail -sS -o "$out/log_prev.txt" "$base/$data/log_prev.txt" 2>/dev/null || rm -f "$out/log_prev.txt"
echo "Log: build/log.txt"

# What is on the Vita, so missing or old files show up.
{
    echo "ux0:data/InfinityBladeII"
    curl -sS "$base/$data/"
    echo "ux0:app/INBL00002"
    curl -sS "$base/ux0:/app/INBL00002/"
    echo "ur0:tai/config.txt"
    curl -sS "$base/ur0:/tai/config.txt"
} | tr -d '\r' > "$out/vita_files.txt"

names() { curl --fail -sS "$1" | tr -d '\r' | awk -v want="$2" 'substr($1, 1, 1) == want { for (i = 0; i < 8; i++) sub(/^[^ ]+ +/, ""); print }'; }
url() { printf '%s' "$1" | sed 's/ /%20/g'; }

# Crash dumps (ux0:data/*.psp2dmp): brought back, then deleted from the Vita.
mkdir -p "$out/crash"
names "$base/ux0:/data/" - | grep '\.psp2dmp$' > "$out/.list"
while IFS= read -r file; do
    if curl --fail -sS -o "$out/crash/$file" "$base/ux0:/data/$(url "$file")" && [ -s "$out/crash/$file" ]; then
        curl --fail -sS -o /dev/null -Q "DELE /ux0:/data/$file" "$base/" || echo "Couldn't delete $file from the Vita"
        echo "Crash dump: build/crash/$file"
    fi
done < "$out/.list"

# Screenshots in ux0:picture/SCREENSHOT/<folder>/: the game's own ("Infinity
# Blade II...") and the system's (<date>-<time>) since the last time, each deleted
# from the Vita once it is safely in build/screenshots.
shots="$out/screenshots"
mkdir -p "$shots"
last=$(cat "$shots/.last" 2>/dev/null)
case "$last" in 2*) ;; *) last=$(date -v-3H +%Y-%m-%d-%H%M%S) ;; esac
newest="$last"
count=0
: > "$out/.list"
names "$base/ux0:/picture/SCREENSHOT/" d > "$out/.dirs"
while IFS= read -r dir; do
    names "$base/ux0:/picture/SCREENSHOT/$(url "$dir")/" - | sed "s|^|$dir/|" >> "$out/.list"
done < "$out/.dirs"
while IFS= read -r path; do
    dir="${path%%/*}"
    file="${path#*/}"
    stamp="${file%.*}"
    # one the Vita didn't let go of is fetched once only (the vita-testing way: by what was seen)
    grep -qxF "$path" "$shots/.seen" 2>/dev/null && continue
    case "$file" in
    Infinity\ Blade\ II*) dest="$(date +%Y-%m-%d-%H%M%S)-$count $file" ;;
    [0-9]*) expr "$stamp" \> "$last" > /dev/null || continue; dest="$file" ;;
    *) continue ;;
    esac
    if curl --fail -sS -o "$shots/$dest" "$base/ux0:/picture/SCREENSHOT/$(url "$dir")/$(url "$file")" && [ -s "$shots/$dest" ]; then
        count=$((count + 1))
        echo "$path" >> "$shots/.seen"
        curl --fail -sS -o /dev/null -Q "DELE /ux0:/picture/SCREENSHOT/$dir/$file" "$base/" ||
            echo "Couldn't delete $file from the Vita"
        case "$file" in [0-9]*) if expr "$stamp" \> "$newest" > /dev/null; then newest="$stamp"; fi ;; esac
    else
        rm -f "$shots/$dest"
    fi
done < "$out/.list"
rm -f "$out/.list" "$out/.dirs"
echo "$newest" > "$shots/.last"

# Files on the Vita to delete, one path a line, listed in build/vita_delete.txt.
if [ -s "$out/vita_delete.txt" ]; then
    while IFS= read -r path; do
        [ -n "$path" ] || continue
        dev="${path%%:*}"
        rest="${path#*:}"
        if curl --fail -sS -o /dev/null -Q "DELE /$dev:/${rest#/}" "$base/"; then
            echo "Deleted $path from the Vita"
        else
            echo "Couldn't delete $path"
        fi
    done < "$out/vita_delete.txt"
    : > "$out/vita_delete.txt"
fi
echo "$count new screenshot(s) in build/screenshots (deleted from the Vita)"
