# Third-party notices

Duolume is free software under the GNU General Public License, version 3 (LICENSE.txt). The full licence texts of the parts below are in the "licenses" folder of the release.

**melonDS 1.1**, GPL-3.0-or-later. The emulator core, by the melonDS team. It contains:

- Teakra, MIT
- FatFs, BSD-style (one clause)
- xxHash, BSD-2-Clause
- tiny-AES-c, Unlicense
- blip_buf, LGPL-2.1
- SHA-1 code, public domain
- JIT emitter from Dolphin, GPL-2.0-or-later
- glad, MIT and public domain
- FreeBIOS by Gilead Kutnick (Exophase), as shipped with DraStic; see drastic_bios_readme.txt

**Qt 6.12**, LGPL-3.0 or GPL-3.0. The interface; separate DLLs, so they can be replaced.

**SDL 3.4 and sdl2-compat 2.32**, Zlib. Sound and controllers.

**libarchive 3.8**, BSD-2-Clause. Opens zip and 7z files.

**GCC 16 runtime** (libgcc, libstdc++), GPL-3.0 with the GCC runtime library exception, and **winpthreads**, MIT and BSD.

**Libraries that Qt, SDL and libarchive need**, each under its own licence: brotli, bzip2, double-conversion, FreeType, GLib, gettext runtime, Graphite2, HarfBuzz, ICU, libb2, libffi, libiconv, libjpeg-turbo, libpng, lz4, md4c, PCRE2, xz (liblzma), zlib, zstd. Taken unchanged from MSYS2 (packages.msys2.org), where their source is available.

**FFmpeg 4.2.2**, GPL-3.0 (built with --enable-gpl --enable-version3, includes x264 and x265). A separate program, tools/ffmpeg.exe, used only for video export. Unchanged build from the imageio-ffmpeg project. Source: ffmpeg.org/releases/ffmpeg-4.2.2.tar.bz2

The source of Duolume and of melonDS 1.1 is offered together with every release (folder "source").

"Nintendo DS" and game names belong to their owners. Duolume is not affiliated with Nintendo, melonDS or any other emulator project.
