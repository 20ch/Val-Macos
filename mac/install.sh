#!/bin/zsh
# Installs Val-Macos in this folder, or brings it up to date. What is already there is not done again, so it can be stopped and called again.
#   mac/install.sh              everything
#   mac/install.sh game app     only these steps, in this order: tools wine programs media extractor drills settings game app
# Nothing is written outside this folder, except /Applications/Val-Macos.app.
set -e -u -o pipefail
root=${0:A:h:h}
repo=20ch/Val-Macos
. "$root/mac/env.sh"
cd "$root"
mkdir -p build local

say() { print -P "%B%F{1}▸%f $1%b" }
die() { print -P "%F{1}$1%f" >&2; exit 1 }
# a download is only used if it is the file this was tried with
fetch() { # <address> <file> <SHA-512>
    curl -fL --progress-bar -o "$2" "$1"
    [[ $(shasum -a 512 "$2" | cut -d' ' -f1) == $3 ]] || { rm -f "$2"; die "$1 is not the file that was expected." }
}

step_tools() {
    [[ $(uname -m) == arm64 ]] || die "A Mac with Apple silicon is needed."
    arch -x86_64 /usr/bin/true 2>/dev/null || die "Rosetta is missing: softwareupdate --install-rosetta"
    xcode-select -p >/dev/null 2>&1 || die "The command line tools are missing: xcode-select --install"
    [[ -f /opt/homebrew/lib/libzstd.dylib ]] || die "zstd is missing: brew install zstd"
    git config core.hooksPath tools/hooks
}

