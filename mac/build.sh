#!/bin/zsh
# Builds Val-Macos.app, as GitHub does for each version: .github/workflows/build.yml
#   mac/build.sh            everything: build/mac/Val-Macos.app
#   mac/build.sh game app   only these steps: extractor media game app
# Needs a Mac with Apple silicon, the command line tools (xcode-select --install) and .NET 10, here in dotnet/ or installed.
# The shaders of the game are compiled by Windows (tools/shaders): put them in build/shaders, from the last run of Build in GitHub or from inside
# the published application.
set -e -u -o pipefail
root=${0:A:h:h}; cd "$root"
out=$root/build/mac; mkdir -p $out/{obj,made}
export MACOSX_DEPLOYMENT_TARGET=14.0 CUE4PARSE_SKIP_NATIVE=true DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
say() { print -P "%B%F{1}▸%f $1%b" }
TRAPZERR() { [[ -o errexit ]] && print -P "%F{1}Stopped at ${funcfiletrace[1]}%f" >&2; return 0 }
die() { print -P "%F{1}$1%f" >&2; exit 1 }

step_extractor() {
    say "The extractor"
    local parser=third_party/CUE4Parse patch=$root/third_party/cue4parse.patch dotnet=dotnet
    [[ -x ${VAL_DOTNET:-dotnet/dotnet} ]] && { dotnet=${VAL_DOTNET:-$root/dotnet/dotnet}; export DOTNET_ROOT=${dotnet:h} }
    [[ -d $parser/CUE4Parse ]] || git submodule update --init --depth 1 $parser
    git -C $parser submodule update --init --recursive --depth 1 CUE4Parse-Natives/ACL/external/acl
    git -C $parser apply --check --reverse --ignore-whitespace $patch 2>/dev/null || git -C $parser apply --ignore-whitespace $patch
    local native=$parser/CUE4Parse-Natives
    clang++ -std=c++17 -O2 -arch arm64 -shared -fPIC -DWITH_ACL -Wno-missing-template-arg-list-after-template-kw \
        -I$native/ACL/external/acl/includes -I$native/ACL/external/acl/external/rtm/includes -I$native/common \
        $native/ACL/ACL.cpp $native/Features.cpp -o build/CUE4Parse-Natives.dylib
    rm -rf $out/extractor
    # with its runtime inside: nobody has to install .NET
    $dotnet publish tools/extractor -c Release -r osx-arm64 --self-contained -p:PublishReadyToRun=true -p:DebugType=none -o $out/extractor -v:q -nologo -clp:ErrorsOnly
}

step_media() {
    say "The video reader"
    swiftc -O -suppress-warnings -target arm64-apple-macos14.0 -o $out/media mac/media.swift
}

