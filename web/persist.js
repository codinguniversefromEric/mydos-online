// 讓 C 槽「記得」：你在 MYDOS 裡建的檔案存在這個瀏覽器（IndexedDB），重新整理也還在。
// 只存在你自己的瀏覽器，別人看不到；換電腦或清除網站資料就會不見。
//
// 為什麼不直接存整顆磁碟就好？因為網站更新時，新的 disk.img 會有新程式（例如新遊戲）。
// 所以每次開機都用「新的系統磁碟」，再把你的檔案搬進去：
//   1. 開機前記下系統磁碟裡每個檔案的指紋（hash）
//   2. 存檔時，把整顆磁碟和那份指紋一起存起來
//   3. 下次開機：存起來的磁碟裡，跟當時指紋不一樣（你改過的）或當時沒有（你新建的）的檔案，
//      用 fat16.js 寫進新的系統磁碟；當時有、現在被你刪掉的，也照樣刪掉
// \GUEST（留言簿、排行榜）每次都用線上最新的，不搬。
const Persist = (() => {
    const DB = 'mydos', STORE = 'drive', KEY = 'C';
    let baseHashes = null;
    let ready = false;                 // 開機完成才開始存，避免存到半套的磁碟
    let timer = null, saving = false, again = false, restored = 0;

    function idb() {
        return new Promise((resolve, reject) => {
            let req;
            try { req = indexedDB.open(DB, 1); } catch (e) { reject(e); return; }
            req.onupgradeneeded = () => req.result.createObjectStore(STORE);
            req.onsuccess = () => resolve(req.result);
            req.onerror = () => reject(req.error);
        });
    }
    async function tx(mode, fn) {
        const db = await idb();
        return new Promise((resolve, reject) => {
            const t = db.transaction(STORE, mode), st = t.objectStore(STORE);
            const r = fn(st);
            t.oncomplete = () => resolve(r && r.result);
            t.onerror = () => reject(t.error);
        });
    }
    const get = () => tx('readonly', (s) => s.get(KEY));
    const put = (v) => tx('readwrite', (s) => s.put(v, KEY));
    const del = () => tx('readwrite', (s) => s.delete(KEY));

    async function gzip(bytes) {
        return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new CompressionStream('gzip'))).arrayBuffer());
    }
    async function gunzip(bytes) {
        return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
    }
    function hash(b) {                 // FNV-1a，只用來判斷「內容一不一樣」
        let h = 0x811c9dc5;
        for (let i = 0; i < b.length; i++) { h ^= b[i]; h = Math.imul(h, 0x01000193); }
        return (h >>> 0).toString(16) + ':' + b.length;
    }
    const system = (path) => /^\\GUEST(\\|$)/.test(path);

    function fingerprints(img) {
        const v = Fat16.open(img), out = {};
        for (const f of v.list()) {
            if (system(f.path)) continue;
            out[f.path] = f.dir ? 'dir' : hash(v.read(f.path));
        }
        return out;
    }

    // 開機前：把你存過的檔案搬進新的系統磁碟。回傳搬了幾個檔案。
    async function prepare(baseImg) {
        try {
            baseHashes = fingerprints(baseImg);
            const rec = await get();
            if (!rec || !rec.gz) return 0;
            const saved = await gunzip(rec.gz);
            const sv = Fat16.open(saved), bv = Fat16.open(baseImg);
            const old = rec.baseHashes || {};
            let n = 0;
            const now = new Set();
            for (const f of sv.list()) {
                if (system(f.path)) continue;
                now.add(f.path);
                if (f.dir) { if (!old[f.path]) bv.mkdirs(f.path); continue; }
                const data = sv.read(f.path);
                if (hash(data) !== old[f.path]) { bv.write(f.path, data); n++; }    // 你新建或改過的
            }
            // 你刪掉的系統檔案：只有在新版沒有改過它時才照刪（改過代表是新版的檔案）
            const paths = Object.keys(old).filter((p) => !now.has(p)).sort((a, b) => b.length - a.length);
            for (const p of paths) {
                if (old[p] === 'dir') { bv.remove(p); continue; }
                const cur = bv.read(p);
                if (cur && hash(cur) === old[p]) bv.remove(p);
            }
            restored = n;
            return n;
        } catch (e) {
            console.warn('Persist: could not restore drive C:', e);
            return 0;
        }
    }

    async function save() {
        if (!ready || !baseHashes || typeof Module === 'undefined' || !Module.FS) return;
        if (saving) { again = true; return; }
        saving = true;
        try {
            const img = Module.FS.readFile('/mydos/disk.img');
            await put({ gz: await gzip(img), baseHashes, savedAt: Date.now() });
            if (window.showStatus) showStatus(window.MYDOS_T ? MYDOS_T('C 槽已存在這個瀏覽器', 'Drive C: saved in this browser') : 'Saved');
        } catch (e) {
            console.warn('Persist: could not save drive C:', e);
        } finally {
            saving = false;
            if (again) { again = false; schedule(); }
        }
    }
    // MYDOS 每次寫磁碟後會送 SYNC；等它安靜 0.6 秒再存，連續寫很多次也只存一次
    function schedule() { clearTimeout(timer); timer = setTimeout(save, 600); }

    async function reset() {
        try { await del(); } catch (e) { /* 沒有存過也沒關係 */ }
        location.reload();
    }

    function setReady() {
        ready = true;
        if (restored && window.showStatus) showStatus(window.MYDOS_T ? MYDOS_T('就緒 — 你存在這個瀏覽器的 ' + restored + ' 個檔案已放回 C 槽', 'Ready — ' + restored + ' of your files are back on drive C:') : 'Ready');
    }
    return { prepare, schedule, reset, setReady };
})();
