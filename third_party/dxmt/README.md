# DXMT

[DXMT](https://github.com/3Shain/dxmt) 0.81 (LGPL 2.1, see `../licenses/DXMT.txt`) turns Direct3D 11 into Metal. Its native build is used as it is, without Wine: the three
libraries go in `Val-Macos.app/Contents/Frameworks`, where they can be replaced by others of the same version.

| | |
| --- | --- |
| `d3d11.dylib`, `dxgi.dylib`, `winemetal.dylib` | Built by `build.sh`, for Apple silicon and macOS 14 or newer. LLVM 15 and zstd are inside the last one |
| `include/` | The headers that come with it: the ones of Direct3D from MinGW-w64, and the few of Windows they need |

They are here ready because building them needs LLVM 15, which takes longer than all the rest. Nothing of its code was changed.