step_game() {
    say "The game"
    /usr/bin/python3 -I - $out/made/data_versions_text.h <<'P'
import os, sys
text = open('src/engine/core/data_versions_text.h.in').read().replace('@DATA_VERSIONS@', open('data_versions.txt').read())
if not os.path.exists(sys.argv[1]) or open(sys.argv[1]).read() != text: open(sys.argv[1], 'w').write(text)
P
    # what is only of Windows has its own place, or a file of src/platform/mac that does the same
    local files=(${(f)"$(git ls-files -co --exclude-standard src | grep -E '\.(cpp|mm)$' | grep -vE 'src/(launcher|update)/|src/app/window.cpp|src/engine/core/(bytes|safe_file).cpp')"}
        third_party/imgui/imgui{,_draw,_tables,_widgets}.cpp third_party/imgui/backends/imgui_impl_dx11.cpp)
    files=(${^files}(N))
    local flags=(-std=c++20 -O2 -arch arm64 -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -DD3D_COMPILER_VERSION=47 -Isrc -I$out/made -Isrc/platform/mac/include
        -isystem third_party/dxmt/include/directx -isystem third_party/dxmt/include/windows -Ithird_party/imgui -Ithird_party/imgui/backends -Wno-everything -Werror=uninitialized -ferror-limit=8)
    # a header or a flag changed: everything again
    local all=$(cat $(git ls-files -co --exclude-standard src third_party/dxmt/include | grep '\.h$') $out/made/*.h mac/build.sh | shasum)
    [[ $(cat $out/headers 2>/dev/null) == $all ]] || print -r -- $all > $out/headers
    cat > $out/one.sh <<O
#!/bin/zsh
o=$out/obj/\${1//\//_}.o; [[ \$o -nt \$1 && \$o -nt $out/headers ]] && exit 0
more=(); [[ \$1 == *.mm ]] && more=(-fobjc-arc)
clang++ $flags \$more -c \$1 -o \$o 2> \$o.log || { rm -f \$o; print "== \$1"; grep error: -A2 \$o.log | head -20; exit 1 }
O
    chmod +x $out/one.sh
    print -l $files | nice -n ${NICE:-0} xargs -P ${JOBS:-$(sysctl -n hw.ncpu)} -n 1 $out/one.sh || die "The game could not be compiled."
    clang++ -arch arm64 -o $out/Val-Macos $out/obj/${^files//\//_}.o third_party/dxmt/{d3d11,dxgi,winemetal}.dylib -Wl,-rpath,@executable_path/../Frameworks -Wl,-export_dynamic -Wl,-dead_strip \
        -framework Cocoa -framework Carbon -framework Metal -framework QuartzCore -framework GameController -framework AudioToolbox -framework CoreAudio -framework CoreText -framework IOKit
}

step_app() {
    say "The application"
    local app=$out/Val-Macos.app s shaders=${VAL_SHADERS:-build/shaders}
    [[ -n $(print $shaders/*.cso(N)) ]] || die "The shaders are missing: see the top of mac/build.sh"
    rm -rf $app $out/icon.iconset; mkdir -p $app/Contents/{MacOS,Frameworks,Resources/shaders} $out/icon.iconset
    for s in 16 32 128 256 512; do
        sips -z $s $s assets/logo.png --out $out/icon.iconset/icon_${s}x$s.png >/dev/null
        sips -z $((s * 2)) $((s * 2)) assets/logo.png --out $out/icon.iconset/icon_${s}x$s@2x.png >/dev/null
    done
    iconutil -c icns $out/icon.iconset -o $app/Contents/Resources/icon.icns
    sed "s/@VERSION@/$(cut -d. -f1-3 VERSION | tr -d '\r\n')/" mac/Info.plist > $app/Contents/Info.plist
    cp $out/Val-Macos $app/Contents/MacOS/
    strip -x $app/Contents/MacOS/Val-Macos || print '  not stripped: only its size changes'
    cp third_party/dxmt/*.dylib $app/Contents/Frameworks/
    cp $shaders/*.cso $app/Contents/Resources/shaders/
    cp -c -R $out/extractor $app/Contents/Resources/ 2>/dev/null || cp -R $out/extractor $app/Contents/Resources/
    cp $out/media $app/Contents/Resources/
    cp -R assets/drills third_party/licenses $app/Contents/Resources/
    cp LICENSE $app/Contents/Resources/licenses/Val-Macos.txt
    tr -d '\r\n' < VERSION > $app/Contents/Resources/version.txt
    # signed without the account of a developer: enough for the Mac to run it
    for s in $app/Contents/Resources/extractor/**/*.dylib(N.) $app/Contents/Frameworks/*.dylib $app/Contents/Resources/{media,extractor/extractor}; do codesign -f -s - $s 2>&1 | grep -v 'replacing existing' || true; done
    codesign -f -s - $app
    codesign --verify --deep --strict $app || die "The signature is wrong."
    rm -rf $out/icon.iconset
    print "  $app, $(du -sh $app | cut -f1)"
}

steps=($@)
(( $#steps )) || steps=(extractor media game app)
for s in $steps; do
    (( $+functions[step_$s] )) || die "There is no step called $s. See the top of this file."
    step_$s
done
