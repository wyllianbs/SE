# Changelog

All notable changes are also published on the
[GitHub releases](https://github.com/wyllianbs/SE/releases) page.

## 1.0.4 — 2026-12-13

- **Go now also covers `.mod` files** (`go.mod`), in Settings ▸ Languages and by
  default: they open with Go highlighting and the language server (`gopls`
  gets them as `go.mod`). Run (F5) on `go.mod` runs the module (`go run .`), and
  `go.mod` is never passed to `go run` as a source when running a `.go` file.
  Saved settings that still list only `go` gain `mod` automatically.

## 1.0.3 — 2026-12-11

- **Clearing the terminal brings the prompt back.** The *Clear* button on the
  terminal title bar and *Clear Terminal and History* in its context menu used
  to leave an empty screen until you pressed Enter; now the shell prompt is
  redrawn right away (keeping anything already typed). When a program is
  running, the terminal is just cleared.

## 1.0.2 — 2026-12-05

- **Find/Replace messages are now a discreet overlay, like in Kate.** "Search
  wrapped" (with an arrow showing where the search restarted), "Not found" and
  "N replaced" appear in a small box at the bottom right of the editor and fade
  out after a moment, instead of a long text at the right end of the find bar.

## 1.0.1 — 2026-12-05

- **The live preview honors the port set in Settings ▸ Preview** (8080 by
  default). Before, when that port was taken by another program, it silently
  switched to a random port; now it says the port is in use. A new **Random
  port** option lets the system pick a free port each time, for those who
  prefer it.

## 1.0.0 — 2026-12-03

- **Ctrl+F no longer closes the find bar.** As in most editors, *Find*
  (Ctrl+F or the magnifier icon) now always opens the bar and puts the focus
  in the search field — taking the selected text, if any; pressing it again
  while the bar is open just refocuses the field instead of hiding the bar.
  Close it with **Esc** or its ✕ button. The help entry was updated.

### Security

- **Live preview server hardened.** It now rejects requests whose `Host`
  header is not its own address (blocking DNS-rebinding attacks from web pages
  open in the browser), never serves hidden files or folders (`.env`, `.git/`,
  `.ssh/`…), does not follow symlinks out of the site folder, and limits open
  connections, slow requests and file size.
- New **Settings ▸ Preview ▸ Access**: the folders the live preview may publish.
  When a page uses absolute paths (`/css/…`) the preview serves the folder that
  contains them — and the page's JavaScript can read everything in it. Empty
  (the default) keeps the previous behaviour, with no restriction; list folders
  (one per line, `~/` for home) to keep the site root inside them.
- **Run (F5) is hardened against crafted file names.** Placeholders are expanded
  in a single pass (a file named `a%b$(cmd).py` no longer runs `cmd`), sibling
  sources are passed as `./name` (a neighbour called `@x.c` or `-fplugin=….c`
  can no longer inject compiler options), and names with control characters
  (which would be typed into the shell as keys such as Ctrl+U) are refused.
- Compiled programs are now built in a **private per-user folder**
  (`~/.cache/slayer-editor/slayer-editor/out`, mode 0700) instead of the shared
  `/tmp/slayer_out`, where another user of the machine could replace the binary
  before it ran. The debugger uses the same folder.
- A language or debug server sending a huge `Content-Length` can no longer
  freeze the editor; oversized or garbage messages are discarded.
- The `SLAYER_DEBUG_*` screenshot hooks are a build option
  (`-DSLAYER_DEBUG_HOOKS`) and are left out of the Debian package, which is
  also built with full hardening (`hardening=+all`, immediate binding).

### Fixes

- Opening a FIFO, a device or a file over 512 MB is refused instead of freezing
  the editor; large (over 64 MB) or binary-looking files ask before opening.
- Formatting edits that arrive after you kept typing are discarded instead of
  scrambling the text; *Auto-Format on Save* saves unformatted if the language
  server does not answer within 3 s; inserts at the same position keep the
  server's order.
- Run no longer types the command into a program that ignores Ctrl+C (vim,
  less, a REPL) in the terminal: after a few tries it runs in a new tab.
- Live preview through an external server (e.g. `php -S`) no longer breaks
  with compressed responses or keep-alive connections.
- An unbalanced quote in the preview browser command no longer crashes the app.
- The UI scale (`QT_SCALE_FACTOR`) is no longer inherited by the terminal,
  programs run from the editor and language servers.
- *View Difference* compares in the file's own encoding.
- New File/Rename in the project tree refuse names that leave the folder and
  never overwrite an existing file.
- The debugger accepts a compiler or Python tool with arguments
  (e.g. `ccache gcc`, `python3 -X dev`).
- The help now describes the inline completion (Tab accepts, Esc dismisses).

### Performance

- Bracket matching no longer scans the whole document on every cursor move
  (it took over 2 s per move next to an unmatched `{` in a 10 MB file); the
  search is bounded and skipped for HTML tags in performance mode.
- Completion collects words around the cursor instead of copying and scanning
  the whole file on every key, and skips that in performance mode.
- Find in Project cancels the previous search; Quick Open filters after a short
  pause; the git branch in the status bar is cached; folding and diagnostics no
  longer walk every line on each edit; documents in performance mode are not
  sent to language servers, and nothing is copied when servers are off.
- **Performance mode is now *Automatic* by default** (it was *Off*): large
  files (over the line/size limits in Settings ▸ Editor, or with a line longer
  than 10,000 characters) open without highlighting and the other costly
  features, instead of freezing the editor for seconds. Settings already saved
  keep their value.
- Builds without a build type now default to `RelWithDebInfo` (optimized).
- The minimum Qt version is now correctly stated as 6.7.

## 0.8.0 — 2026-11-24

- New **LLVM IR** files (`.ll`, or a custom language whose tool is `lli`/`llc`)
  now start from a proper LLVM IR *Hello, World!* template instead of the C one.

## 0.7.9 — 2026-11-22

- **Find/Replace now says when the search wrapped around.** When *Find Next* (or
  *Previous*) passes the end of the document and continues from the top — the
  same for Replace — the find bar shows a highlighted “↻ Reached the end —
  continued from the top” (or “…the top — continued from the bottom”), so it is
  obvious the search looped instead of silently going on forever.
- **Tab scroll buttons** (shown when many files are open and the tabs overflow)
  are now larger and clearly visible, with bold left/right chevrons in the text
  colour instead of the tiny, nearly invisible default arrows.
- **HTML/XML and CSS highlighting no longer rely on a fixed list.** Any tag is
  now highlighted (e.g. `<dl>`, `<dt>`, `<dd>`, `<figure>`…), not just a built-in
  set, and likewise any attribute. In CSS, any property is highlighted, plus
  custom properties (`--var`) and hex colours — while text like `a == b` or
  `a < b` and CSS pseudo-classes (`:hover`) are left alone.

## 0.7.8 — 2026-11-16

- New **Main File (Run Target)** for C and C++ projects. With a folder open,
  right-click a tab or an entry in the project tree and tick **Main File (Run
  Target)** to mark the source that has `main()`; a star (★) flags it on the tab
  and in the tree. From then on **Run** (F5) compiles and runs the project from
  that file regardless of the active tab, so running a helper module (e.g.
  `readCPF.c`) builds the same program as running `main.c` instead of failing
  with “undefined reference to `main`”. The choice is a toggle (right-click
  again to clear) and is remembered per project. The main file, and the
  “compile the sibling sources together” behaviour, now also cover **Go** and
  **Java**: Run on any file builds the whole package/program (`go run *.go`;
  `javac` of every class, then `java` of the main class — a JDK is required).
- The **Go badge** now uses a filled gopher glyph, so it reads clearly in dark
  mode (the previous outline one was nearly invisible).
- **Run now follows the build system** by default. In a folder with a build
  system (Make, CMake, Cargo, Go, npm, Meson), **Run** (F5) on a C/C++ file
  builds the whole project instead of popping up the *“run the project or only
  this file?”* dialog, and **Run** on a `Makefile` runs it (`make` / `make run`)
  rather than reporting “no run command”. The old prompt is now opt-in:
  **Settings ▸ Terminal ▸ Ask whether to run the project or only the file**
  (off by default). **Run Project** stays on F4.

## 0.7.7 — 2026-11-14

- **Format Document / Format Selection** for C and C++ now honours the editor's
  indentation width and mode (Settings ▸ Editor). clangd formats through
  clang-format and ignores the LSP tab-size, falling back to the LLVM style
  (2 spaces); the editor now runs `clang-format` directly with a style built from
  the configured width and tabs/spaces. A project `.clang-format` still takes
  precedence, and if `clang-format` is not installed it falls back to the server.

## 0.7.6 — 2026-11-10

- Python can now run a **secondary language server** alongside the main one
  (Settings ▸ Languages ▸ Python ▸ Secondary language server). The suggested
  pairing is **Pyright** as the main server (types, hover, completion) and
  **pylsp** as the secondary (lint and formatting, which Pyright does not do).
  Diagnostics and completions from both servers are merged; hover, go-to-
  definition and formatting use the main server and fall back to the secondary
  when it does not provide them. The status bar shows both (e.g. `pyright + pylsp`).
- The **Settings (JSON)** box now shows a real example for the selected server
  (gopls, pylsp, Pyright, Ruff, rust-analyzer, and others) instead of a single
  fixed sample, so each language suggests the options that actually apply to it.

## 0.7.5 — 2026-11-08

- New **View ▸ Inlay Hints** toggle (off by default): shows the language
  server's inline type and parameter-name hints (for example, gopls with
  `ui.inlayhint.hints` enabled shows `x int := …` and `fn(name: value)`). The
  hints are drawn in reserved inline space, so they never overlap the code and
  never change the file's text.
