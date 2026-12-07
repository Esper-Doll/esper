# The Hearth

The Hearth is a small server on the owner's own PC at home. The phone companion uses it, when one is paired, for three things:

1. **PDFs** from Zotero desktop on that PC. Zotero's free account syncs the library; the files stay at home, so there is no storage bill. Files that Zotero keeps as links on the computer can be read too.
2. **The Obsidian vault.** The companion writes its `ESPER/` folder (see `vault.js`) into the vault on the PC.
3. **The owner's own language model** (Ollama or LM Studio), asked a few set questions.

The phone's half is in `hearth.js` and is done. This file is the contract the PC's half has to meet. That half is not written yet.

## Reaching it

- The PC and the phone are on the owner's **Tailscale** network. Nothing is opened to the internet: no port forwarding, no public tunnel.
- The Hearth listens **only on the Tailscale interface**, over **HTTPS**, using the certificate `tailscale serve` (or `tailscale cert`) gives the machine's `*.ts.net` name.
  - The companion is served from GitHub Pages over https, and may only call https addresses.
  - `http://localhost` is accepted for trying it out on the PC itself.
- **Pairing.** The Hearth makes a long random secret (32 bytes or more, shown once on the PC). The owner types it into the phone, in KEEP › The Hearth.
  - Every request carries it: `Authorization: Bearer <secret>`.
  - It is compared in constant time.
  - A wrong secret gets 401 and a short delay.
- **CORS.** Allow only the companion's origin: `https://esper-doll.github.io` and, for development, `http://localhost:8791`. Allow the methods GET, PUT and POST, and the headers `Authorization` and `Content-Type`. Answer preflights. No credentials (cookies are never used).

## What it may touch

| Job | Reads | Writes |
|---|---|---|
| pdf | Zotero's `storage/` folder, and linked files that Zotero's own records point to, only if they end in `.pdf` | nothing |
| vault | nothing | only `<vault>/ESPER/`, replaced whole each time |
| llm | nothing (the PDF's text when asked for a gist of a paper Zotero holds) | nothing |

It runs as the owner's normal user, never as an administrator. It runs no commands, serves no other files, and has no plugins.

## The calls

All replies are JSON unless they are a PDF. Errors are `{"error": "short reason"}` with a 4xx or 5xx status.

### `GET /hearth`

Who it is:

```json
{"hearth": 1, "name": "the study PC", "version": "1.0.0", "can": ["pdf", "vault", "llm"], "model": "llama3.1:8b"}
```

`can` lists only what is set up.

### `GET /pdf/{attachmentKey}`

- The key is 8 characters, A–Z and 0–9.
- Reply: `application/pdf` bytes.
- Look the key up in `zotero.sqlite` (opened read-only), or through Zotero 7's local API (`http://localhost:23119/api/`, read-only), to find its file: `storage/{key}/{file}` for stored files, or the path Zotero records for linked ones.
- 404 if it is not a PDF Zotero knows.

### `PUT /vault`

```json
{"files": [{"path": "ESPER/Papers/lovelace2021worship.md", "text": "…"}, {"path": "ESPER/Figures/m1x.jpg", "base64": "…"}]}
```

- Every path must start with `ESPER/` and contain no `..`, `.` or empty segments, and no drive letters or backslashes. Refuse the whole request otherwise.
- Write it all to a temporary folder, then swap it for `ESPER/`. A half-written vault is never left behind.
- Cap the request at about 50 MB.
- Reply: `{"written": n}`.

### `POST /llm/{job}`

The model is given the input as data, wrapped in a fixed prompt. It is never given tools, files, or the ability to fetch anything. Its answer is checked against the shape below before it is returned; anything else becomes `{"error": "…"}`. The phone checks it again (`faintFrom`).

**`faint`**: lines the owner might draw between threads and papers.

Input (built by `faintInput`):

```json
{"threads": [{"id": "t:ritual", "name": "ritual", "highlights": [{"quote": "…", "note": "…"}]}],
 "papers": [{"id": "p:ATTKEY", "title": "…", "author": "…", "year": "…", "highlights": [{"quote": "…", "note": "…"}]}],
 "existing": [["p:ATTKEY", "t:ritual"]]}
```

Reply: `{"lines": [{"a": "p:…", "b": "t:…", "why": "one short sentence"}]}`. At most 12 lines, none among `existing`.

**`gist`**: what a paper argues, in a few sentences.

Input:

```json
{"title": "…", "author": "…", "year": "…", "att": "ATTKEY or empty", "text": "the text, if the PC has no copy", "highlights": ["…"]}
```

Reply: `{"gist": "three to five sentences"}`.

- With `"glass": true` the paper is **under glass**: the owner asked for help with it, but it must never become the minds' material. The Hearth answers, then keeps nothing: no log of the text or the reply, nothing in any notebook, nothing the night can read.

- With `att`, the Hearth reads the PDF's text itself (first ~12,000 words).
- With no `att`, the phone sends the text.

Later questions (Catechism questions written from a highlight, thread names suggested for a new highlight) are added here first, then to `JOBS` in `hearth.js`.

## Why it is shaped this way

- **The private network** keeps strangers from ever reaching it.
- **The secret** keeps other devices on that network from reaching it.
- **The narrow reads and writes** mean a mistake in the Hearth exposes the library and the vault folder, not the PC.
- **The model**, with no tools, can only say something odd. Text hidden in a PDF cannot make anything happen.
- If the phone is lost: remove it from Tailscale, and make a new secret on the PC.
