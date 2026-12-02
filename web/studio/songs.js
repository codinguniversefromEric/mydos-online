// App Studio 的音樂：全部是公有領域的老曲子（作曲年代都在 1929 年以前），
// 由 MYDOS 自己記譜、編成 8-bit 晶片音樂。沒有使用任何錄音或現代編曲。
//
// 格式：每個聲部是一串「音名八度:拍數」，例如 "E5:0.5" 是 E5 半拍，"R:1" 是休止一拍。
// 拍數以四分音符 = 1 計算；tempo 是每分鐘幾拍。wave 是音色（square 方波、triangle 三角波）。
window.STUDIO_SONGS = [
    {
        id: 'elise', title: 'Für Elise', composer: 'Beethoven', year: 1810, tempo: 72,
        voices: [
            { wave: 'square', notes:
              'E5:0.25 D#5:0.25 E5:0.25 D#5:0.25 E5:0.25 B4:0.25 D5:0.25 C5:0.25 A4:0.5 R:0.25 ' +
              'C4:0.25 E4:0.25 A4:0.25 B4:0.5 R:0.25 E4:0.25 G#4:0.25 B4:0.25 C5:0.5 R:0.25 ' +
              'E4:0.25 E5:0.25 D#5:0.25 E5:0.25 D#5:0.25 E5:0.25 B4:0.25 D5:0.25 C5:0.25 A4:0.5 R:0.25 ' +
              'C4:0.25 E4:0.25 A4:0.25 B4:0.5 R:0.25 E4:0.25 C5:0.25 B4:0.25 A4:1' },
            { wave: 'triangle', notes:
              'R:2 A2:0.25 E3:0.25 A3:0.25 R:0.75 E2:0.25 E3:0.25 G#3:0.25 R:0.75 A2:0.25 E3:0.25 A3:0.25 R:0.5 ' +
              'R:2 A2:0.25 E3:0.25 A3:0.25 R:0.75 E2:0.25 E3:0.25 G#3:0.25 R:0.75 A2:1' },
        ],
    },
    {
        id: 'joy', title: 'Ode to Joy', composer: 'Beethoven', year: 1824, tempo: 132,
        voices: [
            { wave: 'square', notes:
              'E4:1 E4:1 F4:1 G4:1 G4:1 F4:1 E4:1 D4:1 C4:1 C4:1 D4:1 E4:1 E4:1.5 D4:0.5 D4:2 ' +
              'E4:1 E4:1 F4:1 G4:1 G4:1 F4:1 E4:1 D4:1 C4:1 C4:1 D4:1 E4:1 D4:1.5 C4:0.5 C4:2 ' +
              'D4:1 D4:1 E4:1 C4:1 D4:1 E4:0.5 F4:0.5 E4:1 C4:1 D4:1 E4:0.5 F4:0.5 E4:1 D4:1 C4:1 D4:1 G3:2 ' +
              'E4:1 E4:1 F4:1 G4:1 G4:1 F4:1 E4:1 D4:1 C4:1 C4:1 D4:1 E4:1 D4:1.5 C4:0.5 C4:2' },
            { wave: 'triangle', notes:
              'C3:2 G2:2 C3:2 G2:2 A2:2 F2:2 G2:2 G2:2 C3:2 G2:2 C3:2 G2:2 A2:2 F2:2 G2:2 C3:2 ' +
              'G2:2 C3:2 G2:2 C3:2 G2:2 C3:2 G2:2 G2:2 C3:2 G2:2 C3:2 G2:2 A2:2 F2:2 G2:2 C3:2' },
        ],
    },
    {
        id: 'canon', title: 'Canon in D', composer: 'Pachelbel', year: 1680, tempo: 76,
        voices: [
            { wave: 'square', notes:
              'F#5:2 E5:2 D5:2 C#5:2 B4:2 A4:2 B4:2 C#5:2 ' +
              'D5:2 C#5:2 B4:2 A4:2 G4:2 F#4:2 G4:2 E4:2 ' +
              'D4:0.5 F#4:0.5 A4:0.5 G4:0.5 F#4:0.5 D4:0.5 F#4:0.5 E4:0.5 D4:0.5 B3:0.5 D4:0.5 A4:0.5 G4:0.5 B4:0.5 A4:0.5 G4:0.5 ' +
              'F#4:0.5 D4:0.5 E4:0.5 C#5:0.5 D5:0.5 F#5:0.5 A5:0.5 A4:0.5 B4:0.5 G4:0.5 A4:0.5 F#4:0.5 D4:0.5 D5:1.5 D5:2' },
            { wave: 'triangle', notes:
              'D3:2 A2:2 B2:2 F#2:2 G2:2 D2:2 G2:2 A2:2 ' +
              'D3:2 A2:2 B2:2 F#2:2 G2:2 D2:2 G2:2 A2:2 ' +
              'D3:2 A2:2 B2:2 F#2:2 G2:2 D2:2 G2:2 A2:2 D3:2' },
        ],
    },
    {
        id: 'entertainer', title: 'The Entertainer', composer: 'Scott Joplin', year: 1902, tempo: 96,
        voices: [
            { wave: 'square', notes:
              'D5:0.25 D#5:0.25 E5:0.25 C6:0.5 E5:0.25 C6:0.5 E5:0.25 C6:1.25 R:0.25 ' +
              'C6:0.25 D6:0.25 D#6:0.25 E6:0.25 C6:0.25 D6:0.25 E6:0.5 B5:0.25 D6:0.5 C6:1.5 R:0.5 ' +
              'D5:0.25 D#5:0.25 E5:0.25 C6:0.5 E5:0.25 C6:0.5 E5:0.25 C6:1.25 R:0.25 ' +
              'A5:0.25 G5:0.25 F#5:0.25 A5:0.25 C6:0.25 E6:0.5 D6:0.25 C6:0.25 A5:0.25 D6:1.5 R:0.5' },
            { wave: 'triangle', notes:
              'R:0.75 C3:0.5 G3:0.5 C3:0.5 G3:0.5 F2:0.5 A3:0.5 F2:0.5 A3:0.5 ' +
              'C3:0.5 G3:0.5 G2:0.5 F3:0.5 C3:0.5 E3:0.5 C3:1 ' +
              'C3:0.5 G3:0.5 C3:0.5 G3:0.5 F2:0.5 A3:0.5 F2:0.5 A3:0.5 ' +
              'D3:0.5 F#3:0.5 D3:0.5 F#3:0.5 G2:0.5 B3:0.5 G2:1' },
        ],
    },
    {
        id: 'greensleeves', title: 'Greensleeves', composer: 'Traditional', year: 1580, tempo: 150,
        voices: [
            { wave: 'square', notes:
              'A4:1 C5:2 D5:1 E5:1.5 F5:0.5 E5:1 D5:2 B4:1 G4:1.5 A4:0.5 B4:1 C5:2 A4:1 ' +
              'A4:1.5 G#4:0.5 A4:1 B4:2 G#4:1 E4:2 A4:1 C5:2 D5:1 E5:1.5 F5:0.5 E5:1 D5:2 B4:1 ' +
              'G4:1.5 A4:0.5 B4:1 C5:1.5 B4:0.5 A4:1 G#4:1.5 F#4:0.5 G#4:1 A4:3' },
            { wave: 'triangle', notes:
              'R:1 A2:3 C3:3 G2:3 E2:3 A2:3 F2:3 E2:3 E2:3 A2:3 C3:3 G2:3 E2:3 A2:3 E2:3 A2:3' },
        ],
    },
    {
        id: 'minuet', title: 'Minuet in G', composer: 'Petzold', year: 1725, tempo: 120,
        voices: [
            { wave: 'square', notes:
              'D5:1 G4:0.5 A4:0.5 B4:0.5 C5:0.5 D5:1 G4:1 G4:1 ' +
              'E5:1 C5:0.5 D5:0.5 E5:0.5 F#5:0.5 G5:1 G4:1 G4:1 ' +
              'C5:1 D5:0.5 C5:0.5 B4:0.5 A4:0.5 B4:1 C5:0.5 B4:0.5 A4:0.5 G4:0.5 ' +
              'F#4:1 G4:0.5 A4:0.5 B4:0.5 G4:0.5 A4:3' },
            { wave: 'triangle', notes:
              'G3:2 A3:1 B3:3 C4:3 B3:3 A3:3 G3:3 D4:2 B3:1 G3:1 D4:1 D3:1 C4:1 B3:1 A3:1' },
        ],
    },
    {
        id: 'twinkle', title: 'Twinkle, Twinkle', composer: 'Traditional', year: 1761, tempo: 120,
        voices: [
            { wave: 'square', notes:
              'C5:1 C5:1 G5:1 G5:1 A5:1 A5:1 G5:2 F5:1 F5:1 E5:1 E5:1 D5:1 D5:1 C5:2 ' +
              'G5:1 G5:1 F5:1 F5:1 E5:1 E5:1 D5:2 G5:1 G5:1 F5:1 F5:1 E5:1 E5:1 D5:2 ' +
              'C5:1 C5:1 G5:1 G5:1 A5:1 A5:1 G5:2 F5:1 F5:1 E5:1 E5:1 D5:1 D5:1 C5:2' },
            { wave: 'triangle', notes:
              'C3:2 E3:2 F3:2 E3:2 D3:2 C3:2 G2:2 C3:2 ' +
              'E3:2 D3:2 C3:2 G2:2 E3:2 D3:2 C3:2 G2:2 ' +
              'C3:2 E3:2 F3:2 E3:2 D3:2 C3:2 G2:2 C3:2' },
        ],
    },
];
