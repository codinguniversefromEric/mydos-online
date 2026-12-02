// App Studio：在手機模擬器裡執行 app 的程式庫。
// 這段程式跑在一個 sandbox iframe 裡（只允許執行 script，拿不到網站本身的資料），
// app 的程式碼由外面的 Studio 用 postMessage 送進來，再交給 new Function 執行。
// 所有 app 都透過全域的 `app` 物件畫介面，例如 app.button("Tap", () => ...)。
(function () {
    'use strict';
    const post = (m) => parent.postMessage(Object.assign({ mydosStudio: 1 }, m), '*');
    const root = document.getElementById('app');
    let songs = [], store = {}, section = null, timers = [], audio = null, endTimer = null;

    // ---- console.log 和錯誤都送到 Studio 下面的 Console ----
    const fmt = (v) => {
        if (typeof v === 'string') return v;
        try { return JSON.stringify(v); } catch (e) { return String(v); }
    };
    ['log', 'warn', 'error'].forEach((k) => {
        const orig = console[k];
        console[k] = (...a) => { post({ type: 'log', level: k, text: a.map(fmt).join(' ') }); orig.apply(console, a); };
    });
    function crash(err) {
        const stack = String((err && err.stack) || err);
        const m = stack.match(/<anonymous>:(\d+):(\d+)/);   // new Function 的程式碼前面多了 2 行
        post({ type: 'crash', text: String((err && err.message) || err), line: m ? Math.max(1, +m[1] - 2) : 0 });
        timers.forEach((t) => clearInterval(t));
        timers = [];
        stopMusic();
    }
    window.addEventListener('error', (e) => { crash(e.error || e.message); e.preventDefault(); });
    window.addEventListener('unhandledrejection', (e) => crash(e.reason));
    const safe = (fn, ...a) => { try { if (fn) fn(...a); } catch (e) { crash(e); } };

    function el(tag, cls, text) {
        const e = document.createElement(tag);
        if (cls) e.className = cls;
        if (text != null) e.textContent = String(text);
        return e;
    }
    function group() {
        if (!section) { section = el('div', 'group'); root.append(section); }
        return section;
    }

    // ---- 8-bit 音樂：每個音一個 oscillator，用 Web Audio 預先排好時間 ----
    const SEMI = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
    function freqOf(name) {
        const m = /^([A-G])(#|b)?(\d)$/.exec(name);
        if (!m) return 0;
        const midi = 12 * (+m[3] + 1) + SEMI[m[1]] + (m[2] === '#' ? 1 : m[2] === 'b' ? -1 : 0);
        return 440 * Math.pow(2, (midi - 69) / 12);
    }
    function ctx() {
        if (!audio || audio.state === 'closed') audio = new (window.AudioContext || window.webkitAudioContext)();
        return audio;
    }
    function tone(freq, start, dur, wave, vol) {
        const c = ctx(), o = c.createOscillator(), g = c.createGain();
        o.type = wave; o.frequency.value = freq;
        g.gain.setValueAtTime(0, start);
        g.gain.linearRampToValueAtTime(vol, start + 0.01);
        g.gain.setValueAtTime(vol, start + Math.max(0.02, dur - 0.04));
        g.gain.linearRampToValueAtTime(0, start + dur);
        o.connect(g).connect(c.destination);
        o.start(start); o.stop(start + dur + 0.02);
    }
    function findSong(name) {
        if (typeof name === 'number') return songs[name];
        const n = String(name).toLowerCase();
        return songs.find((s) => s.id === n || s.title.toLowerCase() === n || s.title.toLowerCase().startsWith(n));
    }
    function playSong(song, onEnd) {
        stopMusic();
        const c = ctx(), beat = 60 / song.tempo, t0 = c.currentTime + 0.08;
        let longest = 0;
        for (const v of song.voices) {
            let t = t0;
            for (const tok of v.notes.trim().split(/\s+/)) {
                const [n, d] = tok.split(':');
                const dur = parseFloat(d) * beat;
                if (n !== 'R') tone(freqOf(n), t, dur * 0.95, v.wave || 'square', v.wave === 'triangle' ? 0.22 : 0.08);
                t += dur;
            }
            longest = Math.max(longest, t - t0);
        }
        endTimer = setTimeout(() => { endTimer = null; safe(onEnd); }, longest * 1000 + 200);
        return longest;
    }
    function stopMusic() {
        if (endTimer) { clearTimeout(endTimer); endTimer = null; }
        if (audio && audio.state !== 'closed') { audio.close(); audio = null; }
    }

    // ---- app API ----
    const app = {
        title(t) {
            document.getElementById('navtitle').textContent = t;
            post({ type: 'title', text: String(t) });
        },
        section(header) {
            if (header) root.append(el('div', 'header', header));
            section = el('div', 'group');
            root.append(section);
        },
        label(text, opt) {
            const e = el('div', 'row label' + (opt && opt.big ? ' big' : ''), text);
            group().append(e);
            return { set(v) { e.textContent = String(v); }, el: e };
        },
        button(text, onTap) {
            const b = el('button', 'row btn', text);
            b.onclick = () => safe(onTap);
            group().append(b);
            return { set(v) { b.textContent = String(v); }, el: b };
        },
        input(placeholder, opt) {
            const i = el('input', 'row field');
            i.placeholder = placeholder || '';
            if (opt && opt.number) i.inputMode = 'decimal';
            group().append(i);
            return {
                value: () => i.value,
                number: () => parseFloat(i.value) || 0,
                set(v) { i.value = v; },
                onChange(fn) { i.oninput = () => safe(fn, i.value); },
                el: i,
            };
        },
        toggle(text, on, onChange) {
            const r = el('label', 'row toggle');
            const c = el('input'); c.type = 'checkbox'; c.checked = !!on;
            r.append(el('span', 'tlabel', text), c, el('span', 'switch'));
            c.onchange = () => safe(onChange, c.checked);
            group().append(r);
            return { value: () => c.checked };
        },
        slider(min, max, value, onChange) {
            const r = el('div', 'row slider');
            const i = el('input'); i.type = 'range'; i.min = min; i.max = max; i.value = value;
            i.oninput = () => safe(onChange, +i.value);
            r.append(i);
            group().append(r);
            return { value: () => +i.value };
        },
        list(items, onTap) {
            const g = el('div', 'group list');
            root.append(g);
            section = null;
            const set = (arr) => {
                g.textContent = '';
                (arr || []).forEach((it, idx) => {
                    const r = el('div', 'row item', it);
                    r.onclick = () => safe(onTap, it, idx);
                    g.append(r);
                });
            };
            set(items);
            return { set };
        },
        toast(text) {
            const d = el('div', 'toast', text);
            document.body.append(d);
            setTimeout(() => d.classList.add('show'), 10);
            setTimeout(() => { d.classList.remove('show'); setTimeout(() => d.remove(), 400); }, 1800);
        },
        alert(title, message) {
            const bg = el('div', 'dialog-bg'), d = el('div', 'dialog');
            const ok = el('button', 'dlg-ok', 'OK');
            ok.onclick = () => bg.remove();
            d.append(el('div', 'dlg-title', title), el('div', 'dlg-msg', message || ''), ok);
            bg.append(d);
            document.body.append(bg);
        },
        clear() { root.textContent = ''; section = null; },
        background(css) { document.body.style.background = css; },
        beep(freq, ms) { tone(freq || 880, ctx().currentTime, (ms || 120) / 1000, 'square', 0.1); },
        songs() { return songs.map((s) => s.title); },
        songInfo(name) { const s = findSong(name); return s ? { title: s.title, composer: s.composer, year: s.year } : null; },
        play(name, onEnd) {
            const s = findSong(name);
            if (!s) { console.warn('No song called ' + name); return 0; }
            return playSong(s, onEnd);
        },
        stop() { stopMusic(); },
        every(ms, fn) { const id = setInterval(() => safe(fn), Math.max(16, ms)); timers.push(id); return id; },
        after(ms, fn) { return setTimeout(() => safe(fn), ms); },
        cancel(id) { clearInterval(id); clearTimeout(id); },
        save(key, value) { store[key] = value; post({ type: 'store', store }); },
        load(key, fallback) { return Object.prototype.hasOwnProperty.call(store, key) ? store[key] : fallback; },
        home() { post({ type: 'home' }); },
    };
    window.app = app;

    document.getElementById('back').onclick = () => post({ type: 'home' });

    window.addEventListener('message', (e) => {
        const m = e.data || {};
        if (m.type !== 'run') return;
        songs = m.songs || [];
        store = m.store || {};
        document.body.className = m.skin;
        document.getElementById('navtitle').textContent = m.name || '';
        try {
            new Function('app', m.code)(app);       // eslint-disable-line no-new-func
        } catch (err) {
            crash(err);
        }
    });
    post({ type: 'ready' });
})();
