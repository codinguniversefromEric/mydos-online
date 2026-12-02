# MYDOS Tutorial: The Online Guestbook

[中文](../guestbook-setup.md) | **English**

## Goal and result

Let everyone who opens the MYDOS web version type `SIGN` at `C:\>` to leave their name and a line of text that the next visitor can read.

```text
C:\>SIGN
Leave a message in the MYDOS guestbook. Everyone visiting the web
version can read it, so please be nice. Do not post personal info
(phone, address, e-mail). Rude or spam messages get deleted.
(Ctrl+C to cancel)

Your name: Ada
Message:   Booted it on my laptop. Nice work!

Thanks, Ada! Saved to C:\GUEST\BOOK.TXT.
On the web version it is also sent to the online guestbook.

C:\>GUESTBOOK
MYDOS GUESTBOOK - type SIGN to leave a message
==============================================
2026-11-26 17:56  Ada
  Booted it on my laptop. Nice work!
```

There's also a Guestbook window on the desktop, which can show Chinese and other non-ASCII text properly.

## How it works

GitHub Pages can only host static files and can't store what visitors write, so messages live in [Supabase](https://supabase.com) (a free hosted PostgreSQL database).

```text
           read                                       write
 Supabase ──────▶ web page (guestbook.js)     MYDOS's SIGN command
              │                                  │
              ▼                                  ▼ serial port sends ESC ] 7777 ; SIGN ; name ; message BEL
   before boot, messages are written into    the page intercepts this OSC sequence
   the reserved C:\GUEST\BOOK.TXT in disk.img     │
              │                                  ▼
              ▼                           POST to Supabase
   MYDOS reads it with GUESTBOOK / TYPE
```

### Why it's "isolated"

Every visitor's drive C: exists only in their own tab, so whatever they change or delete there can't affect anyone else. The only thing that reaches other people is a message sent through `SIGN` that passes the database's checks.

### Writing: OSC escape sequences

MYDOS and the page share only a serial line, so they need an "invisible message" to talk. Terminals support a kind of escape sequence called **OSC** (Operating System Command), formatted as `ESC ] number ; content BEL`, originally meant for things like setting the window title. A terminal simply ignores numbers it doesn't recognize, so nothing shows up on screen.

MYDOS's `SIGN` sends `ESC ] 7777 ; SIGN ; name ; message BEL`, and the page intercepts it with xterm.js's `registerOscHandler(7777, …)`. Under `make run` in WSL, the terminal just ignores the sequence and the message only goes into the local `BOOK.TXT`.

### Reading: patching the disk image in place

The page doesn't need to understand FAT16. The Makefile puts a 32 KB `C:\GUEST\BOOK.TXT` on the disk: two header lines, then filled with `^Z` (0x1A, DOS's end-of-file marker). In a freshly built image, those 32 KB are contiguous on disk.

Before boot, the page searches the image for the header string, writes the online messages in place, and keeps filling the rest with `^Z`, so the file size doesn't change. `TYPE` stops at `^Z`, so only the messages are shown.

## Security design

Messages are written by strangers, so assume the worst everywhere:

| Threat | Defense |
| --- | --- |
| Messages carrying ANSI escapes (clearing the screen, recoloring, forging OSC) | Only printable ASCII goes into `BOOK.TXT`; everything else becomes `?` |
| Messages carrying HTML/JavaScript | The page window uses `textContent`, never parsed as HTML |
| Altering or deleting other people's messages | Row Level Security allows only select and insert; update and delete permissions are revoked |
| Forging the timestamp | Column privileges: visitors can only fill `name` and `message`; the database sets `created_at` |
| Overlong, empty or control-character messages | Table check constraints (name 1–20 characters, message 1–200) |
| Flooding | A trigger allows at most 20 messages per minute for the whole guestbook; the page also limits one message per 30 seconds |

I tested all these rules on PostgreSQL as the `anon` role, including simulating Supabase's "grant everything to anon by default" behavior.

The Supabase key in the page is public by design; every visitor's browser can see it. Security comes from the database rules above, not from hiding the key.

**What you still need to do:** it's a public guestbook, so someone will eventually write junk. Delete unwanted messages in Supabase under **Table Editor → guestbook**. Both `SIGN` and the page's Guestbook window remind visitors not to post personal information; if someone wants their own message removed, have them tell you on GitHub Issues and delete it from the dashboard.

## Setup (about 5 minutes)

### 1. Create a Supabase project

1. Go to https://supabase.com and sign in with your GitHub account.
2. **New project**: any name (say `mydos`); click Generate for the database password and keep it somewhere safe; pick a Region close to your visitors, such as **Northeast Asia (Tokyo)** or **Southeast Asia (Singapore)**.
3. Wait a minute or two for it to be ready.

### 2. Create the table and rules

1. In the left menu, **SQL Editor** → **New query**.
2. Paste the whole of `docs/sql/guestbook.sql` from the repo and click **Run**; it should say `Success. No rows returned`.

### 3. Put the connection details into the site

1. In the left menu, **Project Settings**:
   - **Data API** (or **API**) page: copy the **Project URL**, e.g. `https://abcdefghijklmnop.supabase.co`.
   - **API Keys** page: copy the **Publishable key** (starts with `sb_publishable_`). Older projects may only have an **anon public** key (starts with `eyJ`), which works too.
2. Open `web/guestbook-config.js` in the repo and fill them in:

```js
window.MYDOS_GUESTBOOK = {
    url: 'https://abcdefghijklmnop.supabase.co',
    anonKey: 'sb_publishable_xxxxxxxxxxxxxxxx',
};
```

**Never** use the secret key (starts with `sb_secret_`) or the service_role key; those are admin keys.

3. Commit, push, and wait for GitHub Actions to deploy.

### 4. Test

Open the site and leave a message with `SIGN` in MYDOS. The status bar should show `Guestbook: thanks, …! Your message is online.`. After reloading, `GUESTBOOK` shows it.

**Common problems:**

| Symptom | Cause |
| --- | --- |
| Guestbook window says it isn't set up | `guestbook-config.js` not filled in, or not deployed yet |
| `could not send (HTTP 401)` | Wrong key, or the secret key was pasted |
| `could not send (HTTP 404)` | The table doesn't exist: the SQL hasn't been run; if it has, run `notify pgrst, 'reload schema';` in the SQL Editor and make sure the Data API's Exposed schemas include `public` |
| `could not send (HTTP 400)` | Message too long or has disallowed characters |
| Messages send, but don't show after a reload | Read (select) permission isn't set; run the SQL again |
| Chinese shows as `?` in MYDOS | Expected: the MYDOS font is ASCII-only; read Chinese in the desktop Guestbook window |

### 5. High scores (optional, same project)

SNAKE, BLOCKS, 2048 and CODEWORD ask for a name at the end and send the score to an online board. To turn it on, paste `docs/sql/scores.sql` into the **SQL Editor** as well and click **Run**; the URL and key stay the same. See `highscores-tutorial.md` for how it works.

## Exercises

- [ ] Page `GUESTBOOK`: stop every 20 lines and continue on a key press
- [ ] Let the page send the result back to MYDOS (say, one more line over the serial port), so `SIGN` can show "online" or "failed"
- [ ] Add a `hidden` column in Supabase so messages you mark are no longer shown (without really deleting them)
- [ ] Advanced: make a 16×16 Chinese font so MYDOS itself can display Chinese messages
