#!/bin/zsh
# Opens the game. Val-Macos.app runs this.
root=${0:A:h:h}
. "$root/mac/env.sh"
cd "$root"
if [[ ! -f play/Val-Macos.exe || ! -x $wine ]]; then
    osascript -e 'display alert "Val-Macos is not installed yet" message "Run mac/install.sh in the folder of the project."' >/dev/null
    exit 1
fi
mkdir -p build
"$wine" Val-Macos.exe > build/last-run.log 2>&1
exec "$wineserver" -w
