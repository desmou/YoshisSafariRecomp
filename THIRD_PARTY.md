# Credits and licenses

| Component | How this project uses it | Upstream |
| --- | --- | --- |
| SNESRecomp | The recompiler, the Super Nintendo runtime and the setup program derive from Matthew Stanley's work at `5307c63`, a pinned submodule. It uses the PolyForm Noncommercial License 1.0.0 with additional permissions that keep the software and its games free to download and play. | [Source](https://github.com/RetroPortingToolKit/snesrecomp/tree/5307c635483a65ed007d696549e7ed7af9a90a81) · [Included license](snesrecomp/LICENSE) · [Additional permissions](snesrecomp/PERMISSIONS.md) |
| Components inside SNESRecomp | SNESRecomp carries its own third-party code, including work derived from snesrev's zelda3 and smw ports, LakeSnes and ares. Its attribution file names each one with its license. | [Third-party attribution](snesrecomp/THIRD_PARTY_ATTRIBUTION.md) |
| recomp-ui | The launcher window is Matthew Stanley's MIT-licensed work at `0e41fc2`, a pinned submodule. | [Source](https://github.com/mstan/recomp-ui/tree/0e41fc28e67185e6f64613ae037d09b76c1f7ac4) · [Included license](recomp-ui/LICENSE) |
| recomp-net and retcomm-rbengine | SNESRecomp pins these MIT-licensed libraries as submodules at `7a4d330` and `2a03e73`. This project builds with netplay turned off. | [recomp-net](https://github.com/RetroPortingToolKit/recomp-net/tree/7a4d330ecf995b881d167234da3c0b01675fd512) · [rbengine](https://github.com/RetroPortingToolKit/rbengine/tree/2a03e73693acee0fb78076ea058642c931bef12e) |
| Shared cores | SNESRecomp pins Matthew Stanley's MIT-licensed input, mod, persistence and diagnostics cores as submodules. Each carries a license scope note for the material it includes. | [recomp-input-core](https://github.com/mstan/recomp-input-core) · [recomp-mod-core](https://github.com/mstan/recomp-mod-core) · [recomp-persistence-core](https://github.com/mstan/recomp-persistence-core) · [recomp-diagnostics-core](https://github.com/mstan/recomp-diagnostics-core) |
| SDL3 | The locally built game uses SDL3 for windowing, input and audio. SDL3 uses the zlib license. | [SDL licensing](https://www.libsdl.org/license.php) |

## Code included in the downloads

| Component | Shipped code and corresponding notices |
| --- | --- |
| This project and its submodules | Each download contains the setup program, the recompiler and the source listed above, at the commits named in its `SOURCE_REVISIONS` file. |
| cmake-clang-v1 toolchain pack | Each download embeds the portable build tools that setup uses, in its `toolchain` folder: a C compiler, CMake, Ninja, SDL3 and Python. The pack's `LICENSE.TXT` and `README.md` carry the publishers' notices. [Toolchain releases](https://github.com/TechnicallyComputers/retcomm-toolchains/releases) |

No download contains the game, its ROM or code generated from it. Each third-party component retains its own license.
