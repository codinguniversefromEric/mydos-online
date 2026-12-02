// MYDOS「解說」視窗：每打一個指令，畫出它在 OS 裡經過了哪幾層、各做了多少事，並附上說明。
//
// 數字是核心真的量出來的：src/stats.c 在指令前後各拍一張計數器快照，
// 把差值用 OSC 序列「ESC ] 7777 ; STAT ; 指令 ; sys=… ; rd=… …」從序列埠送出來，
// index.html 攔截後呼叫 Explain.show()。
const Explain = (() => {
    const T = (zh, en) => (window.MYDOS_T ? window.MYDOS_T(zh, en) : zh);
    const REPO = 'https://github.com/codinguniversefromEric/mydos-online/blob/main/';

    // 每個指令：中英文說明、原始碼、教學、建議下一步
    const CMDS = {
        HELP: { zh: '命令列裡有一張指令表（名字、說明、函式指標）。HELP 只是把這張表印出來，完全不用讀磁碟。新增指令只要在表裡加一行。',
                en: 'The shell keeps a table of commands (name, description, function pointer). HELP just prints that table; no disk access at all. Adding a command is one more line in the table.',
                src: 'src/shell.c', tut: 'milestone3-tutorial.md', next: ['VER', 'DIR'] },
        VER:  { zh: '印出寫死在 version.h 裡的版本字串，是最簡單的內建指令：沒有系統呼叫、沒有磁碟，只有畫字。',
                en: 'Prints the version string from version.h. The simplest built-in: no system calls, no disk, just drawing text.',
                src: 'src/shell.c', tut: 'milestone3-tutorial.md', next: ['MEM', 'TIME'] },
        CLS:  { zh: '把 framebuffer 的文字區塗成背景色，游標回到左上角；同時送出 ANSI 的「清畫面」給網頁的終端機。',
                en: 'Paints the framebuffer text area with the background color and moves the cursor home; also sends the ANSI "clear screen" code to the web terminal.',
                src: 'src/term.c', tut: 'milestone2-tutorial.md', next: ['COLOR 1F', 'DIR'] },
        COLOR:{ zh: '把兩位十六進位的 DOS 色碼（背景、前景）換成 24-bit 顏色，之後畫的字都用新顏色。試試 COLOR 1F（藍底白字）和 COLOR 07（還原）。',
                en: 'Turns a two-digit DOS color code (background, foreground) into 24-bit colors used for everything drawn next. Try COLOR 1F (white on blue) and COLOR 07 (back to normal).',
                src: 'src/shell.c', tut: 'milestone6-tutorial.md', next: ['COLOR 07', 'CLS'] },
        ECHO: { zh: '把參數原樣印出來。在批次檔裡，ECHO OFF 會關掉「執行前先顯示指令」。',
                en: 'Prints its arguments as-is. In batch files, ECHO OFF stops each command from being shown before it runs.',
                src: 'src/shell.c', tut: 'milestone8-tutorial.md', next: ['DEMO Ada'] },
        DIR:  { zh: '檔案系統先把路徑一段一段往下找，找到目錄的第一個 cluster，再沿著 FAT 鏈結把整個目錄讀進來。每 32 byte 是一筆檔案資料（8.3 檔名、大小、日期、第一個 cluster）。讀了幾個磁區就是下面的數字。',
                en: 'The file system walks the path one component at a time to find the directory\'s first cluster, then follows the FAT chain to read the whole directory. Every 32 bytes is one entry (8.3 name, size, date, first cluster). The sectors read are counted below.',
                src: 'src/fat.c', tut: 'milestone6-tutorial.md', next: ['DIR \\BIN', 'TYPE README.TXT'] },
        CD:   { zh: 'CD 只改命令列記住的「目前目錄」字串，但要先確認那個目錄真的存在，所以會讀磁碟一次。相對路徑和 .. 都由 path_resolve() 換算成完整路徑。',
                en: 'CD only changes the shell\'s "current directory" string, but first checks that the directory exists, so it reads the disk once. Relative paths and .. are turned into full paths by path_resolve().',
                src: 'src/cmd_fs.c', tut: 'milestone6-tutorial.md', next: ['DIR', 'CD ..'] },
        MD:   { zh: '在父目錄找一個空位寫入新的目錄項目，再配一個 cluster 放 . 和 ..。會「寫」磁碟，所以下面的寫入數字不是 0。',
                en: 'Finds a free slot in the parent directory for the new entry, then allocates a cluster holding . and .. — it writes to disk, so the write count below isn\'t zero.',
                src: 'src/fat.c', tut: 'milestone6-tutorial.md', next: ['DIR', 'RD TEST'] },
        RD:   { zh: '確認目錄是空的，把它的 cluster 鏈還給 FAT（標成 0），再把目錄項目第一個字元改成 0xE5 表示已刪除。',
                en: 'Checks the directory is empty, returns its cluster chain to the FAT (marks it 0), then sets the entry\'s first byte to 0xE5, meaning deleted.',
                src: 'src/fat.c', tut: 'milestone6-tutorial.md', next: ['DIR'] },
        TYPE: { zh: '找到檔案的第一個 cluster，沿著 FAT 的「下一站」一路讀到 0xFFFF，再把內容印出來，遇到 ^Z（DOS 的檔案結尾）就停。',
                en: 'Finds the file\'s first cluster, follows the FAT\'s "next stop" entries until 0xFFFF, prints the contents, and stops at ^Z (DOS\'s end-of-file mark).',
                src: 'src/cmd_fs.c', tut: 'milestone6-tutorial.md', next: ['WC README.TXT', 'COPY README.TXT A.TXT'] },
        COPY: { zh: '先把來源整個讀進記憶體（kmalloc），再寫成新檔：先配 cluster、寫資料、寫兩份 FAT，最後才寫目錄項目，這個順序讓斷電時損失最小。COPY CON 則是從鍵盤讀。',
                en: 'Reads the whole source into memory (kmalloc), then writes the new file: allocate clusters, write data, write both FAT copies, and the directory entry last — an order that minimizes damage on power loss. COPY CON reads from the keyboard instead.',
                src: 'src/fat.c', tut: 'milestone6-tutorial.md', next: ['DIR', 'TYPE A.TXT'] },
        DEL:  { zh: '刪除不會清掉資料本身：只是把 cluster 鏈在 FAT 裡標回 0、目錄項目標成 0xE5。這也是為什麼以前有「救回誤刪檔案」的工具。',
                en: 'Deleting doesn\'t erase the data: it only marks the cluster chain 0 in the FAT and the entry 0xE5. That\'s why "undelete" tools used to exist.',
                src: 'src/fat.c', tut: 'milestone6-tutorial.md', next: ['DIR'] },
        REN:  { zh: '改名只改目錄項目裡的 11 個字元，檔案內容一個 byte 都不動，所以只讀寫一個磁區。',
                en: 'Renaming only changes the 11 name bytes in the directory entry; not a byte of the file moves, so only one sector is read and written.',
                src: 'src/fat.c', tut: 'milestone6-tutorial.md', next: ['DIR'] },
        VOL:  { zh: '從開機磁區的 BPB 讀出磁碟標籤，再數 FAT 裡有幾個 0（空的 cluster）算出剩餘空間。FAT 掛載時就整張讀進記憶體了，所以不用再讀磁碟。',
                en: 'Reads the volume label from the boot sector\'s BPB and counts the zeros (free clusters) in the FAT for free space. The FAT was loaded into memory at mount time, so no disk reads.',
                src: 'src/fat.c', tut: 'milestone6-tutorial.md', next: ['DIR', 'MEM'] },
        MEM:  { zh: '實體記憶體用點陣圖管理（一頁 4 KB 一個 bit），核心 heap 是一串區塊。MEM 把兩邊的使用量加總印出來。',
                en: 'Physical memory is tracked with a bitmap (one bit per 4 KB page); the kernel heap is a list of blocks. MEM adds up and prints both.',
                src: 'src/pmm.c', tut: 'milestone4-tutorial.md', next: ['HELLO', 'MEM'] },
        TIME: { zh: '從主機板 CMOS 的 RTC 讀時分秒：要等「更新中」旗標清掉、連讀兩次一樣才算數，再把 BCD 格式轉成一般數字。',
                en: 'Reads hours, minutes and seconds from the motherboard\'s CMOS RTC: wait for the update flag to clear, read twice until both match, then convert from BCD.',
                src: 'src/rtc.c', tut: 'milestone5-tutorial.md', next: ['DATE', 'UPTIME'] },
        DATE: { zh: '同樣從 RTC 讀年月日，再用 Sakamoto 公式算出星期幾。',
                en: 'Reads the date from the RTC too, then works out the weekday with Sakamoto\'s method.',
                src: 'src/rtc.c', tut: 'milestone5-tutorial.md', next: ['TIME', 'UPTIME'] },
        UPTIME:{ zh: 'PIT 計時器每 10 ms 發一次中斷，核心每次 ticks++。開機多久 = ticks × 10 ms。下面的「計時器中斷」就是這個指令執行期間收到的次數。',
                en: 'The PIT timer interrupts every 10 ms and the kernel does ticks++. Uptime = ticks × 10 ms. The timer interrupts below are the ones received while this command ran.',
                src: 'src/timer.c', tut: 'milestone5-tutorial.md', next: ['TIME'] },
        SIGN: { zh: '留言先寫進 C:\\GUEST\\BOOK.TXT，再用看不見的 OSC 跳脫序列從序列埠送給網頁，網頁再存到線上資料庫。',
                en: 'The message goes into C:\\GUEST\\BOOK.TXT first, then an invisible OSC escape sequence carries it over the serial port to the web page, which stores it in the online database.',
                src: 'src/shell.c', tut: 'guestbook-setup.md', next: ['GUESTBOOK'] },
        GUESTBOOK:{ zh: '就是 TYPE C:\\GUEST\\BOOK.TXT。網頁在開機前已經把線上留言直接寫進磁碟映像裡這個檔案的位置。',
                en: 'It\'s just TYPE C:\\GUEST\\BOOK.TXT. Before boot, the page wrote the online messages straight into this file\'s spot in the disk image.',
                src: 'src/shell.c', tut: 'guestbook-setup.md', next: ['SIGN'] },
        REBOOT:{ zh: '對鍵盤控制器（port 0x64）送 0xFE。PC/AT 時代留下的怪招：鍵盤控制器有一條線接到 CPU 的 reset 腳。',
                en: 'Sends 0xFE to the keyboard controller (port 0x64) — an odd PC/AT-era trick: the keyboard controller has a wire to the CPU\'s reset pin.',
                src: 'src/shell.c', tut: 'milestone3-tutorial.md', next: [] },
    };
    const PROGS = {
        HELLO: { zh: '這是一支在 ring 3 跑的程式：核心讀 HELLO.EXE（ELF 格式）、把程式段複製到 0x400000、配好使用者堆疊，再用 iretq「假裝從中斷返回」進入 ring 3。程式每印一行字都要用 int 0x80 請核心代勞，所以系統呼叫數字不是 0。',
                 en: 'A program running in ring 3: the kernel reads HELLO.EXE (ELF), copies its segments to 0x400000, sets up a user stack, and enters ring 3 by "returning from an interrupt" with iretq. Every line it prints goes through int 0x80, hence the system calls.',
                 src: 'src/process.c', tut: 'milestone7-tutorial.md', next: ['CRASH', 'WC README.TXT'] },
        CRASH: { zh: '程式故意做壞事（寫位址 0、讀核心記憶體、碰 I/O port）。CPU 立刻觸發例外，核心看 CS 的最低兩個 bit 發現出事的是 ring 3，就只結束這支程式，系統繼續跑。下面「程式當掉」就是被攔下的次數。',
                 en: 'The program misbehaves on purpose (writes address 0, reads kernel memory, touches I/O ports). The CPU raises an exception; the kernel sees from CS\'s low two bits that ring 3 was at fault and ends just that program — the system keeps going. "Program faults" below counts the catches.',
                 src: 'src/process.c', tut: 'milestone7-tutorial.md', next: ['CRASH KERNEL', 'CRASH PORT'] },
        WC:    { zh: '程式用 open/read/close 三個系統呼叫讀檔：核心把整個檔案讀進緩衝區，再一次一段複製給程式。程式自己數行、字、byte。',
                 en: 'The program reads the file with open/read/close system calls: the kernel loads the whole file into a buffer and copies it out piece by piece. The program counts lines, words and bytes itself.',
                 src: 'user/programs/wc.c', tut: 'milestone7-tutorial.md', next: ['UPPER README.TXT LOUD.TXT'] },
        UPPER: { zh: '讀一個檔、轉大寫、寫成新檔。寫入模式的資料先累積在核心緩衝區，close 時才真的寫進 FAT16，所以磁碟寫入集中在最後。',
                 en: 'Reads a file, upper-cases it and writes a new one. Written data collects in a kernel buffer and only reaches FAT16 on close, so the disk writes happen at the end.',
                 src: 'user/programs/upper.c', tut: 'milestone7-tutorial.md', next: ['TYPE LOUD.TXT'] },
        GUESS: { zh: '程式呼叫 readline 系統呼叫等你輸入；等待時核心用 hlt 讓 CPU 睡覺，所以計時器中斷很多、系統呼叫卻很少。',
                 en: 'The program waits in the readline system call; meanwhile the kernel sleeps the CPU with hlt, so there are many timer interrupts but few system calls.',
                 src: 'user/programs/guess.c', tut: 'milestone7-tutorial.md', next: ['LIFE'] },
        LIFE:  { zh: '每一代都用 gotoxy 和 puts 只重畫有變的格子，所以系統呼叫數量很大，這就是「畫面也要經過核心」的代價。',
                 en: 'Each generation redraws only changed cells with gotoxy and puts, so the system call count is huge — the price of every screen update going through the kernel.',
                 src: 'user/programs/life.c', tut: 'milestone7-tutorial.md', next: ['SNAKE'] },
        GAMES: { zh: '這是一個批次檔（GAMES.BAT）：命令列一行一行讀它、交給 shell_execute 執行，跟你自己打字一樣。', en: 'This is a batch file (GAMES.BAT): the shell reads it line by line and hands each line to shell_execute, exactly as if you typed it.',
                 src: 'src/batch.c', tut: 'milestone8-tutorial.md', next: ['SNAKE', 'DEFRAG'] },
        DEMO:  { zh: '批次檔示範：%1 換成參數、IF 和 GOTO 跳轉，中間還執行了 HELLO.EXE，所以「程式」也會亮。', en: 'The batch file demo: %1 is replaced with your argument, IF and GOTO jump around, and it runs HELLO.EXE in the middle, so "Program" lights up too.',
                 src: 'src/batch.c', tut: 'milestone8-tutorial.md', next: ['TYPE \\BIN\\DEMO.BAT'] },
        SCORES:{ zh: '批次檔，內容是 TYPE \\GUEST\\SCORES.TXT。網頁在開機前把線上排行榜寫進這個檔案。', en: 'A batch file containing TYPE \\GUEST\\SCORES.TXT. The page wrote the online high scores into that file before boot.',
                 src: 'disk/BIN/SCORES.BAT', tut: 'highscores-tutorial.md', next: ['SNAKE'] },
    };
    const GAME = { zh: '遊戲是普通的 ring 3 程式：用 pollkey 系統呼叫不等待地讀鍵盤、用 sleep 控制速度、只重畫有變的格子。玩一局下來系統呼叫可能上萬次。',
                   en: 'Games are ordinary ring 3 programs: pollkey reads the keyboard without waiting, sleep sets the pace, and only changed cells are redrawn. One round can make tens of thousands of system calls.',
                   src: 'user/programs/', tut: 'games-tutorial.md', next: ['MEM', 'SCORES'] };
    ['SNAKE', 'BLOCKS', 'MINES', '2048', 'CODEWORD', 'DEFRAG'].forEach((g) => { PROGS[g] = Object.assign({}, GAME, { src: 'user/programs/' + g.toLowerCase() + '.c' }); });
    const ALIAS = { CHDIR: 'CD', MKDIR: 'MD', RMDIR: 'RD', ERASE: 'DEL', RENAME: 'REN' };

    const LAYERS = [
        { id: 'you',  zh: '你（鍵盤）',          en: 'You (keyboard)',        sub: 'IRQ1 · keyboard.c' },
        { id: 'shell',zh: '命令列',              en: 'Command prompt',        sub: 'shell.c · cmd_fs.c · batch.c' },
        { id: 'prog', zh: '程式（ring 3）',      en: 'Program (ring 3)',      sub: 'C:\\BIN\\*.EXE' },
        { id: 'sys',  zh: '系統呼叫 int 0x80',   en: 'System calls int 0x80', sub: 'syscall.c' },
        { id: 'fs',   zh: '檔案系統 FAT16',      en: 'File system FAT16',     sub: 'fat.c' },
        { id: 'mem',  zh: '記憶體管理',          en: 'Memory manager',        sub: 'pmm.c · vmm.c · heap.c' },
        { id: 'drv',  zh: '驅動程式',            en: 'Drivers',               sub: 'ata.c · term.c · timer.c' },
        { id: 'hw',   zh: '硬體',                en: 'Hardware',              sub: 'disk · screen · CPU' },
    ];

    let last = null;

    function parse(data) {
        // data = "STAT;指令;sys=1;rd=2;…"
        const parts = data.split(';');
        const s = { cmd: parts[1] || '' };
        for (const p of parts.slice(2)) { const [k, v] = p.split('='); s[k] = parseInt(v, 10) || 0; }
        return s;
    }

    function info(s) {
        let name = (s.cmd.trim().split(/\s+/)[0] || '').toUpperCase();
        if (/^CD[.\\]/.test(name)) name = 'CD';
        if (/^ECHO\./.test(name)) name = 'ECHO';
        name = ALIAS[name] || name;
        if (CMDS[name]) return { name, kind: 'builtin', ...CMDS[name] };
        const base = name.replace(/\.(EXE|BAT)$/, '');
        if (PROGS[base]) return { name: base, kind: s.prog ? 'program' : 'batch', ...PROGS[base] };
        if (s.prog) return { name: base, kind: 'program', ...PROGS.HELLO,
            zh: '這是一支 ring 3 程式。核心先在目前目錄和 \\BIN 找 ' + base + '.EXE，找到後載入 ELF、進入 ring 3；程式要做的每件事都經過系統呼叫。',
            en: 'A ring 3 program. The kernel looked for ' + base + '.EXE in the current directory and \\BIN, loaded the ELF and entered ring 3; everything it does goes through system calls.' };
        return { name: base, kind: 'unknown', src: 'src/shell.c', tut: 'milestone7-tutorial.md', next: ['HELP', 'DIR \\BIN'],
            zh: '這不是內建指令，所以命令列依序在目前目錄和 \\BIN 找 ' + base + '.EXE 和 ' + base + '.BAT。都找不到就回「Bad command or file name」——找的過程讀了下面這些磁區。',
            en: 'Not a built-in, so the shell looked for ' + base + '.EXE and ' + base + '.BAT in the current directory and \\BIN. Finding neither gives "Bad command or file name" — the search read the sectors below.' };
    }

    function lit(s, inf) {
        return {
            you: true, shell: true,
            prog: s.prog > 0,
            sys: s.sys > 0,
            fs: s.rd + s.wr > 0 || s.sysf > 0 || ['DIR', 'CD', 'MD', 'RD', 'TYPE', 'COPY', 'DEL', 'REN', 'VOL'].includes(inf.name),
            mem: s.pg + s.pf + s.km > 0 || inf.name === 'MEM',
            drv: true, hw: true,
        };
    }

    function badge(id, s) {
        const n = (v) => v.toLocaleString('en-US');
        switch (id) {
        case 'you':   return s.kbd ? T(n(s.kbd) + ' 次按鍵中斷', n(s.kbd) + ' key IRQs')
                                 : T('網頁版：按鍵經由序列埠進來', 'web: keys arrive via the serial port');
        case 'prog':  return s.prog ? T(n(s.prog) + ' 支程式', n(s.prog) + ' program' + (s.prog > 1 ? 's' : '')) + (s.flt ? T('，' + s.flt + ' 次當掉被攔下', ', ' + s.flt + ' fault caught') : '') : '';
        case 'sys':   return s.sys ? T(n(s.sys) + ' 次（檔案 ' + n(s.sysf) + '、畫面 ' + n(s.syss) + '、鍵盤 ' + n(s.sysk) + '）',
                                      n(s.sys) + ' (file ' + n(s.sysf) + ', screen ' + n(s.syss) + ', keys ' + n(s.sysk) + ')') : '';
        case 'fs':    return (s.rd || s.wr) ? T('讀 ' + n(s.rd) + ' 磁區（' + kb(s.rd) + '）、寫 ' + n(s.wr), 'read ' + n(s.rd) + ' sectors (' + kb(s.rd) + '), wrote ' + n(s.wr)) : '';
        case 'mem':   return (s.pg || s.km) ? T('配 ' + n(s.pg) + ' 頁、還 ' + n(s.pf) + ' 頁、kmalloc ' + n(s.km) + ' 次', n(s.pg) + ' pages in, ' + n(s.pf) + ' out, ' + n(s.km) + ' kmalloc') : '';
        case 'drv':   return T('計時器中斷 ' + n(s.tmr) + ' 次', n(s.tmr) + ' timer IRQs');
        case 'hw':    return T('用時 ' + n(s.ms) + ' ms', n(s.ms) + ' ms');
        default:      return '';
        }
    }
    function kb(sectors) { const b = sectors * 512; return b >= 1024 ? (b / 1024).toFixed(b >= 10240 ? 0 : 1) + ' KB' : b + ' B'; }

    function render(animate) {
        const box = document.getElementById('ex-body');
        if (!box) return;
        box.textContent = '';
        if (!last) {
            const p = document.createElement('p');
            p.className = 'ex-empty';
            p.textContent = T('在 MYDOS 裡打一個指令（例如 DIR 或 HELLO），這裡會畫出它在作業系統裡經過哪幾層、各做了多少事。',
                              'Type a command in MYDOS (say DIR or HELLO) and this window shows which layers of the OS it went through and how much work each did.');
            box.append(p);
            return;
        }
        const s = last, inf = info(s), on = lit(s, inf);

        const head = document.createElement('div');
        head.className = 'ex-cmd';
        head.textContent = 'C:\\> ' + s.cmd;
        box.append(head);

        const stack = document.createElement('div');
        stack.className = 'ex-stack';
        let k = 0;
        for (const L of LAYERS) {
            const d = document.createElement('div');
            d.className = 'ex-layer ex-' + L.id;
            const name = document.createElement('b');
            name.textContent = T(L.zh, L.en);
            const sub = document.createElement('small');
            sub.textContent = L.sub;
            const b = document.createElement('span');
            b.className = 'ex-badge';
            b.textContent = on[L.id] ? badge(L.id, s) : '';
            d.append(name, sub, b);
            stack.append(d);
            if (on[L.id]) {
                const delay = (k++) * 110;
                if (animate) setTimeout(() => d.classList.add('on'), 30 + delay);
                else d.classList.add('on');
            }
        }
        box.append(stack);

        const p = document.createElement('p');
        p.className = 'ex-text';
        p.textContent = T(inf.zh, inf.en);
        box.append(p);
        if (s.prog && s.el !== 0 && inf.kind === 'program') {
            const e = document.createElement('p');
            e.className = 'ex-note';
            e.textContent = s.el < 0 ? T('程式被核心強制結束（結束碼 ' + s.el + '）。', 'The kernel ended the program (exit code ' + s.el + ').')
                                     : T('程式的結束碼是 ' + s.el + '（批次檔可以用 IF ERRORLEVEL 檢查）。', 'The program exited with code ' + s.el + ' (batch files can test it with IF ERRORLEVEL).');
            box.append(e);
        }

        const links = document.createElement('div');
        links.className = 'ex-links';
        const a1 = document.createElement('a');
        a1.href = REPO + inf.src; a1.target = '_blank'; a1.rel = 'noopener';
        a1.textContent = T('看原始碼：', 'Source: ') + inf.src;
        const a2 = document.createElement('a');
        a2.href = REPO + 'docs/' + (window.MYDOS_LANG && window.MYDOS_LANG() === 'en' ? 'en/' : '') + inf.tut;
        a2.target = '_blank'; a2.rel = 'noopener';
        a2.textContent = T('相關教學', 'Tutorial');
        links.append(a1, a2);
        box.append(links);

        if (inf.next && inf.next.length) {
            const nx = document.createElement('div');
            nx.className = 'ex-next';
            nx.append(T('接著試試：', 'Try next: '));
            for (const c of inf.next) {
                const kbd = document.createElement('kbd');
                kbd.dataset.cmd = c;
                kbd.textContent = c;
                nx.append(kbd, ' ');
            }
            box.append(nx);
        }
    }

    function show(data) {
        last = parse(data);
        render(true);
        const btn = document.querySelector('[data-task="explain"]');
        const win = document.getElementById('explain');
        if (btn && win && win.classList.contains('hidden')) {     // 視窗沒開：工作列按鈕閃一下提示
            btn.classList.remove('flash'); void btn.offsetWidth; btn.classList.add('flash');
        }
    }

    if (window.MYDOS_ON_LANG) window.MYDOS_ON_LANG(() => render(false));
    document.addEventListener('DOMContentLoaded', () => render(false));
    return { show, render };
})();
