# Third-party notices / 第三方授權聲明

MYDOS 本身以 MIT 授權釋出（見 `LICENSE`）。MYDOS 的映像檔、網頁版和原始碼用到下列第三方元件，各自保有原授權。

| 元件 | 用在哪裡 | 授權 | 來源 |
| --- | --- | --- | --- |
| Limine bootloader（v11） | `mydos.iso` 的開機程式（`limine-bios*.sys/bin`、`limine-uefi-cd.bin`、`BOOTX64.EFI`） | BSD-2-Clause（全文在下面，ISO 內也附 `boot/limine/LICENSE`） | https://github.com/limine-bootloader/limine |
| Limine protocol header | 建置時的 `limine.h` | 0BSD | https://github.com/limine-bootloader/limine-protocol |
| font8x8 | 核心內建 8×8 點陣字型（`src/font8x8_basic.h`） | Public domain | https://github.com/dhepper/font8x8 |
| QEMU（WebAssembly 版） | 網頁版的虛擬機 `web/qemu/*.wasm, *.js` | GPL-2.0（部分檔案為 GPL-2.0-or-later / LGPL / BSD，見 QEMU 原始碼 `LICENSE`） | 原始碼：https://github.com/ktock/qemu-wasm/tree/a5be3d9870154c4484f0928578edd9eaa35f4745 （QEMU 8.2.0，`master` 在 2025-08-27 的版本）；建置好的檔案取自 https://github.com/ktock/qemu-wasm-demo-images （commit `b7c549b5e6f4c376f76483a03e983214421434ad`，其中 `create-images.sh` 說明建置方式） |
| SeaBIOS / SeaVGABIOS | 網頁版 `web/qemu/load-rom.data` 內的 `bios-256k.bin`、`vgabios-stdvga.bin` | LGPL-3.0 | https://www.seabios.org/ （QEMU 原始碼 `roms/seabios`） |
| QEMU option ROM / iPXE | `load-rom.data` 內的 `kvmvapic.bin`、`linuxboot_dma.bin`、`efi-virtio.rom` | GPL-2.0（iPXE：GPL-2.0-or-later 含 UBDL 例外） | QEMU 原始碼 `pc-bios/`、`roms/`；https://ipxe.org/ |
| xterm.js 5.3.0 | 網頁版終端機 `web/vendor/xterm.js`、`xterm.css` | MIT | https://github.com/xtermjs/xterm.js |
| xterm-pty 0.13.0 | 網頁版序列埠橋接 `web/vendor/xterm-pty.js` | MIT | https://github.com/mame/xterm-pty |
| coi-serviceworker 0.1.6 | `web/coi-serviceworker.js` | MIT（Guido Zuidhof） | https://github.com/gzuidhof/coi-serviceworker |

QEMU 與 SeaBIOS 沒有被修改，網頁版直接載入上面 commit 的預編檔案。執行檔回報的版本是 `QEMU emulator version 8.2.0`；映像在 2025-08-28 建置，當時 qemu-wasm 的 `master` 就是上面那個 commit（之後到 2025-09 只改過文件）。依 GPL/LGPL，對應的完整原始碼可以從上列連結取得；如果連結失效，可以在 GitHub 開 issue 索取，我們會提供同版本的原始碼。

App Studio（`web/studio/`）的手機外觀全部由 MYDOS 用 CSS 繪製，沒有使用任何作業系統廠商的圖示、字型或商標。內建歌曲都是 1929 年以前創作、已屬公有領域的曲子，記譜與 8-bit 編曲由 MYDOS 製作，沒有使用任何錄音。

遊戲 SNAKE、MINES、2048、BLOCKS 是 MYDOS 自己從頭寫的程式。玩法概念（貪食蛇、踩地雷、數字合併、落下方塊）不受著作權保護；畫面、配色與文字都是 MYDOS 自己的設計，沒有使用任何原作的素材或名稱商標。

---

## Limine — BSD 2-Clause License

```
Copyright (C) 2019-2026 Mintsuki and contributors.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## xterm.js — MIT License

```
Copyright (c) 2017-2019, The xterm.js authors (https://github.com/xtermjs/xterm.js)
Copyright (c) 2014-2016, SourceLair Private Company (https://www.sourcelair.com)
Copyright (c) 2012-2013, Christopher Jeffrey (https://github.com/chjj/)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## xterm-pty — MIT License

```
Copyright 2022 Yusuke Endoh

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## coi-serviceworker — MIT License

```
MIT License

Copyright (c) 2021 Guido Zuidhof

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## QEMU — GNU General Public License v2.0

QEMU 的完整授權條款見 https://github.com/ktock/qemu-wasm/blob/master/LICENSE 與 https://www.gnu.org/licenses/old-licenses/gpl-2.0.html 。SeaBIOS 為 LGPL-3.0：https://www.gnu.org/licenses/lgpl-3.0.html 。
