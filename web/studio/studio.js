// MYDOS App Studio：編輯器、手機模擬器、主畫面、安裝 app。
// app 本身在 sandbox iframe 裡跑（runtime.js），這裡只負責外框和溝通。
(function () {
    'use strict';
    const $ = (id) => document.getElementById(id);
    const T = (zh, en) => (window.MYDOS_T ? window.MYDOS_T(zh, en) : zh);
    const TEMPLATES = window.STUDIO_TEMPLATES || [];
    const SONGS = window.STUDIO_SONGS || [];
    const COLORS = ['#e2445c', '#f4a321', '#3aa757', '#4a7fd6', '#7b5cd6', '#1aa3a3', '#d6589f', '#6b7a8f'];
    const GLYPHS = ['★', '◆', '●', '▲', '♥', '☂', '✎', '⚑'];

    // ---- 存檔（localStorage 可能不能用，就只留在記憶體裡）----
    const mem = {};
    const store = {
        get(k, d) { try { const v = localStorage.getItem('mydos-studio-' + k); return v == null ? d : JSON.parse(v); } catch (e) { return k in mem ? mem[k] : d; } },
        set(k, v) { mem[k] = v; try { localStorage.setItem('mydos-studio-' + k, JSON.stringify(v)); } catch (e) { /* 不能存也沒關係 */ } },
    };

    let skin = store.get('skin', 'glossy');
    let installed = store.get('apps', []);          // [{ id, name, color, glyph, code }]
    let current = store.get('project', { id: 'p-' + Date.now(), name: 'My App', code: TEMPLATES[0].code, from: 'hello' });
    let running = null;                              // { frame, name, appId }
    let runtimeHtml = null;

    // ---------------------------------------------------------------
    //  編輯器
    // ---------------------------------------------------------------
    const code = $('code'), gutter = $('gutter');
    let errLine = 0;
    function renderGutter() {
        const n = code.value.split('\n').length;
        let html = '';
        for (let i = 1; i <= n; i++) html += (i === errLine ? '<span class="err">' + i + '</span>' : i) + '\n';
        gutter.innerHTML = html;
        gutter.scrollTop = code.scrollTop;
    }
    code.addEventListener('input', () => { errLine = 0; renderGutter(); saveProject(); });
    code.addEventListener('scroll', () => { gutter.scrollTop = code.scrollTop; });
    code.addEventListener('keydown', (e) => {
        if (e.key === 'Tab') {                       // Tab 插入兩個空白，不要跳出編輯器
            e.preventDefault();
            const s = code.selectionStart;
            code.setRangeText('  ', s, code.selectionEnd, 'end');
            code.dispatchEvent(new Event('input'));
        } else if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) {
            e.preventDefault();
            run();
        } else if (e.key === 'Enter') {               // 換行時保留縮排
            const s = code.selectionStart;
            const lineStart = code.value.lastIndexOf('\n', s - 1) + 1;
            const indent = /^\s*/.exec(code.value.slice(lineStart, s))[0];
            const extra = /[{([]\s*$/.test(code.value.slice(lineStart, s)) ? '  ' : '';
            e.preventDefault();
            code.setRangeText('\n' + indent + extra, s, code.selectionEnd, 'end');
            code.dispatchEvent(new Event('input'));
        }
    });

    function saveProject() {
        current.code = code.value;
        current.name = $('projname').value.trim() || 'My App';
        store.set('project', current);
    }
    $('projname').addEventListener('input', saveProject);

    function openProject(p) {
        current = { id: p.id, name: p.name, code: p.code, from: p.from };
        code.value = p.code;
        $('projname').value = p.name;
        $('tabname').textContent = p.name.toLowerCase().replace(/[^a-z0-9]+/g, '-') + '.js';
        errLine = 0;
        renderGutter();
        saveProject();
        renderSide();
    }

    // ---------------------------------------------------------------
    //  Console
    // ---------------------------------------------------------------
    function log(text, cls) {
        const box = $('log');
        const d = document.createElement('div');
        d.className = 'lv-' + (cls || 'log');
        const t = new Date();
        const ts = document.createElement('span');
        ts.className = 't';
        ts.textContent = String(t.getHours()).padStart(2, '0') + ':' + String(t.getMinutes()).padStart(2, '0') + ':' + String(t.getSeconds()).padStart(2, '0') + '  ';
        d.append(ts, document.createTextNode(text));
        box.append(d);
        while (box.childNodes.length > 300) box.firstChild.remove();
        box.scrollTop = box.scrollHeight;
    }
    $('clearlog').onclick = () => { $('log').textContent = ''; };

    // ---------------------------------------------------------------
    //  模擬器
    // ---------------------------------------------------------------
    function setSkin(s) {
        skin = s;
        store.set('skin', s);
        $('device').className = 'device ' + s;
        document.querySelectorAll('#skins button').forEach((b) => b.classList.toggle('on', b.dataset.skin === s));
        $('simcap').textContent = s === 'glossy' ? 'Glossy 3.5" · 320×480' : 'Holo 3.7" · 320×480';
        $('carrier').textContent = s === 'glossy' ? 'MYDOS' : '';
        $('net').textContent = s === 'glossy' ? '3G' : 'H+';
        if (running) { const r = running; launch(r.code, r.name, r.appId); }   // 換外觀就重開 app
    }
    document.querySelectorAll('#skins button').forEach((b) => b.addEventListener('click', () => setSkin(b.dataset.skin)));

    // 手機縮放：模擬器高度不夠就整台縮小
    function fitDevice() {
        const wrap = $('simwrap'), dev = $('device');
        const s = Math.min(1, (wrap.clientHeight - 40) / 680, (wrap.clientWidth - 20) / 360);
        dev.style.transform = s < 1 ? 'scale(' + s.toFixed(3) + ')' : '';
        dev.style.margin = s < 1 ? (-(680 * (1 - s)) / 2) + 'px ' + (-(360 * (1 - s)) / 2) + 'px' : '';
    }
    window.addEventListener('resize', fitDevice);

    (function tick() {
        const d = new Date();
        $('clock').textContent = skin === 'glossy'
            ? d.getHours() + ':' + String(d.getMinutes()).padStart(2, '0')
            : String(d.getHours()).padStart(2, '0') + ':' + String(d.getMinutes()).padStart(2, '0');
        setTimeout(tick, 15000);
    })();

    function homeApps() {
        const builtin = TEMPLATES.map((t) => ({ id: 'tpl-' + t.id, name: t.name, color: t.color, glyph: t.glyph, code: t.code, builtin: true }));
        return builtin.concat(installed);
    }

    function renderHome() {
        const grid = $('grid'), dock = $('dock');
        grid.textContent = '';
        dock.textContent = '';
        const all = homeApps();
        const dockIds = ['tpl-music', 'tpl-todo', 'tpl-tips', 'tpl-light'];
        for (const a of all) {
            const el = document.createElement('div');
            el.className = 'app';
            const ic = document.createElement('div');
            ic.className = 'icon';
            ic.style.background = 'linear-gradient(' + a.color + ', ' + shade(a.color, -35) + ')';
            ic.textContent = a.glyph;
            const nm = document.createElement('div');
            nm.className = 'name';
            nm.textContent = a.name;
            el.append(ic, nm);
            el.onclick = () => launch(a.code, a.name, a.id);
            (dockIds.includes(a.id) ? dock : grid).append(el);
        }
    }
    function shade(hex, amt) {
        const n = parseInt(hex.slice(1), 16);
        const c = (v) => Math.max(0, Math.min(255, v + amt));
        return 'rgb(' + c(n >> 16) + ',' + c((n >> 8) & 255) + ',' + c(n & 255) + ')';
    }

    async function getRuntime() {
        if (runtimeHtml) return runtimeHtml;
        const v = (document.querySelector('script[src*="studio.js"]').src.split('?')[1] || '');
        const [js, css] = await Promise.all([
            fetch('runtime.js?' + v).then((r) => r.text()),
            fetch('runtime.css?' + v).then((r) => r.text()),
        ]);
        runtimeHtml = '<!doctype html><html><head><meta charset="utf-8"><style>' + css + '</style></head><body>' +
            '<div id="bar"><button id="back"><span>Home</span></button><div id="navtitle"></div></div><div id="app"></div>' +
            '<script>' + js.replace(/<\/script/gi, '<\\/script') + '<\/script></body></html>';
        return runtimeHtml;
    }

    async function launch(src, name, appId) {
        closeApp(true);
        const html = await getRuntime();
        const frame = document.createElement('iframe');
        frame.setAttribute('sandbox', 'allow-scripts');     // 不給 allow-same-origin：app 碰不到網站的資料
        frame.setAttribute('title', name);
        running = { frame, name, appId, code: src };
        frame.srcdoc = html;
        $('viewport').append(frame);
        $('home').style.visibility = 'hidden';
    }

    function closeApp(quiet) {
        if (!running) return;
        running.frame.remove();
        running = null;
        $('viewport').querySelectorAll('.crashbox').forEach((c) => c.remove());
        $('home').style.visibility = '';
        if (!quiet) $('buildstatus').textContent = 'Ready';
    }

    function showCrash(name) {
        const box = document.createElement('div');
        box.className = 'crashbox';
        const inner = document.createElement('div');
        inner.className = 'box';
        const b = document.createElement('b');
        const sp = document.createElement('span');
        if (skin === 'glossy') { b.textContent = '“' + name + '” quit unexpectedly'; sp.textContent = 'See the Console for details.'; }
        else { b.textContent = name + ' has stopped'; sp.textContent = 'Unfortunately, ' + name + ' has stopped. See the Console.'; }
        const ok = document.createElement('button');
        ok.textContent = 'OK';
        ok.onclick = () => closeApp();
        inner.append(b, sp, ok);
        box.append(inner);
        $('viewport').append(box);
    }

    // 從 iframe 來的訊息
    window.addEventListener('message', (e) => {
        if (!running || e.source !== running.frame.contentWindow) return;
        const m = e.data || {};
        if (!m.mydosStudio) return;
        if (m.type === 'ready') {
            const saved = store.get('data-' + running.appId, {});
            running.frame.contentWindow.postMessage({ type: 'run', code: running.code, songs: SONGS, skin, store: saved, name: running.name }, '*');
            log('Launched ' + running.name + ' (' + skin + ')', 'sys');
        } else if (m.type === 'log') {
            log(m.text, m.level);
        } else if (m.type === 'crash') {
            const where = m.line ? ' (line ' + m.line + ')' : '';
            log('✗ ' + running.name + ' crashed: ' + m.text + where, 'crash');
            if (running.appId === 'editor') {
                if (m.line) { errLine = m.line; renderGutter(); }
                $('buildstatus').textContent = T('執行錯誤', 'Runtime error') + where;
            }
            showCrash(running.name);
        } else if (m.type === 'store') {
            store.set('data-' + running.appId, m.store);
        } else if (m.type === 'home') {
            closeApp();
        }
    });

    // ---------------------------------------------------------------
    //  Run / Stop / Install
    // ---------------------------------------------------------------
    function run() {
        saveProject();
        errLine = 0;
        renderGutter();
        try {
            new Function('app', code.value);           // 只檢查語法，不執行
        } catch (err) {
            log('✗ Build failed: ' + err.message, 'error');
            $('buildstatus').textContent = T('建置失敗', 'Build failed');
            return;
        }
        $('buildstatus').textContent = T('執行中', 'Running');
        log('Build succeeded: ' + current.name, 'sys');
        launch(code.value, current.name, 'editor');
    }
    $('run').onclick = run;
    $('stop').onclick = () => { if (running) log('Stopped ' + running.name, 'sys'); closeApp(); };
    $('hwhome').onclick = () => closeApp();
    $('hwback').onclick = () => closeApp();
    $('hwmenu').onclick = () => { if (!running) log('Menu: long-press is not a thing yet. Try writing an app!', 'sys'); };

    $('install').onclick = () => {
        saveProject();
        let a = installed.find((x) => x.id === current.id);
        if (!a) {
            const i = installed.length;
            a = { id: current.id, color: COLORS[i % COLORS.length], glyph: GLYPHS[i % GLYPHS.length] };
            installed.push(a);
        }
        a.name = current.name;
        a.code = current.code;
        store.set('apps', installed);
        log('Installed ' + a.name + ' on the home screen', 'sys');
        closeApp(true);
        renderHome();
        renderSide();
    };

    // ---------------------------------------------------------------
    //  左邊的清單
    // ---------------------------------------------------------------
    function sideItem(name, color, glyph, on, onClick, onDelete) {
        const d = document.createElement('div');
        d.className = 'item' + (on ? ' on' : '');
        const ic = document.createElement('span');
        ic.className = 'ic';
        ic.style.background = color;
        ic.textContent = glyph;
        d.append(ic, document.createTextNode(name));
        d.onclick = onClick;
        if (onDelete) {
            const x = document.createElement('button');
            x.className = 'del';
            x.textContent = '✕';
            x.title = 'Uninstall';
            x.onclick = (e) => { e.stopPropagation(); onDelete(); };
            d.append(x);
        }
        return d;
    }
    function renderSide() {
        const t = $('templates'), m = $('myapps');
        t.textContent = '';
        m.textContent = '';
        for (const tp of TEMPLATES) {
            t.append(sideItem(tp.name, tp.color, tp.glyph, current.from === tp.id && !installed.some((a) => a.id === current.id), () => {
                openProject({ id: 'p-' + Date.now(), name: tp.name === 'Hello' ? 'My App' : 'My ' + tp.name, code: tp.code, from: tp.id });
                log('New project from template: ' + tp.name, 'sys');
            }));
        }
        if (!installed.length) {
            const e = document.createElement('div');
            e.className = 'empty';
            e.textContent = T('還沒有安裝的 app', 'No apps installed yet');
            m.append(e);
        }
        for (const a of installed) {
            m.append(sideItem(a.name, a.color, a.glyph, current.id === a.id, () => openProject({ id: a.id, name: a.name, code: a.code, from: '' }), () => {
                installed = installed.filter((x) => x.id !== a.id);
                store.set('apps', installed);
                log('Uninstalled ' + a.name, 'sys');
                if (running && running.appId === a.id) closeApp();
                renderHome();
                renderSide();
            }));
        }
    }

    // ---- 說明 ----
    $('helpbtn').onclick = () => $('help').classList.add('show');
    $('helpclose').onclick = () => $('help').classList.remove('show');
    $('help').addEventListener('click', (e) => { if (e.target.id === 'help') $('help').classList.remove('show'); });
    if (window.MYDOS_ON_LANG) window.MYDOS_ON_LANG(() => renderSide());

    // ---- 開始 ----
    if (/[?&]embed=1/.test(location.search)) document.body.classList.add('embed');   // 在 MYDOS 桌面的視窗裡
    code.value = current.code;
    $('projname').value = current.name;
    renderGutter();
    setSkin(skin);
    renderHome();
    renderSide();
    fitDevice();
    log('MYDOS App Studio 2010 ready. Pick a template, edit, press ▶ Run (Ctrl+Enter).', 'sys');
})();