- The inlay-hint interface and the recent LSP options (Settings JSON, document
  formatting, auto-format on save) are now fully translated to Portuguese
  (pt_BR), and the Help page documents them.

## 0.7.4 — 2026-11-08

- Each language server can now take a **Settings (JSON)** configuration
  (Settings ▸ Languages ▸ Language server). Paste the server's own options in the
  editor-agnostic JSON form — for Go, for example, a `{"gopls": {…}}` object that
  turns on `gofumpt`, `staticcheck`, inlay hints and the analyses — and the editor
  passes them to the server (via `workspace/configuration` and
  `workspace/didChangeConfiguration`), so its features light up. The box reports
  whether the JSON is valid and stays editable even with the server turned off.
- **Format Document** and **Format Selection** (LSP) were added to the **Edit**
  menu and to the editor's right-click menu, with shortcuts `Shift+Alt+F` and
  `Ctrl+K, Ctrl+F`. They use the language server's formatter (for example
  `gofumpt`/`gofmt` through gopls).
- New **View ▸ Auto-Format on Save** toggle (off by default): formats the
  document with the language server before each save.

- Custom languages can now be marked **Compiled** (Settings ▸ Languages). Instead
  of just running `tool flags file`, the editor builds the file to
  `/tmp/slayer_out` and runs the resulting binary — like the built-in C/C++/Rust.
  Handy for compilers such as `clang`, `g++`, `rustc` or `clang` on LLVM IR.
