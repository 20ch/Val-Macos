#!/bin/zsh
# Builds the three libraries again, from the code of DXMT 0.81. Needs Xcode with its Metal compiler, and: brew install meson ninja
#   third_party/dxmt/build.sh <folder of LLVM 15, for Apple silicon and with its static libraries>
# The ones of the repository were made with the files of the Metal compiler taken from the published DXMT 0.81, which are the same.
set -e -u -o pipefail
here=${0:A:h}; llvm=${1:A}; work=$here/../../build/dxmt
export MACOSX_DEPLOYMENT_TARGET=14.0
mkdir -p $work; cd $work
[[ -d dxmt ]] || git clone --depth 1 -b v0.81 --recurse-submodules --shallow-submodules https://github.com/3Shain/dxmt.git
[[ -d zstd-1.5.7 ]] || curl -fsSL https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz | tar xz
make -C zstd-1.5.7/lib libzstd.a
cd dxmt
# the LLVM of Homebrew uses zstd, which would be one more library to carry
grep -q libzstd.a src/airconv/darwin/meson.build || sed -i '' "s#'-lxml2'#'-lxml2', '$work/zstd-1.5.7/lib/libzstd.a'#" src/airconv/darwin/meson.build
old=-mmacosx-version-min=14.0
meson setup -Dnative_llvm_path=$llvm --buildtype release -Db_ndebug=true -D{c,cpp,objc,objcpp}_args=$old "-D"{c,cpp,objcpp}"_link_args=$old -Wl,-dead_strip" build
ninja -C build
cd build
# of winemetal, only what the other two ask for: the rest of LLVM can go
for f in src/d3d11/d3d11.dylib src/dxgi/dxgi.dylib src/d3d10/d3d10core.dylib; do xcrun dyld_info -imports $f | awk '/from winemetal/ {print $2}'; done | sort -u > wanted.txt
eval "$(ninja -t commands src/nativemetal/winemetal.dylib | tail -1) -Wl,-exported_symbols_list,wanted.txt"
for f in src/d3d11/d3d11 src/dxgi/dxgi src/nativemetal/winemetal; do
    strip -x -o $here/${f:t}.dylib $f.dylib
    codesign -f -s - $here/${f:t}.dylib
done
