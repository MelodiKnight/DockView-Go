# Other people's work in DockView Go

DockView Go uses these libraries. Each keeps its own license.

**In the app and the background module**
- libnx, by switchbrew: ISC. https://github.com/switchbrew/libnx
- curl, by Daniel Stenberg and others: curl license. https://curl.se
- json-c: MIT. https://github.com/json-c/json-c
- zlib: zlib license. https://zlib.net

**Only in the app**
- QR Code generator, by Project Nayuki (`app/source/qrcodegen.*`): MIT. https://github.com/nayuki/QR-Code-generator
- SDL2, SDL2_ttf and SDL2_image: zlib license. https://libsdl.org
- FreeType: FreeType License. Portions of this software are copyright © The FreeType Project (https://freetype.org). All rights reserved.
- HarfBuzz: MIT. https://harfbuzz.github.io
- libpng: libpng license. http://www.libpng.org/pub/png/libpng.html
- libjpeg-turbo: IJG and BSD-3-Clause. This software is based in part on the work of the Independent JPEG Group. https://libjpeg-turbo.org
- libwebp: BSD-3-Clause. https://chromium.googlesource.com/webm/libwebp
- bzip2: BSD-style. https://sourceware.org/bzip2/

**In the overlay**
- libtesla, by WerWolv (`overlay/libs/libtesla/`): GPL-2.0-or-later. https://github.com/WerWolv/libtesla
- stb_truetype, by Sean Barrett, comes with libtesla: public domain or MIT. https://github.com/nothings/stb

The finished overlay (`dockview-go.ovl`) contains libtesla, so **the overlay as a whole is under the GNU GPL, version 2 or later**
(text: `overlay/libs/libtesla/LICENSE`, in the download `LICENSE-overlay-GPL.txt`). Its full source is in `overlay/` and `include/` at https://github.com/MelodiKnight/DockView-Go.

**Pictures and data**
- The icon and the symbols are DockView's own (`app/art/`). Text uses the font of the console.
- `include/certs.h` holds public root certificates.
- For homebrew, Discord shows the icon of nx-hbmenu (ISC) straight from https://github.com/switchbrew/nx-hbmenu. It is not in the download.
