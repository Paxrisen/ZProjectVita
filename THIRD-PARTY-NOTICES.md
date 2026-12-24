# Third-party notices

| Component | Author | License |
|---|---|---|
| [vitaGL](https://github.com/Rinnegatamante/vitaGL) | Rinnegatamante | LGPL-3.0 |
| [vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK), [SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt) | Rinnegatamante, bythos14 | see repositories |
| [math-neon](https://github.com/Rinnegatamante/math-neon) | Lachlan Tychsen-Smith and contributors | MIT |
| libogg, libvorbis | Xiph.Org Foundation | BSD-3-Clause |
| zlib | Jean-loup Gailly, Mark Adler | zlib |
| vitasdk libraries (newlib, libstdc++, pthread-embedded, SCE stubs) | vitasdk contributors | various free licenses |
| [Capstone](https://www.capstone-engine.org/) (patcher) | Nguyen Anh Quynh and contributors | BSD-3-Clause |
| [pefile](https://github.com/erocarrera/pefile) (patcher) | Ero Carrera | MIT |
| DejaVu Sans Bold (`src/z_font.h`) | DejaVu Fonts team | Bitstream Vera / DejaVu license |

The patcher ships the project's own code and these libraries as relocatable object files (`data/obj`), so they can be relinked,
for example with a modified vitaGL. The complete source of the project is in this repository.

Downloaded by the patcher at runtime, not bundled: Python embeddable package (PSF License), VitaSDK for Windows (various free licenses).

Z is a trademark of its respective owners. This repository and the patcher contain no game data and no game code.

- Multiplayer connection (`src/z_vnet.c`): taken from RAP-Vita (Paxrisen). VitAdhoc (GPL-2.0) served as a reference for the ad-hoc setup. Public STUN servers (Google, Cloudflare, Nextcloud) are used for the Internet mode.
