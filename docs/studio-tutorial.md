# MYDOS 教學：App Studio 2010 — 像 2010 年代一樣寫手機 App

**中文** | [English](en/studio-tutorial.md)

## 目標與成果

網站多了一個 `studio/` 頁面（桌面上的「App Studio 2010」）：左邊寫程式，按 **▶ Run**，右邊的手機模擬器就會執行你的 app。可以把 app 安裝到手機主畫面，也可以在兩種 2010 年代風格之間切換：

| 外觀 | 特色 |
| --- | --- |
| **Glossy** | 寫實風：條紋背景的圓角分組表格、藍色漸層標題列、玻璃光澤的圖示和對話框、圓形 Home 鍵 |
| **Holo** | 早期智慧型手機的深色風：黑底、青藍色重點色、直角清單、下方三顆實體按鍵 |

兩種外觀都是 MYDOS 用 CSS 自己畫的，只借用那個年代的「風格」，沒有使用任何真實系統的圖示、字型檔或商標。

內建 6 個範例 app：Hello、Music、Tips（小費計算機）、To-Do、Torch（手電筒）、Buggy（故意有 bug，用來練習除錯）。

## 怎麼運作

```text
studio.js（外框）                         iframe sandbox（手機螢幕）
  編輯器、Console、主畫面                    runtime.js + runtime.css
        │ ① srcdoc 放進 runtime                    │
        │ ◀────────── ② ready ──────────────────── │
        │ ③ run { code, skin, songs, store } ────▶ │ new Function('app', code)(app)
        │ ◀── log / crash / store / home ───────── │
```

**為什麼要 sandbox？** app 是任何人都能寫的程式。iframe 只給 `allow-scripts`、不給 `allow-same-origin`，所以 app 的程式碼拿不到網站的 localStorage、cookie，也碰不到外框的 DOM，只能用 `postMessage` 跟外面說話。這跟 MYDOS 核心保護自己的想法一樣：程式可以亂寫，但傷不到系統。

**Build 是什麼？** 按 Run 時先用 `new Function('app', code)` 編譯一次但不執行，語法錯誤就停在這裡（Console 顯示 Build failed）。通過才啟動 app。

**當機畫面：** runtime 攔截 `error` 和 `unhandledrejection`，從錯誤的 stack 找出 `<anonymous>:行:欄`。`new Function` 會在程式碼前面多包兩行，所以行號要減 2，編輯器的行號欄會把那一行標紅。

**app 的資料：** `app.save()` 會把資料送回外框，存在瀏覽器的 localStorage（每個 app 一份）；下次開啟時再跟著 run 訊息送進去。app 本身完全不需要碰 localStorage。

## 老歌：公有領域的晶片音樂

`app.play("Für Elise")` 會播放內建的歌。錄音和 2010 年代的流行歌都有版權，所以這裡只收錄**作曲年代在 1929 年以前**的公有領域曲子，由 MYDOS 自己記譜、編成 8-bit：

| 曲目 | 作曲者 | 年代 |
| --- | --- | --- |
| Für Elise 給愛麗絲 | Beethoven | 1810 |
| Ode to Joy 歡樂頌 | Beethoven | 1824 |
| Canon in D 卡農 | Pachelbel | 約 1680 |
| The Entertainer | Scott Joplin | 1902 |
| Greensleeves 綠袖子 | 傳統曲 | 16 世紀 |
| Minuet in G 小步舞曲 | Petzold | 1725 |
| Twinkle, Twinkle 小星星 | 傳統曲 | 1761 |

**記譜格式**（`songs.js`）：`"E5:0.5"` 是 E5 半拍，`"R:1"` 是休止一拍。每首有旋律（方波）和低音（三角波）兩個聲部。

**音名換頻率：** 先換成 MIDI 編號（C4 = 60、A4 = 69），再用十二平均律：

```js
const midi = 12 * (octave + 1) + semitone;      // E5 → 76
const freq = 440 * Math.pow(2, (midi - 69) / 12);
```

每個音是一個 `OscillatorNode` 加一個 `GainNode`，用 Web Audio 的時間軸一次排好。開頭和結尾各做一小段音量漸變，避免「啪」的雜音。要停止時直接關掉整個 `AudioContext`。

## 範例：小費計算機

```js
app.title("Tips");
const bill = app.input("Amount", { number: true });
let pct = 15;
app.slider(0, 30, 15, (v) => { pct = v; update(); });
const total = app.label("Total: 0.00", { big: true });

function update() {
  total.set("Total: " + (bill.number() * (1 + pct / 100)).toFixed(2));
}
bill.onChange(update);
```

完整的 API 在 Studio 右上角的「API 說明」。

## 練習題

- [ ] 寫一個碼錶 app（`app.every(100, …)` 加開始／停止按鈕）
- [ ] 用 `app.beep()` 做一個可以彈的小鋼琴（每個按鈕一個音）
- [ ] 在 `songs.js` 加一首公有領域的曲子，例如〈土耳其進行曲〉（Mozart, 1783）
- [ ] 進階：在 runtime 加一個新元件 `app.image(url)`，想想 sandbox 對它有什麼影響
- [ ] 進階：把 app 的程式碼存成網址的一部分（例如 base64），做出「分享 app」的連結
