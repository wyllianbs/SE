#include "HelpDialog.h"
#include "Icons.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {

/** Minúsculas e sem acentos, para a busca casar "codificacao" com "codificação". */
QString normalize(const QString &text)
{
    QString out;
    for (QChar c : text.normalized(QString::NormalizationForm_D)) {
        if (c.category() != QChar::Mark_NonSpacing)
            out += c.toLower();
    }
    return out;
}

QString plain(const QString &html)
{
    QString s = html;
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    return s.replace(tags, QStringLiteral(" "));
}

QString keys(const QString &k)
{
    return QStringLiteral("<code>%1</code>").arg(k.toHtmlEscaped());
}

/** Preenche %1, %2… da tabela de atalhos (QString::arg aceita até 9 por chamada). */
QString shortcutTable(QString html, const QStringList &keyList)
{
    for (const QString &k : keyList)
        html = html.arg(keys(k));
    return html;
}

} // namespace

QList<HelpTopic> HelpDialog::topics()
{
    return {
        {tr("Getting started"), tr("start begin welcome overview new open file tab"),
         tr("<p>Slayer Editor is a code editor with an embedded terminal. Create a file with %1, open one with %2 "
            "(the dialog opens in the folder of the current tab's file) or drop file names on the command line: "
            "<code>slayer-editor main.c</code>. A folder "
            "(<code>slayer-editor project/</code>, or dropped on the window) opens as a project.</p>"
            "<p>Closing the last tab shows the welcome screen. Open files, window layout and terminal position are "
            "restored on the next start.</p>")
             .arg(keys("Ctrl+N"), keys("Ctrl+O"))},
        {tr("Saving files"), tr("save save as save all write disk modified unsaved"),
         tr("<p>%1 saves, %2 saves under a new name and %3 saves every modified document (untitled ones ask for a "
            "name). A ● in the tab marks unsaved changes; closing asks before discarding them.</p>")
             .arg(keys("Ctrl+S"), keys("Ctrl+Shift+S"), keys("Ctrl+L"))},
        {tr("Running code"), tr("run execute compile build f5 gcc g++ go java javac python flags tool multiple files modules header linker main file master run target entry point"),
         tr("<p>%1 saves the file and runs it in the terminal. C, C++ and Rust are compiled into a "
            "private folder (<code>~/.cache/slayer-editor/slayer-editor/out</code>) and then executed; interpreted languages run directly.</p>"
            "<p>For C, C++, Go and Java, the sibling source files in the same folder that do not have their own "
            "<code>main()</code> are compiled together, so a program split across files (e.g. a module and its "
            "<code>.h</code> header, a Go package, or several Java classes) builds and runs without a Makefile. "
            "Other programs in the folder (each with its own <code>main()</code>) are left out. Because every "
            "other source file without a <code>main()</code> is pulled in, keep one program per folder — or open "
            "the folder as a project (see <b>Projects</b>) — so unrelated modules are not linked in (which could "
            "cause “multiple definition” or compile errors).</p>"
            "<p>With a folder open, you can pick the <b>main file</b> (the one with <code>main()</code>): "
            "right-click its tab or its entry in the project tree and tick <b>Main File (Run Target)</b>. "
            "A star (★) marks it in both places, and from then on %1 compiles and runs the project from that file "
            "no matter which tab is active — so running from a helper module (e.g. <code>readCPF.c</code>) builds "
            "the same program as running from <code>main.c</code>, instead of failing with "
            "“undefined reference to <code>main</code>” (or, in Go, “function main is undeclared”). Right-click "
            "and untick it to clear the choice; it is remembered per project. C, C++, Go and Java files can be "
            "the main file (Java needs a JDK, with <code>javac</code>).</p>"
            "<p>%2 runs and stays in the interpreter (Python, JavaScript, shell). In an open folder, %3 builds "
            "and runs the whole project (see <b>Projects</b>).</p>"
            "<p>Change the tool, flags, extensions, the <b>Language name</b> shown in the list and its <b>Badge</b> "
            "for each language in <b>Settings → Languages</b> — every language can be renamed (for example “LLVM” "
            "instead of the tool) and given a badge from the built-in library (Zig, Kotlin, Swift and many more) or "
            "an image file of your own; the default badge follows the language. Add your own language (Ruby, Lua, "
            "Perl…) with <b>Add Language…</b> and tick <b>Compiled</b> to build it in that private folder "
            "(like C/C++) instead of just passing the file to the tool. For any compiled language, <b>Run after "
            "building</b> (on by default) chooses whether %1 also runs the binary or only builds it.</p>")
             .arg(keys("F5"), keys("Alt+F5"), keys("F4"))},
        {tr("Terminal"), tr("terminal shell bash console dock position left right top bottom float exit interrupt sigint ctrl+c"),
         tr("<p>%1 shows or hides the terminal and moves the focus to it; %2 opens a new terminal tab. The ▥ "
            "button on its title bar moves it to the left, top, right or bottom; you can also drag it by the title "
            "or detach it as a window. %3 / %4 copy and paste in the terminal, and %5 finds text in it (outside the terminal it is Find in Project).</p>"
            "<p>%6 interrupts the running process (sends SIGINT, like a standard terminal). "
            "Right-click the terminal for copy and paste, select all, find, clear, save the output, zoom, open "
            "the file manager there, rename the tab and monitor activity or silence; <b>Configure</b> sets the "
            "color scheme, cursor shape, history and scrollbar (also in <b>Settings → Terminal</b>).</p>"
            "<p>Typing <code>exit</code> starts a new shell. With a folder open, new terminals start in it. "
            "Font, size, shell and cursor are in <b>Settings → Terminal</b>.</p>")
             .arg(keys("Ctrl+`"), keys("Ctrl+Shift+`"), keys("Ctrl+Shift+C"), keys("Ctrl+Shift+V"),
                  keys("Ctrl+Shift+F"), keys("Ctrl+C"))},
        {tr("Split view"), tr("split view vertical horizontal side by side pane window divide"),
         tr("<p>The button at the right end of the tab bar splits the view, like Kate: %1 side by side, %2 stacked. "
            "The same document can be shown in several views; edits appear in all of them.</p>"
            "<p>“Move Document to New Split” moves the tab instead of duplicating it. %3 closes the current view, "
            "%4 / %5 switch between views.</p>")
             .arg(keys("Ctrl+Shift+L"), keys("Ctrl+Shift+T"), keys("Ctrl+Shift+R"), keys("Ctrl+Alt+→"),
                  keys("Ctrl+Alt+←"))},
        {tr("Find and replace"), tr("find search replace next previous case word"),
         tr("<p>%1 opens the find bar (pressing it again only puts the focus back in the search field) and %2 "
            "opens the replace bar; <b>Esc</b> or the ✕ button closes it. %3 / %4 jump to the next or previous match; "
            "<b>Aa</b> matches case and <b>Word</b> whole words.</p>")
             .arg(keys("Ctrl+F"), keys("Ctrl+H"), keys("F3"), keys("Shift+F3"))},
        {tr("Code completion"), tr("completion autocomplete suggestion popup ctrl space intellisense"),
         tr("<p>Suggestions appear after two letters as gray text at the cursor: words near the cursor, language "
            "keywords and, when a language server runs, its items (first). %1 shows a suggestion at any time; %2 "
            "accepts it and %3 dismisses it.</p>"
            "<p>Turn it on or off in <b>View</b> or <b>Settings → Editor → Features</b>.</p>")
             .arg(keys("Ctrl+Space"), keys("Tab"), keys("Esc"))},
        {tr("Language servers (LSP)"), tr("lsp language server clangd pylsp pyright rust-analyzer gopls diagnostics errors warnings underline completion go to definition hover documentation format formatting gofumpt json settings configuration inlay hints inlayhint type parameter names secondary server merge python"),
         tr("<p>With a language server installed, errors and warnings are underlined (red, yellow, blue) and the "
            "line number takes their color. Hover the underline for the message; the message of the cursor line "
            "is also shown in the status bar.</p>"
            "<p>The server also powers code completion, <b>Go to Definition</b> (%1 or Ctrl+click), "
            "documentation on hover (point at a symbol) and <b>Format Document</b> / <b>Format Selection</b> "
            "(%2 / %3, or the right-click menu over the editor). <b>View → Auto-Format on Save</b> formats the "
            "document with the server before each save (off by default). <b>View → Inlay Hints</b> (off by "
            "default) shows the server's inline type and parameter-name hints when it provides them.</p>"
            "<p>Choose the server of each language in <b>Settings → Languages</b>; its status tells "
            "whether it is installed and how to install it. For C and C++, clangd uses "
            "<code>compile_commands.json</code> when present, otherwise the flags from Settings → Languages.</p>"
            "<p><b>Settings (JSON)</b> in the same card passes a configuration straight to the server, in the "
            "editor-agnostic JSON form — for example, for Go:</p>"
            "<pre>{\n  \"gopls\": {\n    \"formatting.gofumpt\": true,\n    \"ui.diagnostic.staticcheck\": true\n  }\n}</pre>"
            "<p>The top-level key is the server's own section name (<code>gopls</code>, <code>rust-analyzer</code>…). "
            "The box shows a real example for the selected server and reports whether the JSON is valid; it is sent "
            "when the server starts.</p>"
            "<p><b>Python</b> can run a <b>secondary language server</b> next to the main one (same card). The "
            "suggested pairing is <b>Pyright</b> as the main server (types, hover, completion) and <b>pylsp</b> as "
            "the secondary one (lint and formatting). Diagnostics and completions from both are merged; hover, "
            "Go to Definition and formatting use the main server and fall back to the secondary. The status bar "
            "shows both, such as <code>pyright + pylsp</code>.</p>")
             .arg(keys("F12"), keys("Shift+Alt+F"), keys("Ctrl+K, Ctrl+F"))},
        {tr("Code folding"), tr("fold unfold collapse expand block folding node toplevel"),
         tr("<p>Click the arrow next to a line number to fold its block (C, C++, Java, JavaScript, Rust, Go and "
            "Python). Folded lines end with ⋯. <b>View → Code Folding</b> has the Kate commands: %1 toggles the "
            "current node, %2 the nodes contained in it, %3 / %4 fold or unfold the toplevel nodes.</p>")
             .arg(keys("Ctrl+Shift+["), keys("Ctrl+Shift+]"), keys("Ctrl+Alt+["), keys("Ctrl+Alt+]"))},
        {tr("Brackets, indentation and tabs"), tr("auto closing pairs brackets quotes indent tab spaces soft tabs width indentation mode tabulators"),
         tr("<p>Brackets and quotes are closed automatically; typing the closing one just steps over it. Enter "
            "keeps the indentation and indents after <code>{</code> or a Python <code>:</code>. %1 / %2 indent "
            "or unindent the selected lines, %3 toggles comments.</p>"
            "<p>As in Kate, indentation has three settings (in <b>Settings → Editor</b>, and on the status-bar "
            "button for the current file): <b>Tab width</b> — the visual width of a tab character; "
            "<b>Indentation width</b> — how far one level indents; and <b>Indentation mode</b> — "
            "<b>Spaces</b> (soft tabs), <b>Tabulators</b> (tab characters) or <b>Tabulators &amp; Spaces</b> "
            "(tabs for whole tab stops, spaces for the rest). All default to 4 and Spaces. The status bar shows "
            "“Soft Tabs: 4”, or “4 (8)” when the two widths differ.</p>")
             .arg(keys("Tab"), keys("Shift+Tab"), keys("Ctrl+/"))},
        {tr("Text encoding"), tr("encoding utf-8 utf8 latin iso-8859 windows-1252 bom charset codificação region"),
         tr("<p>The status bar shows the encoding of the file. Click it to choose another one, grouped by region "
            "like Kate (Unicode, Western European, Cyrillic, Japanese…): an unmodified file is reloaded in that "
            "encoding, otherwise it applies when saving. Files with a BOM keep it; files that are not valid UTF-8 "
            "open as Windows-1252.</p>")},
        {tr("Status bar"), tr("status bar footer branch git line column insert overwrite"),
         tr("<p>From left to right: git branch, message of the cursor line, language server, “Performance” (when "
            "performance mode is on), line:column, INSERT/OVERWRITE (%1 toggles), tabs, encoding and language "
            "(click to change the highlighting).</p>")
             .arg(keys("Insert"))},
        {tr("Themes and appearance"), tr("theme dark light color appearance scale font size zoom toolbar icons text configure highlight selection bracket tag match opacity"),
         tr("<p>Pick a theme in <b>View → Theme</b> or <b>Settings → Appearance</b>; it also colors the terminal. "
            "%4 switches the theme to its dark or light variant. "
            "%1 / %2 / %3 zoom the editor. Right-click the toolbar for text position, icon size, lock and "
            "<b>Configure Toolbars…</b> (choose and order its buttons).</p>"
            "<p>Editing a theme (<b>Settings → Appearance</b>, edit button) sets every color, including the "
            "<b>Highlights</b>: <b>Selection</b>, <b>Matching bracket/tag</b> and <b>Selection occurrences</b>. "
            "The last two take an opacity (alpha) in the color picker — the editor fills the match and draws a "
            "crisp outline around it, so the highlight stays visible on any theme.</p>")
             .arg(keys("Ctrl++"), keys("Ctrl+-"), keys("Ctrl+0"), keys("Ctrl+Shift+D"))},
        {tr("Projects"), tr("project folder open folder workspace tree quick open find in project build run cmake make main file master run target"),
         tr("<p><b>File → Open Folder…</b> (%1) opens a folder as a project: its files appear in the side panel "
            "(%2 shows or hides it; right-click for new file, new folder, rename, move to trash and copy path). "
            "Each project remembers its open tabs; <b>Open Recent Project</b> and <b>Close Folder</b> are in the "
            "File menu.</p>"
            "<p>%3 (Quick Open) finds a file by name, typing just some of its letters. %4 searches all the files, "
            "with match case, whole word and regular expression options. Patterns hidden from the tree, Quick Open "
            "and the search are in <b>Settings → Editor → Project</b>; the project's <code>.gitignore</code> is also "
            "honored by Quick Open and the search.</p>"
            "<p>%5 builds and %6 builds and runs the project, from its folder, in the terminal. The commands are "
            "detected from the project root (CMake, Make, Cargo, Go, npm, Meson, Python) and can be changed in "
            "<b>Run → Configure Project Commands…</b>. When a build system is detected, %7 on a C/C++ file "
            "follows it and builds the project too — and %7 on a <code>Makefile</code> runs it as well. To be "
            "asked each time whether to run the project or only the file, turn on <b>Ask whether to run the "
            "project or only the file</b> in <b>Settings → Terminal</b>.</p>"
            "<p>For a plain C/C++ folder with no build system, right-click a tab or a tree entry and pick "
            "<b>Main File (Run Target)</b> to mark the file that has <code>main()</code> (shown with a ★). "
            "Running (%7) then always builds and runs the project from that file, whatever tab is active "
            "(see <b>Running code</b>).</p>")
             .arg(keys("Ctrl+Shift+O"), keys("Ctrl+Alt+B"), keys("Ctrl+P"), keys("Ctrl+Shift+F"), keys("Ctrl+Shift+B"),
                  keys("F4"), keys("F5"))},
        {tr("Debugging"), tr("debug debugger breakpoint step gdb debugpy rust-gdb variables call stack continue"),
         tr("<p>%1 debugs the current file (Python with debugpy, C and C++ with gdb, Rust with rust-gdb). "
            "%2 toggles a breakpoint, "
            "or click next to the line number. While paused: %3 step over, %4 step into, %5 step out, %6 continue, "
            "%7 stop.</p>"
            "<p>The <b>Debugger</b> panel shows the variables and the call stack; the program reads and writes in "
            "the terminal.</p>")
             .arg(keys("Ctrl+F5"), keys("F9"), keys("F6"), keys("F7"), keys("Shift+F7"), keys("F8"), keys("Shift+F5"))},
        {tr("HTML live preview"), tr("html preview browser live reload css javascript server php sse debounce"),
         tr("<p>For HTML files, %1 opens the page in the browser and reloads it as you edit. The browser keeps a "
            "persistent connection (Server-Sent Events) and reloads only when the editor sends a change — no "
            "polling requests.</p>"
            "<p>The server (built-in or an external one such as <code>php -S</code>), host, port (fixed, 8080 by default, or "
            "a random free one), browser, reload "
            "mode and debounce delay are in <b>Settings → Preview</b>. "
            "In 'On all changes' mode the debounce delay (default 500 ms) avoids a reload on every keystroke.</p>"
            "<p>If the page uses absolute paths (<code>/css/…</code>), the server publishes the folder that "
            "contains them, and the page's JavaScript can read everything in it (hidden files are never served). "
            "To keep that within chosen folders, list them under <b>Settings → Preview → Access</b>; empty means "
            "no restriction.</p>")
             .arg(keys("Shift+F5"))},
        {tr("Performance mode"), tr("performance large big file slow highlighting minified fast"),
         tr("<p><b>Settings → Editor → Performance</b> (automatic by default) turns off syntax highlighting, code folding, "
            "the minimap, indent guides and occurrence highlighting. <b>Automatic</b> decides when a file is opened: "
            "more lines or MB than the limits set there, or a line longer than 10,000 characters (minified code). "
            "<b>Always</b> applies to every file. The status bar shows “Performance” while it is on.</p>")},
        {tr("Profiles"), tr("profile profiles save load settings setup preset"),
         tr("<p><b>Settings → Profiles</b> stores every setting under a name, so you can switch setups (class, "
            "presentation, home) in one click. Loading a profile applies it immediately.</p>")},
        {tr("Keyboard shortcuts"), tr("shortcuts keys keyboard hotkeys"),
         shortcutTable(tr(
            "<table cellpadding='3'>"
            "<tr><td colspan='2'><b>Files</b></td></tr>"
            "<tr><td>%1</td><td>New file (from a template)</td></tr>"
            "<tr><td>%2</td><td>New empty file</td></tr>"
            "<tr><td>%3</td><td>Open file</td></tr>"
            "<tr><td>%4</td><td>Open folder</td></tr>"
            "<tr><td>%5</td><td>Quick Open (find a file of the project)</td></tr>"
            "<tr><td>%6</td><td>Save</td></tr>"
            "<tr><td>%7</td><td>Save as</td></tr>"
            "<tr><td>%8</td><td>Save all</td></tr>"
            "<tr><td>%9</td><td>Close tab</td></tr>"
            "<tr><td>%10</td><td>Reload document</td></tr>"
            "<tr><td>%11</td><td>Quit</td></tr>"
            "<tr><td colspan='2'><b>Editing</b></td></tr>"
            "<tr><td>%12</td><td>Undo / redo</td></tr>"
            "<tr><td>%44</td><td>Cut / copy / paste</td></tr>"
            "<tr><td>%45</td><td>Select all</td></tr>"
            "<tr><td>%13</td><td>Toggle comment</td></tr>"
            "<tr><td>%14</td><td>Indent / unindent</td></tr>"
            "<tr><td>%15</td><td>Code completion</td></tr>"
            "<tr><td>%16</td><td>Insert / overwrite</td></tr>"
            "<tr><td>%17</td><td>Find / replace</td></tr>"
            "<tr><td>%18</td><td>Next / previous match</td></tr>"
            "<tr><td>%19</td><td>Find in project</td></tr>"
            "<tr><td>%20</td><td>Go to line</td></tr>"
            "<tr><td>%46</td><td>Go to definition (also Ctrl+click)</td></tr>"
            "<tr><td>%47</td><td>Format document / selection (LSP)</td></tr>"
            "<tr><td colspan='2'><b>View</b></td></tr>"
            "<tr><td>%21</td><td>Show/hide terminal</td></tr>"
            "<tr><td>%22</td><td>New terminal tab</td></tr>"
            "<tr><td>%23</td><td>Copy / paste in the terminal</td></tr>"
            "<tr><td>%43</td><td>Find in the terminal (focus in the terminal)</td></tr>"
            "<tr><td>%24</td><td>Project panel</td></tr>"
            "<tr><td>%25</td><td>Split vertical / horizontal</td></tr>"
            "<tr><td>%26</td><td>Close current view</td></tr>"
            "<tr><td>%27</td><td>Next / previous view</td></tr>"
            "<tr><td>%28</td><td>Fold current / contained nodes</td></tr>"
            "<tr><td>%29</td><td>Fold / unfold toplevel nodes</td></tr>"
            "<tr><td>%30</td><td>Zoom in / out / reset</td></tr>"
            "<tr><td>%31</td><td>Dark/light mode</td></tr>"
            "<tr><td colspan='2'><b>Run and debug</b></td></tr>"
            "<tr><td>%32</td><td>Run file</td></tr>"
            "<tr><td>%33</td><td>Run interactive</td></tr>"
            "<tr><td>%34</td><td>Live preview (HTML) / stop debugging</td></tr>"
            "<tr><td>%35</td><td>Build project</td></tr>"
            "<tr><td>%36</td><td>Run project</td></tr>"
            "<tr><td>%37</td><td>Debug current file</td></tr>"
            "<tr><td>%38</td><td>Toggle breakpoint</td></tr>"
            "<tr><td>%39</td><td>Step over / into / out</td></tr>"
            "<tr><td>%40</td><td>Continue</td></tr>"
            "<tr><td colspan='2'><b>Other</b></td></tr>"
            "<tr><td>%41</td><td>Settings</td></tr>"
            "<tr><td>%42</td><td>Help</td></tr></table>"),
                       QStringList{QStringLiteral("Ctrl+N"), QStringLiteral("Ctrl+Alt+N"), QStringLiteral("Ctrl+O"), QStringLiteral("Ctrl+Shift+O"), QStringLiteral("Ctrl+P"), QStringLiteral("Ctrl+S"), QStringLiteral("Ctrl+Shift+S"), QStringLiteral("Ctrl+L"), QStringLiteral("Ctrl+W"), QStringLiteral("Ctrl+Shift+F5"), QStringLiteral("Ctrl+Q"), QStringLiteral("Ctrl+Z / Ctrl+Shift+Z"), QStringLiteral("Ctrl+/"), QStringLiteral("Tab / Shift+Tab"), QStringLiteral("Ctrl+Space"), QStringLiteral("Insert"), QStringLiteral("Ctrl+F / Ctrl+H"), QStringLiteral("F3 / Shift+F3"), QStringLiteral("Ctrl+Shift+F"), QStringLiteral("Ctrl+G"), QStringLiteral("Ctrl+`"), QStringLiteral("Ctrl+Shift+`"), QStringLiteral("Ctrl+Shift+C / Ctrl+Shift+V"), QStringLiteral("Ctrl+Alt+B"), QStringLiteral("Ctrl+Shift+L / Ctrl+Shift+T"), QStringLiteral("Ctrl+Shift+R"), QStringLiteral("Ctrl+Alt+→ / Ctrl+Alt+←"), QStringLiteral("Ctrl+Shift+[ / Ctrl+Shift+]"), QStringLiteral("Ctrl+Alt+[ / Ctrl+Alt+]"), QStringLiteral("Ctrl++ / Ctrl+- / Ctrl+0"), QStringLiteral("Ctrl+Shift+D"), QStringLiteral("F5"), QStringLiteral("Alt+F5"), QStringLiteral("Shift+F5"), QStringLiteral("Ctrl+Shift+B"), QStringLiteral("F4"), QStringLiteral("Ctrl+F5"), QStringLiteral("F9"), QStringLiteral("F6 / F7 / Shift+F7"), QStringLiteral("F8"), QStringLiteral("Ctrl+,"), QStringLiteral("F1"), QStringLiteral("Ctrl+Shift+F"), QStringLiteral("Ctrl+X / Ctrl+C / Ctrl+V"), QStringLiteral("Ctrl+A"), QStringLiteral("F12"), QStringLiteral("Shift+Alt+F / Ctrl+K, Ctrl+F")})},
    };
}

