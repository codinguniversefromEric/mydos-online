// MYDOS 線上排行榜（網頁端）—— 跟留言簿用同一個 Supabase 專案（同一份 guestbook-config.js）
//
//   讀：開機前抓每款遊戲的前 10 名，就地寫進磁碟映像裡預留的 C:\GUEST\SCORES.TXT（SCORES 指令會顯示）
//   寫：遊戲結束時呼叫 submit_score()，核心從序列埠送出
//       「ESC ] 7777 ; SCORE ; 遊戲 ; 名字 ; 分數 BEL」，index.html 攔截後呼叫 Scores.submit()
//
// 注意：任何人都能直接呼叫 API 送一個假分數，這是好玩的排行榜，不是比賽。
// 資料庫有上限檢查和防洗版，看到離譜的分數到 Supabase 後台刪掉就好。

const Scores = (() => {
    const T = (zh, en) => (window.MYDOS_T ? window.MYDOS_T(zh, en) : zh);
    const cfg = window.MYDOS_GUESTBOOK || {};
    const enabled = !!(cfg.url && cfg.anonKey);
    const api = enabled ? cfg.url.trim().replace(/\/+$/, '').replace(/\/rest\/v1$/, '') + '/rest/v1/scores' : '';
    const headers = !enabled ? {} : cfg.anonKey.startsWith('eyJ')
        ? { apikey: cfg.anonKey, Authorization: 'Bearer ' + cfg.anonKey }
        : { apikey: cfg.anonKey };
    const GAMES = ['SNAKE', 'BLOCKS', '2048', 'CODEWORD', 'DEFRAG'];
    const MAX = { SNAKE: 3840, BLOCKS: 10000000, 2048: 4000000, CODEWORD: 1200, DEFRAG: 12000 };     // 跟 docs/sql/scores.sql 一致
    let boards = {};                     // { SNAKE: [{name, score, created_at}], … }
    let failed = false;
    let lastSubmit = 0;

    async function load() {
        if (!enabled) { render(); return; }
        const ctrl = new AbortController();
        const timer = setTimeout(() => ctrl.abort(), 6000);      // 太慢就不等，照常開機
        try {
            const results = await Promise.all(GAMES.map(async (g) => {
                const r = await fetch(api + '?select=name,score,created_at&game=eq.' + encodeURIComponent(g) +
                                      '&order=score.desc,id.asc&limit=10', { headers, signal: ctrl.signal });
                if (!r.ok) throw new Error('HTTP ' + r.status);
                return [g, await r.json()];
            }));
            boards = Object.fromEntries(results);
            failed = false;
        } catch (e) {
            console.warn('Scores: could not load', e);
            failed = true;
        } finally {
            clearTimeout(timer);
        }
        render();
    }

    function ascii(s) { return String(s).replace(/[^\x20-\x7e]/g, '?'); }
    function clean(s) { return String(s).replace(/[\x00-\x1f\x7f]/g, ''); }

    // 在映像裡找到 SCORES.TXT 的預留區，就地覆寫（大小不變，剩下的填 ^Z）
    function patchDisk(img) {
        if (!enabled || failed) return;
        const start = indexOf(img, new TextEncoder().encode('MYDOS HIGH SCORES - finish'));
        if (start < 0) return;
        let end = start;
        while (end < img.length && img[end] !== 0x1a) end++;
        while (end < img.length && img[end] === 0x1a) end++;
        const cap = end - start - 1;

        let text = 'MYDOS HIGH SCORES - finish a game on the web version to get listed\n' +
                   '==================================================================\n';
        for (const g of GAMES) {
            text += '\n' + g + '\n';
            const rows = boards[g] || [];
            if (!rows.length) text += '  (nobody yet - be the first!)\n';
            rows.forEach((e, i) => {
                text += '  ' + String(i + 1).padStart(2) + '. ' + ascii(e.name).padEnd(16) + String(e.score).padStart(9) + '\n';
            });
        }
        text += '\n';
        const bytes = new TextEncoder().encode(text).slice(0, cap);
        img.fill(0x1a, start, end);
        img.set(bytes, start);
    }

    function indexOf(hay, needle) {
        outer: for (let i = 0; i <= hay.length - needle.length; i++) {
            if (hay[i] !== needle[0]) continue;
            for (let j = 1; j < needle.length; j++) if (hay[i + j] !== needle[j]) continue outer;
            return i;
        }
        return -1;
    }

    async function submit(game, name, score) {
        game = String(game).toUpperCase();
        name = String(name).trim().slice(0, 16);
        score = parseInt(score, 10);
        if (!GAMES.includes(game) || !name || !(score > 0 && score <= MAX[game]))
            return { ok: false, text: 'High scores: that score cannot be listed.' };
        if (!enabled) return { ok: false, text: 'High scores are not set up on this site yet.' };
        if (Date.now() - lastSubmit < 10000) return { ok: false, text: 'High scores: please wait a few seconds.' };
        try {
            const r = await fetch(api, {
                method: 'POST',
                headers: { ...headers, 'Content-Type': 'application/json', Prefer: 'return=minimal' },
                body: JSON.stringify({ game, name, score }),
            });
            if (!r.ok) throw new Error('HTTP ' + r.status);
            lastSubmit = Date.now();
            const rows = boards[game] = (boards[game] || []).concat({ name, score, created_at: new Date().toISOString(), mine: true });
            rows.sort((a, b) => b.score - a.score);
            const rank = rows.findIndex((e) => e.mine) + 1;
            boards[game] = rows.slice(0, 10);
            render(game);
            return { ok: true, text: rank <= 10 ? `High scores: ${name} is #${rank} in ${game}!`
                                                 : `High scores: sent! (${game} top 10 starts at ${rows[9].score})` };
        } catch (e) {
            return { ok: false, text: 'High scores: could not send (' + e.message + ').' };
        }
    }

    // 桌面上的「排行榜」視窗：三個分頁
    let current = 'SNAKE';
    function render(game) {
        if (game) current = game;
        document.querySelectorAll('#highscores [data-game]').forEach((t) =>
            t.classList.toggle('on', t.dataset.game === current));
        const list = document.getElementById('hs-list');
        if (!list) return;
        list.textContent = '';
        if (!enabled) { list.textContent = T('這個網站還沒有設定線上排行榜。（站長：請看 docs/guestbook-setup.md）', 'Online high scores are not set up on this site yet. (Site owner: see docs/en/guestbook-setup.md)'); return; }
        if (failed) { list.textContent = T('排行榜暫時載入不了。', 'Could not load the high scores right now.'); return; }
        const rows = boards[current] || [];
        if (!rows.length) { list.textContent = T('還沒有人上榜，玩一場 ' + current + ' 成為第一名吧！', 'Nobody here yet. Play ' + current + ' and take #1!'); return; }
        const table = document.createElement('table');
        rows.forEach((e, i) => {
            const tr = table.insertRow();
            tr.className = e.mine ? 'mine' : '';
            tr.insertCell().textContent = (i + 1) + '.';
            tr.insertCell().textContent = clean(e.name);           // textContent：不會被當成 HTML
            tr.insertCell().textContent = e.score.toLocaleString('en-US');
        });
        list.append(table);
    }
    document.addEventListener('click', (ev) => {
        const t = ev.target.closest('#highscores [data-game]');
        if (t) render(t.dataset.game);
    });

    if (window.MYDOS_ON_LANG) window.MYDOS_ON_LANG(() => render());   // 切換語言就重畫
    return { enabled, load, patchDisk, submit, render };
})();