- Every language now has an editable **Language name** (Settings ▸ Languages) —
  not just custom ones. Rename a built-in language to whatever you like (for
  example “LLVM” instead of `clang`); the name shows in the list, the status bar
  and the New File dialog. Leaving it at the catalog name keeps the default.
- All compiled languages (built-in C/C++/Rust and custom ones marked
  **Compiled**) gained a **Run after building** toggle, on by default. Turn it
  off to only build the binary without running it.
- Every language now has a customizable **Badge** (Settings ▸ Languages). Pick
  a ready-made badge from a built-in library of 60+ language logos — including
  ones outside the editor's own list such as LLVM, Zig, Kotlin, Swift, Dart,
  Elixir, Scala, TypeScript and more — or choose an image file of your own
  (PNG, SVG…). The badge shows in the language list, the file tabs, the status
  bar and the New File dialog; leaving it on **Default** follows the language.
  The ready-made list is sorted alphabetically.
- The language list in **Settings ▸ Languages** is now sorted alphabetically
  (built-in and custom languages together); a language added with **Add
  Language…** drops into its alphabetical place instead of at the bottom.

## 0.7.1 — 2026-11-05

- The “go to line” bar's up/down buttons now use chevrons (like Kate), matching
  the folding and other arrows in the editor, instead of filled arrow glyphs.

