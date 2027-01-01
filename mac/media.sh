#!/bin/zsh
# Started by the game (src/engine/video/mac_media.cpp), with the port where it waits
exec arch -arm64 "${0:A:h:h}/build/media" "$1"
