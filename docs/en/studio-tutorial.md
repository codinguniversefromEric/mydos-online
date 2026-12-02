# MYDOS Tutorial: App Studio 2010 — Writing a Phone App Like It's 2010

[中文](../studio-tutorial.md) | **English**

## Goal and result

The site gains a `studio/` page ("App Studio 2010" on the desktop): write code on the left, press **▶ Run**, and your app runs in the phone emulator on the right. You can install apps on the phone's home screen and switch between two 2010s looks:

| Look | Features |
| --- | --- |
| **Glossy** | Skeuomorphic: rounded grouped tables on a pinstripe background, a blue gradient title bar, glossy icons and dialogs, a round home button |
| **Holo** | The dark look of early smartphones: black background, cyan accents, square-cornered lists, three hardware keys below the screen |

Both looks are drawn by MYDOS in CSS; they borrow only the *style* of the era and use no icons, font files or trademarks from any real system.

Six sample apps come built in: Hello, Music, Tips (a tip calculator), To-Do, Torch (a flashlight) and Buggy (buggy on purpose, for practicing debugging).

## How it works

```text
studio.js (the frame)                     sandboxed iframe (the phone screen)
  editor, Console, home screen               runtime.js + runtime.css
        │ ① runtime goes in via srcdoc              │
        │ ◀────────── ② ready ──────────────────── │
        │ ③ run { code, skin, songs, store } ────▶ │ new Function('app', code)(app)
        │ ◀── log / crash / store / home ───────── │
```

**Why a sandbox?** Apps are code anyone can write. The iframe gets `allow-scripts` but not `allow-same-origin`, so an app can't reach the site's localStorage or cookies or touch the frame's DOM; it can only talk to the outside through `postMessage`. It's the same idea as the MYDOS kernel protecting itself: programs can misbehave, but they can't hurt the system.

**What's the build step?** Run first compiles the code with `new Function('app', code)` without running it; a syntax error stops right there (the Console says Build failed). Only then does the app start.

**The crash screen:** the runtime catches `error` and `unhandledrejection` and finds `<anonymous>:line:column` in the error's stack. `new Function` wraps the code in two extra lines, so the line number is reduced by 2, and the editor's gutter marks that line in red.

**App data:** `app.save()` sends data back to the frame, which keeps it in the browser's localStorage (one entry per app) and sends it in again with the next run message. The app itself never needs localStorage.

## Old songs: public-domain chiptunes

`app.play("Für Elise")` plays a built-in song. Recordings and 2010s pop songs are copyrighted, so the collection only has **pieces composed before 1929**, which are in the public domain, transcribed and arranged as 8-bit music by MYDOS:

| Piece | Composer | Year |
| --- | --- | --- |
| Für Elise | Beethoven | 1810 |
| Ode to Joy | Beethoven | 1824 |
| Canon in D | Pachelbel | c. 1680 |
| The Entertainer | Scott Joplin | 1902 |
| Greensleeves | Traditional | 16th century |
| Minuet in G | Petzold | 1725 |
| Twinkle, Twinkle | Traditional | 1761 |

**Notation** (`songs.js`): `"E5:0.5"` is E5 for half a beat, `"R:1"` is a one-beat rest. Each song has a melody (square wave) and a bass line (triangle wave).

**Note name to frequency:** convert to a MIDI number first (C4 = 60, A4 = 69), then use equal temperament:

```js
const midi = 12 * (octave + 1) + semitone;      // E5 → 76
const freq = 440 * Math.pow(2, (midi - 69) / 12);
```

Each note is one `OscillatorNode` plus a `GainNode`, all scheduled up front on the Web Audio timeline. A short fade at the start and end of each note avoids clicks. Stopping simply closes the whole `AudioContext`.

## Example: a tip calculator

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

The full API is under "API reference" at the top right of the Studio.

## Exercises

- [ ] Write a stopwatch app (`app.every(100, …)` plus start/stop buttons)
- [ ] Make a tiny piano with `app.beep()` (one button per note)
- [ ] Add another public-domain piece to `songs.js`, such as the Turkish March (Mozart, 1783)
- [ ] Advanced: add a new widget `app.image(url)` to the runtime, and think about how the sandbox affects it
- [ ] Advanced: store an app's code in the URL (say, as base64) to make "share this app" links