## 0.7.0 — 2026-11-05

- The terminal also comes up with a shell prompt ready when it is restored
  visible at startup (its state from the last session), not only on the toolbar
  toggle. Previously a terminal that was open when the app last closed could
  reopen empty until the first Run/Build started a shell.

## 0.6.9 — 2026-11-04

- The status bar is more interactive, as in Kate: clicking the cursor position
  (**line:column**) toggles the “go to line” bar (click to show, click again to
  hide), and clicking the **INSERT/OVERWRITE** indicator toggles the
  insert/overwrite mode (same as the Insert key).
- The editor font is now chosen like Kate: **Settings ▸ Editor** shows the
  current font as e.g. “Hack 11” with an edit button that opens the system font
  picker (family, style, size and a live sample; monospaced fonts), instead of a
  family dropdown plus a separate size box.
- The text-encoding menu (status bar) is now organized by region, like Kate —
  Unicode, Western European, Central European, Cyrillic, Greek, Arabic, Hebrew,
  Japanese, Korean, Chinese, Thai, … — instead of one long flat list. Only the
  encodings this build's Qt actually supports are shown, and UTF-8 stays at the
  top for quick access.
- Opening the terminal (the toolbar toggle, or `Ctrl+``) now always leaves a
  shell prompt ready to type, even before anything has been compiled or run.
  Previously the panel could open empty until the first Run/Build started a
  shell.
- Indentation now follows the Kate model, with three separate settings (in
  **Settings ▸ Editor** and on the status-bar button for the current file):
  **Tab width** (the visual width of a tab character), **Indentation width**
  (how far one level indents) and **Indentation mode** — **Spaces** (soft tabs),
  **Tabulators** (tab characters) or **Tabulators & Spaces** (tabs for whole tab
  stops, spaces for the rest). All default to 4 and Spaces, so existing files
  behave as before. The status bar shows e.g. “Soft Tabs: 4” (or “4 (8)” when
  the two widths differ). This replaces the old single tab-width plus
  “insert spaces” checkbox.

## 0.6.8 — 2026-11-04

- The language indicator in the bottom-right status bar is now a read-only label
  showing the active file's language, instead of a dropdown that let you pick a
  language from a list. A file's language follows its extension; to change it,
  use **Save As**.

## 0.6.7 — 2026-10-31

- **Open File** now opens its dialog in the folder of the current tab's file,
  instead of the folder of the last file that was opened. Untitled tabs (no file
  on disk) still fall back to the last-used folder.

## 0.6.6 — 2026-10-30

- Undo/redo no longer breaks when the wrapped-line hanging indent (wrap indent)
  is on. Reapplying that indent after an <kbd>Ctrl+Z</kbd> used to clear the
  redo history — the editor could get stuck partway through the history, unable
  to redo — because the margin reflow counted as a new edit. The reflow is now
  skipped while a redo is pending, so the full undo/redo history survives
  editing, saving (auto or manual) and turning word wrap on or off.

## 0.6.5 — 2026-10-27

- The terminal panel docked at the top or bottom can now be resized as far as
  when docked left or right. The welcome screen no longer forces a large minimum
  height on the editor area, so dragging the terminal's splitter lets it grow to
  most of the window (and shrink back) in every dock position.

## 0.6.4 — 2026-10-26

- Resizing the window no longer loses the cursor line. With word wrap on,
  reshaping the window reflows the text; the editor now keeps the cursor line
  in view afterwards (as Kate does) when it was visible before the resize,
  instead of scrolling away from it.

## 0.6.3 — 2026-10-24

- The in-app help (**Running code**, <kbd>F1</kbd>) now warns that, for C and
  C++, every sibling source file in the folder without its own `main()` is
  compiled together, and recommends keeping one program per folder — or opening
  the folder as a project — to avoid linking unrelated modules (which could
  cause “multiple definition” or compile errors).

## 0.6.2 — 2026-10-24

- Running a **C or C++** file now compiles the sibling source files in the same
  folder that do not define their own `main()`, so a program split across
  several files (a module plus its `.h` header, as in `main.c` + `calc.c`)
  links without a Makefile. Other programs in the folder (each with its own
  `main()`) are left out, so a folder of independent exercises still runs one
  at a time. Interpreted languages (Python, JavaScript, Ruby, Perl…) and Rust
  already resolve their sibling modules from the entry file's folder.
- Language servers now provide **Go to Definition** (Edit ▸ Go to Definition,
  `F12`, or Ctrl+click on a symbol) and **documentation on hover** (point at a
  symbol to see its signature/docs), in addition to the completion and
  diagnostics already offered. Both work for any language with a server
  installed (clangd, pylsp/Pyright, rust-analyzer, gopls, …).
- The debugger now supports **Rust**. `Ctrl+F5` on a `.rs` file compiles it
  with debug symbols and debugs it through `rust-gdb` (the gdb wrapper that
  loads the standard library's pretty-printers), falling back to plain `gdb`
  when `rust-gdb` is not installed. Breakpoints, stepping, the call stack and
  variable inspection work as they do for C/C++.

## 0.6.1 — 2026-10-24

- Highlights are now more visible and theme-customizable. Matching
  brackets/tags and selection occurrences are drawn with a stronger fill
  plus a crisp outline (VS Code style), so they stand out on any theme.
  The theme editor (Settings ▸ Appearance) gained a **Highlights** group
  with **Matching bracket/tag** and **Selection occurrences** colors, each
  with an adjustable opacity (alpha) in the color picker; **Selection**
  stays editable as before.

## 0.6.0 — 2026-10-22

- Code-quality fixes from a source audit (no behaviour change): renamed the
  `Language::requires` member (a C++20 keyword) to `requiredTools`, fixed a
  `-Wrange-loop-construct` warning in the Ruby indentation check and a
  `-Wreorder` warning in the `MainWindow` constructor.
- Packaging: the AppStream metainfo now lists the 0.5.x releases (it had
  stopped at 0.4.5), so software centers show the current version.
- Minor cleanups from a cppcheck pass (no behaviour change): several value
  getters now return by `const &` and two callback parameters take their
  list by `const &`, and `DapClient::start()` defensively disposes of any
  previous process before creating a new one.

## 0.5.12 — 2026-10-22

- Find: the Find action (magnifier icon / Ctrl+F) now toggles the search
  bar — triggering it again while the bar is open closes it, instead of
  only the bar's own close button doing so. The help entry documents this.
- Translations: completed the Brazilian Portuguese translation — the
  terminal, live-preview and find help topics, the shortcut table and the
  Edit menu (Cut/Copy/Paste/Select All) that were still falling back to
  English are now translated (`lupdate`, no `unfinished` entries left).

## 0.5.11 — 2026-10-22

- Minimap: dragging now matches VS Code/VSCodium. The visible-region
  indicator (slider) follows the cursor 1:1 during a drag (relative
  movement) instead of the previous absolute mapping, and clicking the
  minimap body snaps the slider's center to the cursor before dragging.
  The painted indicator and the drag math share a single geometry model,
  so the slider always stays under the pointer.

## 0.5.4 — 2026-10-19

## 0.5.8 — 2026-10-22

- Edit menu: Cut (Ctrl+X), Copy (Ctrl+C), Paste (Ctrl+V) and Select All
  (Ctrl+A) actions with icons (nf-cod-screen_cut, nf-cod-copy, nf-fa-paste,
  nf-md-select_all).

## 0.5.7 — 2026-10-22

- Edit menu: Cut (Ctrl+X), Copy (Ctrl+C), Paste (Ctrl+V) and Select All
  (Ctrl+A) actions with icons.
- Language servers (LSP) are now disabled by default; enable them in
  Settings ▸ Editor ▸ Language servers (LSP) or per-language in
  Settings ▸ Languages.
- Live preview now uses Server-Sent Events instead of polling: the browser
  keeps one persistent connection and reloads only when the editor sends a
  change, eliminating the constant stream of `/__slayer_live__` requests.
- Live preview debounce delay is now configurable in Settings ▸ Preview
  (default 500 ms, matching the VS Code Live Preview extension behaviour);
  the "Every N seconds" default interval changed from 2 s to 3 s.

## 0.5.2 — 2026-10-18

- Fix HTML syntax highlighting: tag names (`a`, `b`, `p`, …) are now colored
  only when they appear inside a tag (`<a href=…>`, `</p>`), not when used as
  plain words in text content. Attribute names are colored only when followed
  by `=`. The same context-aware rule applies to XML.
- Fix auto-save clearing undo/redo history: the document's modified state is
  now tracked without calling `QTextDocument::setModified(false)` (which
  cleared the undo stack on every auto-save).
- Fix Tab inserting wrong number of spaces when the line contains tab
  characters: column is now computed visually (each tab counts as the
  configured tab width), so the cursor always jumps to the next tab stop.
- Auto-dedent closing delimiters (`}`, `]`, `)`) when typed at the start of
  an otherwise-blank line: the line is unindented by one step automatically,
  matching the behaviour of Kate and VS Code.
- Data-driven indentation rules (VSCode-style `increaseIndentPattern` /
  `decreaseIndentPattern`) for C, C++, Java, JavaScript, TypeScript, Go,
  Rust, Python, Ruby, Lua, Shell, HTML, CSS, JSON, YAML, PHP, Pascal,
  Fortran, Haskell and CMake: auto-indent and auto-dedent now follow the
  same language-aware patterns used by VSCodium.

## 0.5.0 — 2026-10-18

- Project mode: File ▸ Open Folder… (Ctrl+Shift+O) opens a folder as a project,
  with a file tree panel (new file/folder, rename, move to trash, copy path),
  Open Recent Project and Close Folder. Each project keeps its own open tabs.
- Quick Open (Ctrl+P): find a project file by name with fuzzy matching.
- Find in Project (Ctrl+Shift+F): results grouped by file, with match case,
  whole word and regular expression options.
- Language servers use the open folder as their root.
- Build Project (Ctrl+Shift+B) and Run Project (F4), detected from the project
  root (CMake, Make, Cargo, Go, npm, Meson, Python) or set in Run ▸ Configure
  Project Commands…; F5 on a C/C++ file of such a project offers to run the
  whole project. New terminals open in the project folder.
- Syntax highlighting for CMake (CMakeLists.txt, *.cmake) and Makefiles; tab and
  language icons for CMake, Makefile, Markdown, JSON, HTML, CSS, XML, TOML and SQL.
- Performance mode (Settings ▸ Editor ▸ Performance; off by default): turns
  off syntax highlighting, folding, the minimap, indent guides and occurrence
  highlighting for large files — automatically when a file is opened with more
  than 50,000 lines, more than 5 MB or a line longer than 10,000 characters
  (all configurable), or always. Opening large files gets 2–4× faster and
  switching themes becomes instant; a "Performance" label shows in the status bar.
- Terminal right-click menu, like Konsole: open/copy link, select all, find,
  clear, save output, zoom, open the file manager here, rename tab and monitor
  for activity/silence; Configure sets the color scheme (Konsole schemes or the
  theme), cursor shape, history size and scrollbar, also in Settings ▸ Terminal.
- A folder given on the command line (or dropped on the window) opens as a project.
- Files with Windows line endings (CRLF) keep them when saved, instead of being
  converted to LF.
- Fixes:
  - Crash when stopping the debugger right after starting it.
  - Auto-save no longer overwrites a file that another program changed (git pull,
    another editor); the "modified by another program" bar asks first.
  - Auto-save failures show a status bar message instead of a dialog after every
    pause in typing.
  - The HTML preview server refused paths outside the site root only partly:
    sibling folders with the same name prefix were reachable.
  - Reopening the app with a folder open no longer erases the list of loose tabs.
  - Restarting a C/C++ debug session while compiling no longer aborts the new one.
  - Find in Project no longer hangs on FIFOs and other special files.
- bench_editor: a benchmark tool (not part of ctest) to time the editor with large files.
- Settings ▸ Editor ▸ Project: hidden files and folders (.gitignore-style
  patterns); Quick Open and Find in Project also honor the project's .gitignore.

## 0.4.6 — 2026-10-17

- Much faster theme switching and file opening on large files (no more
  multi-second freeze).
- View ▸ Dark Mode (Ctrl+Shift+D) switches the theme to its light/dark variant.
- Focus on run (View menu and Settings ▸ Terminal): terminal only when the
  program waits for input (default), always the terminal, or the editor.
- Selecting text highlights its other occurrences.
- Debugging uses the same terminal tab as Run; the step buttons and the
  debugger panel appear only during a session.
- Breakpoints only for languages the debugger supports (Python, C, C++).
- The terminal button is a plain show/hide toggle.
- Preview: cross-origin isolation (COOP/COEP) on by default.
- The automatic interface language follows LANGUAGE/LC_MESSAGES/LANG;
  complete pt_BR translation.
- Removed the leftover Flatpak support: the editor is distributed as a Debian
  package.

## 0.4.5 — 2026-10-16

- Find bar: persistent search history and Kate-style navigation arrows.
- Go to Line: inline bar at the bottom (jumps live as you type) instead of a
  modal dialog.
- Each open file's cursor position is remembered between sessions.
- Indentation of wrapped lines is now an optional setting (Settings ▸ Editor).
- Fixed a crash that could close the editor while searching in a word-wrapped
  document.

## 0.4.4 — 2026-10-15

- Syntax highlighting for HTML, CSS, JSON, XML, Markdown and other markup/config
  formats.
- Live HTML preview with automatic reload (built-in server or an external one
  such as PHP), with optional cross-origin isolation for in-browser WASM apps.
- Code minimap (configurable width), VS Code-style indentation guides and
  indentation of wrapped lines.
- Auto-close of HTML/XML tags, Ctrl+/ comment toggle for markup, an Open Recent
  menu and optional auto-save.

For earlier versions (0.1.0–0.4.3), see the
[GitHub releases](https://github.com/wyllianbs/SE/releases).

## Known issues

- **Indentation of wrapped lines on native Wayland.** The option
  "Indent wrapped lines" (Settings ▸ Editor, off by default) can crash the
  editor on some native Wayland sessions: Qt's text layout
  (`QTextDocumentLayout`) segfaults while drawing a block that carries the
  hanging indent. It is a Qt platform bug, not reproducible under X11/XWayland.
  Leave the option off on Wayland, or run the editor under XWayland
  (`QT_QPA_PLATFORM=xcb slayer-editor`) if you want it.
