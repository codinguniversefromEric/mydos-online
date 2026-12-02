// MYDOS 網頁版：設定 QEMU Wasm 怎麼開機
//
// 瀏覽器裡沒有真的硬碟，所以在 QEMU 啟動前（preRun），先把 mydos.iso 和
// disk.img 下載下來（傳輸時是 .gz，用瀏覽器內建的 DecompressionStream 解壓），
// 寫進 Emscripten 的記憶體檔案系統 /mydos/，
// 再用跟 `make run` 幾乎一樣的參數開機。
// 注意：C 槽的變更只存在記憶體裡，重新整理網頁就會回到初始狀態。

var Module = typeof Module !== 'undefined' ? Module : {};

Module['arguments'] = [
    '-nographic',                       // 沒有圖形畫面：COM1 接到網頁上的終端機
    '-M', 'pc', '-m', '256M',
    '-accel', 'tcg,tb-size=500',
    '-L', '/pack-rom/',                 // BIOS 和 VGA BIOS（load-rom.js 放進來的）
    '-nic', 'none',
    '-cdrom', '/mydos/mydos.iso',
    '-drive', 'file=/mydos/disk.img,format=raw,if=ide,index=0',
    '-boot', 'd',
    '-rtc', 'base=localtime',
];

Module['locateFile'] = function (path) {
    return new URL('qemu/' + path, document.baseURI).href;
};
Module['mainScriptUrlOrBlob'] = new URL('qemu/out.js', document.baseURI).href;

// 留言簿：一開始就去抓，跟下載 QEMU 同時進行，不拖慢開機
const guestbookReady = (typeof Guestbook !== 'undefined') ? Guestbook.load() : Promise.resolve([]);
const scoresReady = (typeof Scores !== 'undefined') ? Scores.load() : Promise.resolve();

Module['preRun'] = Module['preRun'] || [];
Module['preRun'].push(function (mod) {
    if (Module['ENVIRONMENT_IS_PTHREAD']) return;
    const files = ['mydos.iso', 'disk.img'];
    for (const name of files) {
        Module['addRunDependency']('mydos:' + name);
        // no-cache：每次都問伺服器檔案有沒有變（沒變只回 304，幾乎不花時間）。
        // 不然 GitHub Pages 的 10 分鐘快取會讓新網頁配上舊磁碟，新程式就找不到
        fetch(name + '.gz', { cache: 'no-cache' })
            .then((r) => {
                if (!r.ok) throw new Error('HTTP ' + r.status);
                const unzipped = r.body.pipeThrough(new DecompressionStream('gzip'));
                return new Response(unzipped).arrayBuffer();
            })
            .then(async (buf) => {
                const bytes = new Uint8Array(buf);
                if (name === 'disk.img' && typeof Persist !== 'undefined') {
                    const n = await Persist.prepare(bytes);   // 把你存在這個瀏覽器的檔案搬回 C 槽
                    if (n) showStatus('Restored ' + n + ' file(s) on drive C: from this browser');
                }
                if (name === 'disk.img' && typeof Guestbook !== 'undefined') {
                    await guestbookReady;
                    Guestbook.patchDisk(bytes);         // 把線上留言填進 C:\GUEST\BOOK.TXT
                }
                if (name === 'disk.img' && typeof Scores !== 'undefined') {
                    await scoresReady;
                    Scores.patchDisk(bytes);            // 把排行榜填進 C:\GUEST\SCORES.TXT
                }
                Module['FS_createPath']('/', 'mydos', true, true);
                Module['FS_createDataFile']('/mydos', name, bytes, true, true, true);
                Module['removeRunDependency']('mydos:' + name);
            })
            .catch((e) => showStatus('Failed to load ' + name + ': ' + e.message, true));
    }
});

function showStatus(text, isError) {
    const el = document.getElementById('status');
    if (!el) return;
    el.textContent = text;
    el.className = isError ? 'error' : '';
    if (isError && typeof setLed === 'function') setLed('err');
}
