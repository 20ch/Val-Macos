#!/bin/zsh
# Started by play/extractor/extractor.exe (bridge.cpp): runs the native extractor and leaves its exit code in build/run/<id>
root=${0:A:h:h}
id=$1; shift
mkdir -p "$root/build/run"
export DOTNET_ROOT="$root/dotnet" VAL_PAKS="$root/valorant/ShooterGame/Content/Paks"
arch -arm64 "$root/build/extractor/extractor" "$@"
print $? > "$root/build/run/.$id" && mv "$root/build/run/.$id" "$root/build/run/$id"
