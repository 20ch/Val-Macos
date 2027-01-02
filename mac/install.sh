#!/bin/zsh
# Installs Val-Macos.app, the last version published by GitHub, or puts it over the one that is there:
#   curl -fsSL https://raw.githubusercontent.com/20ch/Val-Macos/main/mac/install.sh | zsh
# The rest is done by the application: it asks for the key and downloads the files of VALORANT.
# What was there from before 2.00, with Wine, is kept and used: files, settings, profile and drills.
set -e -u -o pipefail
say() { print -P "%B%F{1}▸%f $1%b" }
die() { print -P "%F{1}$1%f" >&2; exit 1 }

install() {
    local app=/Applications/Val-Macos.app mine="$HOME/Library/Application Support/Val-Macos" root= old
    local file=https://github.com/20ch/Val-Macos/releases/latest/download/Val-Macos-mac.zip
    [[ $(uname -m) == arm64 || $(sysctl -n hw.optional.arm64 2>/dev/null) == 1 ]] || die "A Mac with Apple silicon is needed."
    [[ ${"$(sw_vers -productVersion)"%%.*} -ge 14 ]] || die "macOS 14 or newer is needed."
    ps -axo command= | grep -E "Val-Macos\.exe|Val-Macos\.app/Contents/MacOS" | grep -vqE "grep|zsh|bash" && die "Close Val-Macos first."

    # the folder of before: the one of this script, or the one the old application opens
    old=${1:h:h}
    [[ -d $old/valorant/.manifest ]] && root=$old
    if [[ -z $root && -f $app/Contents/MacOS/Val-Macos ]] && head -c 2 $app/Contents/MacOS/Val-Macos | grep -q '#!'; then
        old=$(sed -n 's|^exec \(.*\)/mac/launch.sh$|\1|p' $app/Contents/MacOS/Val-Macos)
        old=${(Q)old}
        [[ -d $old/valorant/.manifest ]] && root=$old
    fi

    say "Val-Macos"
    local work=$(mktemp -d)
    trap "rm -rf ${(q)work}" EXIT
    curl -fL --progress-bar -o $work/app.zip $file || die "GitHub did not answer. Try again in a moment."
    ditto -x -k $work/app.zip $work
    codesign --verify --deep --strict $work/Val-Macos.app 2>/dev/null || die "The download came damaged. Try again."
    [[ -w /Applications ]] || { mkdir -p ~/Applications; app=~/Applications/Val-Macos.app }
    rm -rf $app
    mv $work/Val-Macos.app $app

    if [[ -n $root ]]; then
        mkdir -p $mine
        print -r -- $root > $mine/folder.txt
        say "Your files, settings and drills in $root are used as they are"
        [[ -d $root/wine ]] && print "  Wine is not needed any more. To get its space back: rm -rf ${(q)root}/{wine,prefix,dotnet}"
    fi
    say "Ready: Val-Macos is in ${app:h:t}"
    open $app
}
# in a function, so that a download of this script that was cut short does nothing
install "${0:A}"
