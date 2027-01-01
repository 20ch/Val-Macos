#!/bin/zsh
# Opens the game. Val-Macos.app runs this.
root=${0:A:h:h}
. "$root/mac/env.sh"
cd "$root"
if [[ ! -f play/Val-Macos.exe || ! -x $wine ]]; then
    osascript -e 'display alert "Val-Macos is not installed yet" message "Run mac/install.sh in the folder of the project."' >/dev/null
    exit 1
fi
# half of the files of VALORANT would be read as half of a map, and stay so
if ! ls valorant/.manifest/*.complete >/dev/null 2>&1; then
    osascript -e 'display alert "VALORANT is not fully downloaded" message "Run mac/install.sh again in the folder of the project: it goes on from where it stopped."' >/dev/null
    exit 1
fi
mkdir -p build
"$wine" Val-Macos.exe > build/last-run.log 2>&1
exec "$wineserver" -w
