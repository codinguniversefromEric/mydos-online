// 迷你 FAT16（網頁端）：讀寫磁碟映像裡的檔案，給「C 槽存在瀏覽器」用。
// 跟核心的 fat.c 是同一套規則（BPB、FAT 鏈結、32 byte 目錄項目、8.3 檔名），只是改用 JavaScript。
//   const v = Fat16.open(uint8array)
//   v.list()                    → [{ path: '\\DOCS\\A.TXT', dir: false, size }]
//   v.read(path)                → Uint8Array
//   v.write(path, bytes)        → 需要的資料夾會自動建立
//   v.remove(path)
const Fat16 = (() => {
    function open(img) {
        const dv = new DataView(img.buffer, img.byteOffset, img.byteLength);
        const u16 = (o) => dv.getUint16(o, true), u32 = (o) => dv.getUint32(o, true);
        const bps = u16(11), spc = img[13], reserved = u16(14), nfats = img[16], rootEntries = u16(17);
        const spf = u16(22);
        const totalSectors = u16(19) || u32(32);
        const fatOff = reserved * bps;
        const rootOff = (reserved + nfats * spf) * bps;
        const rootSectors = Math.ceil(rootEntries * 32 / bps);
        const dataOff = rootOff + rootSectors * bps;
        const clusterBytes = spc * bps;
        const nclusters = Math.floor((totalSectors - reserved - nfats * spf - rootSectors) / spc);
        if (bps !== 512 || nclusters < 4085 || nclusters >= 65525) throw new Error('not FAT16');

        const fat = (c) => u16(fatOff + c * 2);
        const setFat = (c, v) => { for (let f = 0; f < nfats; f++) dv.setUint16(fatOff + f * spf * bps + c * 2, v, true); };
        const clusterOff = (c) => dataOff + (c - 2) * clusterBytes;
        const chain = (c) => { const r = []; while (c >= 2 && c < 0xFFF8 && r.length <= nclusters) { r.push(c); c = fat(c); } return r; };

        // 目錄裡每一筆的位置（root 是固定區，子目錄是一串 cluster）
        function slots(dirCluster) {
            const r = [];
            if (dirCluster === 0) for (let i = 0; i < rootEntries; i++) r.push(rootOff + i * 32);
            else for (const c of chain(dirCluster)) for (let i = 0; i < clusterBytes / 32; i++) r.push(clusterOff(c) + i * 32);
            return r;
        }
        const name83 = (o) => {
            const base = String.fromCharCode(...img.subarray(o, o + 8)).trimEnd();
            const ext = String.fromCharCode(...img.subarray(o + 8, o + 11)).trimEnd();
            return ext ? base + '.' + ext : base;
        };
        function entries(dirCluster) {
            const r = [];
            for (const o of slots(dirCluster)) {
                const first = img[o];
                if (first === 0) break;
                if (first === 0xE5) continue;
                const attr = img[o + 11];
                if (attr === 0x0F || (attr & 0x08)) continue;        // 長檔名、磁碟標籤
                const name = name83(o);
                if (name === '.' || name === '..') continue;
                r.push({ name, off: o, dir: !!(attr & 0x10), cluster: u16(o + 26), size: u32(o + 28) });
            }
            return r;
        }
        function to83(name) {
            const up = name.toUpperCase(), dot = up.lastIndexOf('.');
            const base = (dot > 0 ? up.slice(0, dot) : up).slice(0, 8), ext = dot > 0 ? up.slice(dot + 1, dot + 4) : '';
            if (!base || /[^A-Z0-9_$~!#%&\-{}()@'`^]/.test(base + ext)) throw new Error('bad 8.3 name: ' + name);
            return (base.padEnd(8) + ext.padEnd(3)).split('').map((c) => c.charCodeAt(0));
        }
        const parts = (path) => path.split('\\').filter(Boolean);
        function lookup(path) {                       // → { entry, parent }
            let dir = 0, entry = null;
            for (const p of parts(path)) {
                if (entry && !entry.dir) return null;
                entry = entries(dir).find((e) => e.name === p.toUpperCase());
                if (!entry) return null;
                dir = entry.cluster;
            }
            return entry;
        }

        function list() {
            const out = [];
            (function walk(dir, prefix) {
                for (const e of entries(dir)) {
                    const path = prefix + '\\' + e.name;
                    out.push({ path, dir: e.dir, size: e.size });
                    if (e.dir) walk(e.cluster, path);
                }
            })(0, '');
            return out;
        }
        function read(path) {
            const e = lookup(path);
            if (!e || e.dir) return null;
            const outb = new Uint8Array(e.size);
            let n = 0;
            for (const c of chain(e.cluster)) {
                const take = Math.min(clusterBytes, e.size - n);
                if (take <= 0) break;
                outb.set(img.subarray(clusterOff(c), clusterOff(c) + take), n);
                n += take;
            }
            return outb;
        }

        function allocCluster(hint) {
            for (let i = 0; i < nclusters; i++) {
                const c = 2 + ((hint + i) % nclusters);
                if (fat(c) === 0) { setFat(c, 0xFFFF); return c; }
            }
            throw new Error('disk full');
        }
        function freeChain(c) { for (const x of chain(c)) setFat(x, 0); }
        function stamp(o) {
            const d = new Date();
            dv.setUint16(o + 22, (d.getHours() << 11) | (d.getMinutes() << 5) | (d.getSeconds() >> 1), true);
            dv.setUint16(o + 24, ((d.getFullYear() - 1980) << 9) | ((d.getMonth() + 1) << 5) | d.getDate(), true);
        }
        function freeSlot(dirCluster) {
            for (const o of slots(dirCluster)) if (img[o] === 0 || img[o] === 0xE5) return o;
            if (dirCluster === 0) throw new Error('root directory full');
            const ch = chain(dirCluster), c = allocCluster(ch[ch.length - 1]);   // 子目錄滿了：接一個新的 cluster
            setFat(ch[ch.length - 1], c);
            img.fill(0, clusterOff(c), clusterOff(c) + clusterBytes);
            return clusterOff(c);
        }
        function mkdirs(path) {                        // 回傳資料夾的 cluster（root = 0）
            let dir = 0;
            for (const p of parts(path)) {
                let e = entries(dir).find((x) => x.name === p.toUpperCase());
                if (e && !e.dir) throw new Error('not a directory: ' + p);
                if (!e) {
                    const o = freeSlot(dir), c = allocCluster(2);
                    img.fill(0, clusterOff(c), clusterOff(c) + clusterBytes);
                    const dot = (off, name, cl) => { img.set(name, off); img[off + 11] = 0x10; dv.setUint16(off + 26, cl, true); stamp(off); };
                    dot(clusterOff(c), [46, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32], c);
                    dot(clusterOff(c) + 32, [46, 46, 32, 32, 32, 32, 32, 32, 32, 32, 32], dir);
                    img.fill(0, o, o + 32);
                    img.set(to83(p), o);
                    img[o + 11] = 0x10;
                    dv.setUint16(o + 26, c, true);
                    stamp(o);
                    e = { cluster: c };
                }
                dir = e.cluster;
            }
            return dir;
        }
        function write(path, bytes) {
            const ps = parts(path), name = ps.pop();
            const dir = mkdirs(ps.join('\\'));
            let o = entries(dir).find((e) => e.name === name.toUpperCase());
            if (o && o.dir) throw new Error('is a directory: ' + path);
            if (o) { freeChain(o.cluster); o = o.off; } else { o = freeSlot(dir); img.fill(0, o, o + 32); img.set(to83(name), o); img[o + 11] = 0x20; }
            // 先配 cluster、寫資料、串 FAT，最後才寫目錄項目（跟核心一樣的順序）
            let first = 0, prev = 0;
            for (let n = 0; n < bytes.length; n += clusterBytes) {
                const c = allocCluster(prev || 2);
                if (prev) setFat(prev, c); else first = c;
                const chunk = bytes.subarray(n, n + clusterBytes);
                img.fill(0, clusterOff(c), clusterOff(c) + clusterBytes);
                img.set(chunk, clusterOff(c));
                prev = c;
            }
            dv.setUint16(o + 26, first, true);
            dv.setUint32(o + 28, bytes.length, true);
            stamp(o);
        }
        function remove(path) {
            const ps = parts(path), name = ps.pop();
            const parent = ps.length ? lookup(ps.join('\\')) : { cluster: 0, dir: true };
            if (!parent || !parent.dir) return false;
            const e = entries(parent.cluster).find((x) => x.name === name.toUpperCase());
            if (!e) return false;
            if (e.dir) { if (entries(e.cluster).length) return false; }   // 只刪空資料夾
            freeChain(e.cluster);
            img[e.off] = 0xE5;
            return true;
        }
        return { list, read, write, remove, mkdirs };
    }
    return { open };
})();
if (typeof module !== 'undefined') module.exports = Fat16;
