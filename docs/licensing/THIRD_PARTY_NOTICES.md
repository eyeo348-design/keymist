# Third-party notices — FFmpeg

**Status: FFmpeg-specific third-party notices, pending FFmpeg integration.**

This document records third-party components related to FFmpeg that would be
distributed with Keymist if FFmpeg is ever linked or bundled. It supplements
the project-wide [`THIRD_PARTY_NOTICES.md`] at the repository root.

**Important:** FFmpeg is **not** integrated into Keymist. No FFmpeg library is
linked, no FFmpeg binary is bundled, and no FFmpeg code is distributed inside
the Keymist binary. This document is prepared in advance of integration and
must be updated with exact version and license information before any FFmpeg
component is distributed.

[`THIRD_PARTY_NOTICES.md`]: ../../THIRD_PARTY_NOTICES.md

## 1. FFmpeg itself

FFmpeg is not currently distributed by Keymist. If it is linked or bundled in
the future, the following information must be recorded:

| Field | Value (pending FFmpeg version selection) |
|-------|------------------------------------------|
| Component | FFmpeg (libavformat, libavcodec, libavutil, libswscale, libswresample, libavfilter) |
| Version | Not yet selected |
| Source revision | Not yet selected |
| Official source | <https://ffmpeg.org> |
| License | LGPL v2.1+ (default build); GPL v2+ with `--enable-gpl`; unredistributable with `--enable-nonfree` |
| SPDX identifier | `LGPL-2.1-or-later` (default build) |
| Linking model | Shared (recommended) |
| Distributed with Keymist | No (not yet integrated) |
| License text required | `LICENSE.md`, `COPYING.GPLv2`, `COPYING.GPLv3` (as applicable) |
| Source obligation | Corresponding source must be available (or written offer) for distributed binaries |
| Notice location | `licenses/third_party/` |

### FFmpeg license obligations (summary)

If Keymist distributes FFmpeg shared libraries:

1. Ship FFmpeg's license texts (`LICENSE.md`, `COPYING.GPLv2`, `COPYING.GPLv3` as applicable).
2. Provide the complete corresponding source of the FFmpeg libraries used, or a written offer to provide it.
3. Link dynamically (do not statically link without a separate licensing decision).
4. Allow users to replace and re-link the FFmpeg libraries.
5. Display a prominent notice that FFmpeg is used.
6. Do not enable `--enable-gpl` or `--enable-nonfree` in redistributable builds.

## 2. External libraries enabled with FFmpeg

The following external libraries may be enabled in an FFmpeg build. Each must be
individually verified and recorded before distribution:

| Library | License (pending verification) | Requires `--enable-gpl`? | Requires `--enable-version3`? | Approved for Profile A? |
|---------|-------------------------------|--------------------------|-------------------------------|-------------------------|
| zlib | zlib | No | No | Pending verification |
| libpng | libpng | No | No | Pending verification |
| gmp | LGPLv3 | No | Yes | Pending verification |
| libaribb24 | LGPLv3 | No | Yes | Pending verification |
| liblensfun | LGPLv3 | No | Yes | Pending verification |
| mbedTLS | Apache-2.0 | No | Yes | Pending verification |
| libx264 | GPLv2 | Yes | No | **No** (requires `--enable-gpl`) |
| libx265 | GPLv2 | Yes | No | **No** (requires `--enable-gpl`) |
| libxvid | GPLv2 | Yes | No | **No** (requires `--enable-gpl`) |
| fdk-aac | Incompatible with GPL | N/A | No | **No** (requires `--enable-nonfree`) |
| openssl | OpenSSL | N/A | No | **No** (requires `--enable-nonfree`) |

**Rule:** Only libraries verified as compatible with Profile A may be enabled.
GPL external libraries (libx264, libx265, libxvid) and nonfree-incompatible
libraries (fdk-aac, openssl) are excluded.

## 3. Codec and patent notices

Codec patent obligations are separate from copyright licensing. FFmpeg's legal
page notes that H.264/AVC and MPEG-4 standards may involve patent rights, that
patent law varies by jurisdiction, and that commercial products using patented
technologies have been pursued for licensing fees.

If Keymist distributes codec functionality (H.264, HEVC, MPEG-4, AAC, MP3,
etc.), the following must be documented:

- Which codecs are included
- Which jurisdictions are targeted for distribution
- Whether patent licenses have been obtained or are believed not to apply
- The legal review conclusion for each codec

**All codec patent questions require separate, jurisdiction-specific legal
review.** They cannot be resolved by build flags or license choices.

## 4. Hardware acceleration notices

No hardware acceleration backend is currently enabled. If a hardware backend
(NVDEC, Quick Sync, VAAPI, Vulkan) is enabled in the future:

- Vendor SDK licenses must be recorded
- Driver dependencies must be documented
- Redistribution implications must be reviewed
- Software fallback must remain available

## 5. Build manifest (template)

When FFmpeg is distributed, the following build manifest must be generated and
shipped with the release:

```text
FFmpeg version: <version>
Source revision: <git commit or release tag>
Build profile: Profile A (Official Redistributable)
Configure arguments: --disable-gpl --disable-nonfree --enable-shared --disable-static
Build platform: <Windows/Linux>
Compiler: <MSVC/GCC/Clang version>
Build date: <date>
Enabled libraries: <libavformat, libavcodec, libavutil, ...>
External libraries: <zlib, libpng, ...> (with versions and licenses)
License identifiers: LGPL-2.1-or-later, ... (one per component)
Patches: <git diff of any FFmpeg modifications, or "none">
Configure log: <reference to config.log or equivalent>
```

## 6. Notice files to store

When FFmpeg is integrated, the following license texts must be stored in
`licenses/third_party/`:

| File | Applies to | Source |
|------|-----------|--------|
| `FFmpeg-LICENSE.md` | FFmpeg core | FFmpeg `LICENSE.md` |
| `FFmpeg-COPYING.GPLv2` | FFmpeg GPLv2 components | FFmpeg `COPYING.GPLv2` |
| `FFmpeg-COPYING.GPLv3` | FFmpeg GPLv3 components (with `--enable-version3`) | FFmpeg `COPYING.GPLv3` |
| `<library>-LICENSE.txt` | Each enabled external library | That library's `LICENSE`/`COPYING` file |

## 7. Open items

| Item | Required action |
|------|-----------------|
| Select FFmpeg version | Choose an FFmpeg release (e.g., 6.0 LTS, 7.0) |
| Record exact license | Verify from FFmpeg's own `LICENSE.md` for the selected version |
| Audit external libraries | List and verify all libraries enabled in the FFmpeg build |
| Record codec patent review | Separate jurisdiction-specific legal review |
| Generate build manifest template | Create and test the manifest generation process |
| Update root THIRD_PARTY_NOTICES.md | Add FFmpeg entry when integrated |