QList<int> HelpDialog::search(const QList<HelpTopic> &topics, const QString &query)
{
    const QStringList terms = normalize(query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QList<int> out;
    for (int i = 0; i < topics.size(); ++i) {
        const QString hay = normalize(topics[i].title + QLatin1Char(' ') + topics[i].keywords + QLatin1Char(' ')
                                      + plain(topics[i].html));
        bool all = true;
        for (const QString &t : terms)
            all = all && hay.contains(t);
        if (all)
            out << i;
    }
    return out;
}

HelpDialog::HelpDialog(const Theme &theme, QWidget *parent)
    : QDialog(parent)
    , m_topics(topics())
    , m_search(new QLineEdit(this))
    , m_list(new QListWidget(this))
    , m_view(new QTextBrowser(this))
    , m_empty(new QLabel(this))
    , m_theme(theme)
{
    setWindowTitle(tr("Slayer Editor Help"));
    setObjectName(QStringLiteral("SettingsDialog"));
    resize(900, 600);

    m_search->setPlaceholderText(tr("Search help (e.g. split, encoding, lsp)…"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(Icons::icon(Icons::Search, theme.textSecondary, 16), QLineEdit::LeadingPosition);
    m_list->setObjectName(QStringLiteral("SettingsNav"));
    m_list->setFixedWidth(250);
    m_view->setObjectName(QStringLiteral("HelpView"));
    m_view->setOpenExternalLinks(true);
    m_view->document()->setDefaultStyleSheet(
        QStringLiteral("h2 { color: %1; } code { background: %2; color: %3; } p { line-height: 140%; }")
            .arg(theme.primary.name(), theme.window.name(), theme.text.name()));
    m_empty->setObjectName(QStringLiteral("Hint"));
    m_empty->setText(tr("No topic matches."));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->hide();

    auto *left = new QVBoxLayout;
    left->setContentsMargins(12, 12, 0, 12);
    left->addWidget(m_search);
    left->addWidget(m_list, 1);
    left->addWidget(m_empty);
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addLayout(left);
    root->addWidget(m_view, 1);

    connect(m_search, &QLineEdit::textChanged, this, &HelpDialog::filter);
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0)
            showTopic(m_list->item(row)->data(Qt::UserRole).toInt());
    });
    filter(QString());
    m_search->setFocus();
}

void HelpDialog::filter(const QString &query)
{
    m_list->clear();
    for (int i : search(m_topics, query)) {
        auto *item = new QListWidgetItem(m_topics[i].title);
        item->setData(Qt::UserRole, i);
        item->setSizeHint(QSize(0, 34));
        m_list->addItem(item);
    }
    m_empty->setVisible(m_list->count() == 0);
    if (m_list->count() > 0)
        m_list->setCurrentRow(0);
    else
        m_view->clear();
}

void HelpDialog::showTopic(int topic)
{
    const HelpTopic &t = m_topics.value(topic);
    m_view->setHtml(QStringLiteral("<h2>%1</h2>%2").arg(t.title.toHtmlEscaped(), t.html));
}