step_wine() {
    if [[ ! -x $wine ]]; then
        say "Wine and the Game Porting Toolkit"
        fetch https://github.com/Gcenx/game-porting-toolkit/releases/download/Game-Porting-Toolkit-3.0-3/game-porting-toolkit-3.0-3.tar.xz build/wine.tar.xz \
            c99ee45d9d4bb9cbfcac32b0e743c490b92327c90c9c9d2aada638d0dfeb70e5b080fa8e63e1c828e83913740afdfe622cd518d6f443ee2501da3312e32453c2
        mkdir -p wine && tar -xf build/wine.tar.xz -C wine && rm build/wine.tar.xz
        xattr -dr com.apple.quarantine wine 2>/dev/null || true
    fi
    if [[ ! -f prefix/system.reg ]]; then
        say "The Windows folder of Wine"
        # without this, Wine would offer to install Mono
        WINEDLLOVERRIDES="mscoree,mshtml=" "$wine" wineboot -i >/dev/null 2>&1
        "$wine" winecfg -v win10 >/dev/null 2>&1
        "$wineserver" -w
    fi
    # fonts the game looks for, from the ones of macOS
    local fonts=prefix/drive_c/windows/Fonts from=/System/Library/Fonts/Supplemental pair
    mkdir -p $fonts
    for pair in Arial:arial Arial:segoeui Impact:impact "Arial Unicode:seguisym"; do
        [[ -f $fonts/${pair#*:}.ttf ]] || cp "$from/${pair%:*}.ttf" $fonts/${pair#*:}.ttf
    done
}

# Built by GitHub from this repository: .github/workflows/build.yml
step_programs() {
    # the address of the last release ends in its name
    local last=$(curl -fsSLI -o /dev/null -w '%{url_effective}' https://github.com/$repo/releases/latest) || die "GitHub did not answer. Try again in a moment."
    last=${last:t}
    [[ $last == v<->* ]] || die "No release of $repo was found."
    if [[ $(cat play/release.txt 2>/dev/null) != $last ]]; then
        say "The programs, $last"
        curl -fL --progress-bar -o build/Val-Macos.zip https://github.com/$repo/releases/download/$last/Val-Macos.zip
        unzip -qo build/Val-Macos.zip -d . && rm build/Val-Macos.zip
        print $last > play/release.txt
    fi
    [[ -f play/d3dcompiler_47.dll ]] || fetch https://github.com/mozilla/fxc2/raw/master/dll/d3dcompiler_47.dll play/d3dcompiler_47.dll \
        ad8c7ce7f6f353da5e2cf816e1a69f1ec14011612e8041e4f9bb6ebed3e0fa4e4ebc069155a0c66e23811467012c201893b9b3b7a947d089ce2c749d5e8910c6
}

# What plays the songs of the rhythm mode, with the video decoder of macOS
step_media() {
    local code=$(shasum mac/media.swift | cut -d' ' -f1)
    [[ -x build/media && $(cat build/media.txt 2>/dev/null) == $code ]] && return
    say "The video reader"
    swiftc -O -suppress-warnings -o build/media mac/media.swift
    print $code > build/media.txt
}

step_extractor() {
    local code=$(git rev-parse HEAD:tools/extractor HEAD:third_party HEAD:data_versions.txt | shasum | cut -d' ' -f1)
    [[ $(cat build/extractor.txt 2>/dev/null) == $code && -x build/extractor/extractor && -z $(git status --porcelain tools/extractor data_versions.txt) ]] && return
    if [[ ! -x dotnet/dotnet ]]; then
        say ".NET"
        curl -fsSL -o build/dotnet-install.sh https://dot.net/v1/dotnet-install.sh
        bash build/dotnet-install.sh --channel 10.0 --architecture arm64 --install-dir dotnet --no-path >/dev/null
    fi
    say "The extractor"
    local parser=third_party/CUE4Parse patch=$root/third_party/cue4parse.patch
    [[ -d $parser/CUE4Parse ]] || git submodule update --init --depth 1 $parser
    git -C $parser submodule update --init --recursive --depth 1 CUE4Parse-Natives/ACL/external/acl
    git -C $parser apply --check --reverse --ignore-whitespace $patch 2>/dev/null || git -C $parser apply --ignore-whitespace $patch
    local native=$parser/CUE4Parse-Natives
    clang++ -std=c++17 -O2 -arch arm64 -shared -fPIC -DWITH_ACL -Wno-missing-template-arg-list-after-template-kw \
        -I$native/ACL/external/acl/includes -I$native/ACL/external/acl/external/rtm/includes -I$native/common \
        $native/ACL/ACL.cpp $native/Features.cpp -o build/CUE4Parse-Natives.dylib
    CUE4PARSE_SKIP_NATIVE=true dotnet/dotnet build tools/extractor -c Release -o build/extractor -v:q -nologo -clp:ErrorsOnly
    print $code > build/extractor.txt
}

# The drills that come with the game. What was changed or deleted in the game stays as the player left it.
step_drills() {
    mkdir -p drills
    touch build/drills.txt
    local f name sum old fresh=$(mktemp)
    for f in assets/drills/*.drill; do
        name=${f:t} sum=$(shasum $f | cut -d' ' -f1)
        old=$(grep "^$name " build/drills.txt | cut -d' ' -f2 || true)
        if [[ -z $old && ! -f drills/$name ]] || [[ -f drills/$name && $(shasum drills/$name | cut -d' ' -f1) == $old ]]; then cp $f drills/$name; fi
        print "$name $sum" >> $fresh
    done
    mv $fresh build/drills.txt
}

# The version of VALORANT, its type mappings and the key
step_settings() {
    local version=$(curl -fsS https://valorant-api.com/v1/version)
    field() { print -r -- $version | plutil -extract data.$1 raw -o - - }
    manifest=$(field manifestId) branch=$(field branch)
    if [[ $(cat local/version.txt 2>/dev/null) != $branch ]]; then
        say "The type mappings of $branch"
        curl -fsSL -o local/valorant.usmap "$(field mappingsUrl)"
        print $branch > local/version.txt
    fi
    [[ -f .env ]] || (umask 077; cp .env.example .env)
    grep -qE '^VAL_AES_KEY=0x[0-9a-fA-F]{64}$' .env || die "Write the key of VALORANT $branch in $root/.env, as VAL_AES_KEY, and run this again."
}

step_game() {
    [[ -n ${manifest:-} ]] || step_settings
    say "The files of VALORANT $branch"
    local whole=(valorant/.manifest/*.complete(N))
    caffeinate -i /usr/bin/python3 -I mac/manifest.py $manifest get valorant
    # what was read before all of them were here may have pieces missing: it is read again when the game opens
    (( $#whole )) || [[ ! -d data ]] || find data -mindepth 1 ! -name profile.txt ! -name loadout.txt -delete
    say "Trying the key"
    DOTNET_ROOT="$root/dotnet" VAL_PAKS="$root/valorant/ShooterGame/Content/Paks" build/extractor/extractor table build/key-test.txt > build/key-test.log 2>&1 \
        || { tail -3 build/key-test.log >&2; die "The files could not be read. If VALORANT was just updated, it may need a new key in .env." }
}

step_app() {
    local app=/Applications/Val-Macos.app new=build/Val-Macos.app s
    rm -rf $new build/icon.iconset && mkdir -p $new/Contents/{MacOS,Resources} build/icon.iconset
    for s in 16 32 128 256 512; do
        sips -z $s $s assets/logo.png --out build/icon.iconset/icon_${s}x$s.png >/dev/null
        sips -z $((s * 2)) $((s * 2)) assets/logo.png --out build/icon.iconset/icon_${s}x$s@2x.png >/dev/null
    done
    iconutil -c icns build/icon.iconset -o $new/Contents/Resources/icon.icns
    sed "s/@VERSION@/$(cut -d. -f1-3 VERSION)/" mac/Info.plist > $new/Contents/Info.plist
    print -r -- "#!/bin/zsh
exec ${(q)root}/mac/launch.sh" > $new/Contents/MacOS/Val-Macos
    chmod +x $new/Contents/MacOS/Val-Macos
    codesign -s - -f $new 2>/dev/null
    rm -rf $app && mv $new $app && rm -rf build/icon.iconset
    say "Ready: open Val-Macos in Applications"
}

manifest= branch=
steps=($@)
(( $#steps )) || steps=(tools wine programs media extractor drills settings game app)
ps -axo command= | grep "Val-Macos\.exe" | grep -vqE "grep|zsh|bash" && die "Close Val-Macos first."
for s in $steps; do
    (( $+functions[step_$s] )) || die "There is no step called $s. See the top of this file."
    step_$s
done
