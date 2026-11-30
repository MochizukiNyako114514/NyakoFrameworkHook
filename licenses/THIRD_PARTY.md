# Runtime dependencies and source distribution

The adapter under `java/`, `nyako_runtime.cpp`, and `art_symbols.*` is implemented
for Nyako. Vector was used as an architectural reference; its Zygisk/IPC/manager
implementation is not copied into this project.

Source versions are pinned in `CMakeLists.txt`, downloaded as source archives,
and linked statically into `libnyako_core.so`. There is no separate engine SO.

| Component | Revision | Upstream license notices |
| --- | --- | --- |
| [JingMatrix/LSPlant](https://github.com/JingMatrix/LSPlant) | `49d2e5641dfb222e24cd1fc0e9968a5a00496baa` | LGPL-3.0 |
| [JingMatrix/Dobby](https://github.com/JingMatrix/Dobby) | `05a09ac6807a6bb1726350e40ea4b127c1c79809` | Apache-2.0 |
| [JingMatrix/DexBuilder](https://github.com/JingMatrix/DexBuilder) | `ac7fb2230954ee311808bad469b0db501f31bfb8` | Root LICENSE is LGPL-3.0; some source headers state AGPL-3.0-or-later; AOSP slicer files state Apache-2.0 |
| [parallel-hashmap](https://github.com/greg7mdp/parallel-hashmap) | `0cd57d29a959256ed66b2afdd1009928fc625d09` | Apache-2.0 |
| [XZ Embedded](https://github.com/tukaani-project/xz-embedded) | `ae63ae3a36ed01724674e8f3d750dc47bf125410` | 0BSD |

The DexBuilder discrepancy is present in the pinned upstream source, including
[dex_builder.cc](https://github.com/JingMatrix/DexBuilder/blob/ac7fb2230954ee311808bad469b0db501f31bfb8/dex_builder.cc).
Do not label this combined binary “MIT only” or assume DexBuilder is entirely
Apache-2.0. Preserve the original file notices and all accompanying license texts.
Clarify that discrepancy with upstream before a public binary release. This
repository publishes Nyako's adapter, pinned dependency build recipes and license
notices; it does not include the experimental Magisk binary or upstream engine
archives. Publishing these sources does not resolve the upstream discrepancy.

CI no longer duplicates the entire Git repository in a source archive. SOURCE.txt
links the exact Nyako commit (including bootstrap, plugin sources and compatibility
patch); the smaller relink archive retains the five original upstream archives,
patchelf source, core objects, runtime libraries and build instructions unavailable
as build inputs in Git. Keep those materials accessible alongside the binary;
if distributing outside the repository's access boundary, provide the corresponding
Nyako sources too rather than linking an inaccessible private repository.
Do not restrict modification/relinking of
the LGPL portions or reverse engineering for debugging those modifications.
The original component notices are retained; this document does not rewrite them.

## Local patch

`signature_probe.cmake` substitutes named static/member placeholder functions for
anonymous-lambda placeholders in LSPlant's `hook_helper.hpp`. This avoids an
LLVM 21 C++ module mangling crash without changing the expected placeholder
function-pointer types. The script verifies the old shape and modifies only a
build copy. Distribute this script with corresponding sources and retain LGPL
notices on the modified LSPlant file.

## Source archive hashes

```text
LSPlant     bf5bd7b5c6478cfce3da78c403ed8fa7fbd6b8502a35fb06af71b53215e5fe0b
Dobby       d8a8e8b6b3a07fe761dab3046e13f1ebaea6e40e9e3c65c71bab5370368f014d
DexBuilder  23fdcd5e92acb74b4d0b1b77554c93077ec7255538d852124c9b794d88284efc
phmap       88f37e8c06b034e972b65abcd55ebc753d49374be801006d98faec3f16512684
XZ          2dd3ad60d2a1c3fe39948bf977ddb977bc84bb92cc5f3b20b0dcae8faa619703
```
