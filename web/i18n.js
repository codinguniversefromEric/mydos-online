// 中文／English 切換
//
// 做法很簡單：要翻譯的元素加上 data-en="英文 HTML"，中文就是元素原本的內容。
// 第一次切換時把中文存進 data-zh，之後兩邊互換。預設依瀏覽器語言：zh 開頭用中文，其他用英文。
// 程式裡的文字（留言簿、排行榜）用 MYDOS_T('中文', 'English') 取得目前語言的版本。
(function () {
    let lang;
    try { lang = localStorage.getItem('mydos-lang'); } catch (e) { /* 有些瀏覽器設定不能用 localStorage */ }
    if (lang !== 'zh' && lang !== 'en') lang = /^zh/i.test(navigator.language || '') ? 'zh' : 'en';

    const TITLE = {
        zh: 'MYDOS 1.0 — 在瀏覽器裡開機的 DOS 風格作業系統',
        en: 'MYDOS 1.0 — a DOS-style OS you can boot in your browser',
    };
    const listeners = [];

    function apply() {
        document.documentElement.lang = lang === 'zh' ? 'zh-Hant' : 'en';
        const h = document.documentElement.dataset;          // 其他頁面可以用 data-title-zh / data-title-en 指定自己的標題
        document.title = (lang === 'en' ? h.titleEn : h.titleZh) || TITLE[lang];
        document.querySelectorAll('[data-en]').forEach((el) => {
            if (el.dataset.zh === undefined) el.dataset.zh = el.innerHTML;
            el.innerHTML = lang === 'en' ? el.dataset.en : el.dataset.zh;
        });
        document.querySelectorAll('[data-href-en]').forEach((el) => {
            if (el.dataset.hrefZh === undefined) el.dataset.hrefZh = el.getAttribute('href');
            el.setAttribute('href', lang === 'en' ? el.dataset.hrefEn : el.dataset.hrefZh);
        });
        document.querySelectorAll('kbd[data-cmd]').forEach((k) => { k.title = (lang === 'en' ? 'Run ' : '執行 ') + k.dataset.cmd; });
        const btn = document.getElementById('langbtn');
        if (btn) btn.textContent = lang === 'en' ? '中' : 'EN';   // 按鈕顯示「切換過去」的語言
        listeners.forEach((f) => f(lang));
    }

    window.MYDOS_T = (zh, en) => (lang === 'en' ? en : zh);
    window.MYDOS_LANG = () => lang;
    window.MYDOS_ON_LANG = (f) => listeners.push(f);

    document.addEventListener('DOMContentLoaded', () => {
        apply();
        document.getElementById('langbtn')?.addEventListener('click', () => {
            lang = lang === 'en' ? 'zh' : 'en';
            try { localStorage.setItem('mydos-lang', lang); } catch (e) { /* 不能存也沒關係，只是下次不記得 */ }
            apply();
        });
    });
})();
