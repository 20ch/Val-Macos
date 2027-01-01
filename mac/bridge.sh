#!/bin/zsh
# Started by play/extractor/extractor.exe (bridge.cpp): runs the native extractor and leaves its exit code in build/run/<id>
root=${0:A:h:h}
id=$1; shift
run="$root/build/run"
mkdir -p "$run"
export DOTNET_ROOT="$root/dotnet" VAL_PAKS="$root/valorant/ShooterGame/Content/Paks"
arch -arm64 "$root/build/extractor/extractor" "$@" &
reader=$!
# The bridge writes in <id>.alive every second. When it stops, the game closed or called this off, and there is nobody to read for.
# Five times in a row, for a Mac that just woke up.
(
    last= still=0
    while sleep 2 && kill -0 $reader 2>/dev/null; do
        now=$(cat "$run/$id.alive" 2>/dev/null)
        if [[ $now == $last ]]; then (( ++still )); else still=0; fi
        last=$now
        (( still < 5 )) && continue
        kill $reader; rm -f "$run/$id.alive"
        break
    done
) >/dev/null 2>&1 &
wait $reader
print $? > "$run/.$id" && mv "$run/.$id" "$run/$id"
