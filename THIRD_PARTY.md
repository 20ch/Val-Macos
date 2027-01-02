# Third-party software

Val-Macos is under the [GNU GPL 3.0](LICENSE). It is a modified version of
[ValEngine](https://github.com/koalabrezo/ValEngine) 1.14.02, by koalabrezo, under the same license: the engine, the game and the extractor
come from there. What was changed, since January 2027, is in "Credits" in the [README](README.md).

It uses the software below, each under its own license. The texts are in
`third_party/licenses` (`licenses` in a release).

| Software | License | Used for |
| --- | --- | --- |
| [CUE4Parse](https://github.com/FabianFG/CUE4Parse), with the changes of `third_party/cue4parse.patch` | Apache 2.0 | reading the packages |
| [Animation Compression Library](https://github.com/nfrechette/acl) and [RTM](https://github.com/nfrechette/rtm) | MIT | animations |
| [Dear ImGui](https://github.com/ocornut/imgui) | MIT | input and triangles of the interface |
| [ww2ogg](https://github.com/hcs64/ww2ogg), only its codebooks | BSD 3-Clause | sounds |
| [NVorbis](https://github.com/NVorbis/NVorbis) | MIT | sounds |
| [.NET](https://github.com/dotnet/runtime), inside the releases | MIT | running the extractor |
| [DXMT](https://github.com/3Shain/dxmt), not changed: [how it was built](third_party/dxmt/README.md) | LGPL 2.1 | Direct3D 11 on Metal |
| [LLVM](https://llvm.org) 15 and [Zstandard](https://github.com/facebook/zstd), inside DXMT | Apache 2.0 with LLVM exceptions, BSD 3-Clause | compiling its shaders |
| Headers of Direct3D of [MinGW-w64](https://www.mingw-w64.org), in `third_party/dxmt/include` | public domain, ZPL 2.1 and LGPL 2.1 | building the game |

CUE4Parse brings these, all in the releases:

- MIT: Berrysoft.XXTea, BouncyCastle.Cryptography, CommunityToolkit.HighPerformance, FixedMathSharp, Fmod5Sharp, GenericReader, IndexRange,
  Infrablack.UE4Config, K4os.Compression.LZ4, K4os.Hash.xxHash, LZMA-SDK, MemoryPack, Microsoft.Bcl.Memory, NAudio.Core, Newtonsoft.Json,
  OffiUtils, OggVorbisEncoder, Oodle.NET, OodleSharp, SubstreamSharp, System.IO.Hashing, System.Numerics.Tensors, VGAudio, Zlib-ng.NET, ZstdSharp.Port
- Apache 2.0: Serilog, Serilog.Sinks.Console
- BSD 2-Clause: Blake3

The installations from before 2.00 also have these, which their installer downloaded from their authors and are in no release:
[Wine](https://www.winehq.org) (LGPL 2.1), in the [build of Gcenx](https://github.com/Gcenx/game-porting-toolkit) with the Game Porting Toolkit of Apple, and the
shader compiler of Microsoft, `d3dcompiler_47.dll`.
