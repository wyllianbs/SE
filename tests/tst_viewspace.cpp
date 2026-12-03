#include "../src/CodeEditor.h"
#include "../src/Icons.h"
#include "../src/ViewSpace.h"

#include <QApplication>
#include <QLabel>
#include <QSignalSpy>
#include <QTabBar>
#include <QTest>
#include <QTextDocument>

class TestViewSpace : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void doubleClickEmptyStripCreatesTab()
    {
        ViewSpace vs;
        vs.resize(800, 300);
        vs.addTab(new QLabel("a"), "file.c");
        vs.show();
        QVERIFY(QTest::qWaitForWindowExposed(&vs));
        QSignalSpy spy(&vs, &ViewSpace::newTabRequested);

        // Ponto vazio à direita da aba, na altura da barra: clica no widget que está lá.
        const QRect bar = vs.tabBar()->geometry();
        const QPoint empty(bar.left() + vs.tabBar()->tabRect(0).right() + 120, bar.center().y());
        QWidget *target = vs.childAt(empty) ? vs.childAt(empty) : &vs;
        QTest::mouseDClick(target, Qt::LeftButton, {}, target->mapFrom(&vs, empty));
        QCOMPARE(spy.count(), 1);
    }
    void doubleClickOnTabRenames()
    {
        ViewSpace vs;
        vs.resize(800, 300);
        vs.addTab(new QLabel("a"), "file.c");
        vs.show();
        QVERIFY(QTest::qWaitForWindowExposed(&vs));
        QSignalSpy created(&vs, &ViewSpace::newTabRequested);
        QSignalSpy action(&vs, &ViewSpace::tabActionRequested);
        QTest::mouseDClick(vs.tabBar(), Qt::LeftButton, {}, vs.tabBar()->tabRect(0).center());
        QCOMPARE(created.count(), 0);
        QCOMPARE(action.count(), 1);
        QCOMPARE(action.first().at(1).toInt(), 0);
        QCOMPARE(action.first().at(2).toString(), QStringLiteral("rename"));
    }
    void opensBlockPerLanguage()
    {
        // Linhas que ABREM um bloco (Enter deve indentar um nível a mais).
        struct Case { const char *id; const char *line; bool opens; };
        const Case cases[] = {
            {"c", "int main(void) {", true}, {"c", "    return 0;", false},
            {"cpp", "if (x) {", true}, {"rust", "fn main() {", true}, {"go", "func a() {", true},
            {"java", "class A {", true}, {"javascript", "const f = () => {", true},
            {"php", "function f() {", true}, {"r", "f <- function() {", true},
            {"python", "def f():", true}, {"python", "    x = 1", false}, {"python", "y = {}", false},
            {"ruby", "def greet", true}, {"ruby", "3.times do |i|", true}, {"ruby", "if x", true},
            {"ruby", "end", false}, {"ruby", "puts x", false},
            {"lua", "function f()", true}, {"lua", "if x then", true}, {"lua", "for i=1,3 do", true},
            {"lua", "end", false}, {"lua", "print(x)", false},
            {"bash", "if [ -f x ]; then", true}, {"bash", "for i in 1 2; do", true},
            {"bash", "echo hi", false},
            {"pascal", "begin", true}, {"pascal", "if x then", true}, {"pascal", "var", true},
            {"pascal", "end;", false},
            {"fortran", "program hello", true}, {"fortran", "do i = 1, 3", true},
            {"fortran", "if (x) then", true}, {"fortran", "end program", false},
            {"haskell", "main = do", true}, {"haskell", "foo = bar", false}, {"haskell", "foo =", true}, {"haskell", "  where", true},
            {"haskell", "x = 1", false},
        };
        for (const Case &c : cases) {
            const bool got = CodeEditor::opensBlock(QString::fromLatin1(c.id), QString::fromUtf8(c.line));
            QVERIFY2(got == c.opens,
                     qPrintable(QStringLiteral("%1: '%2' expected %3")
                                    .arg(c.id, c.line).arg(c.opens)));
        }
    }
    void editorFontHasNoLigatures()
    {
        const QFont f = Icons::editorFont(QStringLiteral("JetBrainsMono Nerd Font"), 12);
        // calt/liga/clig/dlig desligados: <= -> != aparecem como digitados.
        QCOMPARE(f.featureValue(QFont::Tag("calt")), 0u);
        QCOMPARE(f.featureValue(QFont::Tag("liga")), 0u);
        QCOMPARE(f.featureValue(QFont::Tag("clig")), 0u);
        QCOMPARE(f.featureValue(QFont::Tag("dlig")), 0u);
        QCOMPARE(f.styleHint(), QFont::Monospace);
    }

    void clickGutterTogglesBreakpoint()
    {
        Document doc;
        doc.text()->setPlainText("a\nb\nc\nd\n");
        doc.setLanguage(Language::byId("python")); // só linguagens com depurador têm a coluna
        CodeEditor editor(&doc);
        editor.resize(500, 300);
        editor.show();
        QVERIFY(QTest::qWaitForWindowExposed(&editor));
        // A margem é o primeiro filho do editor, à esquerda do viewport.
        QWidget *gutter = nullptr;
        for (QWidget *w : editor.findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
            if (w->geometry().left() == editor.contentsRect().left() && w->width() == editor.lineNumberAreaWidth())
                gutter = w;
        QVERIFY(gutter);
        const int lineHeight = editor.fontMetrics().height();
        const QPoint third(3, int(lineHeight * 2.5)); // coluna da esquerda, 3ª linha
        QTest::mouseClick(gutter, Qt::LeftButton, {}, third);
        QCOMPARE(doc.breakpoints(), QSet<int>{2});
        QTest::mouseClick(gutter, Qt::LeftButton, {}, third);
        QVERIFY(doc.breakpoints().isEmpty());
        // Sem depurador (HTML): o clique na margem não cria ponto de parada.
        doc.toggleBreakpoint(1);
        doc.setLanguage(Language::byId("html"));
        QVERIFY(doc.breakpoints().isEmpty()); // trocar de linguagem limpa
        QTest::mouseClick(gutter, Qt::LeftButton, {}, third);
        doc.toggleBreakpoint(2);
        QVERIFY(doc.breakpoints().isEmpty());
    }

    // Tab Width (visual) e Indentation Width (passo) são separados, e o modo
    // decide o que a tecla Tab insere (como no Kate).
    void indentModesInsertExpectedWhitespace()
    {
        Document doc;
        doc.setLanguage(Language::byId(QStringLiteral("c")));
        CodeEditor e(&doc);
        e.resize(400, 200);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        e.setFocus();
        auto tabInsert = [&](int mode, int tabW, int indentW) -> QString {
            doc.text()->setPlainText(QString());
            e.setTabWidthSpaces(tabW);
            e.setIndentWidth(indentW);
            e.setIndentMode(mode);
            QTextCursor c = e.textCursor();
            c.movePosition(QTextCursor::Start);
            e.setTextCursor(c);
            QTest::keyClick(&e, Qt::Key_Tab);
            return doc.text()->toPlainText();
        };
        // Só espaços: insere "indentWidth" espaços (não a largura do tab).
        QCOMPARE(tabInsert(CodeEditor::IndentSpaces, 4, 4), QStringLiteral("    "));
        QCOMPARE(tabInsert(CodeEditor::IndentSpaces, 8, 2), QStringLiteral("  "));
        // Tabulações: uma \t por nível.
        QCOMPARE(tabInsert(CodeEditor::IndentTabs, 4, 4), QStringLiteral("\t"));
        // Tabs + espaços: largura de indentação serializada em tabs/espaços.
        QCOMPARE(tabInsert(CodeEditor::IndentTabsAndSpaces, 4, 4), QStringLiteral("\t")); // 4 cols = 1 tab
        QCOMPARE(tabInsert(CodeEditor::IndentTabsAndSpaces, 8, 4), QStringLiteral("    ")); // 4 cols < tab(8)
        QCOMPARE(tabInsert(CodeEditor::IndentTabsAndSpaces, 4, 6), QStringLiteral("\t  ")); // 6 = 1 tab + 2 esp
    }

    // Com quebra de linha, redimensionar a janela reflui o texto; a linha do
    // cursor, se estava visível, deve continuar visível (como no Kate).
    void cursorStaysVisibleOnResize()
    {
        Document doc;
        QString text;
        for (int i = 0; i < 200; ++i) // linhas longas, para o wrap refluir bastante
            text += QStringLiteral("linha %1 com bastante texto para quebrar quando a janela estreitar — "
                                   "lorem ipsum dolor sit amet consectetur\n").arg(i);
        doc.text()->setPlainText(text);
        doc.setLanguage(Language::byId("text"));
        CodeEditor editor(&doc);
        editor.setWordWrap(true);
        editor.resize(800, 400);
        editor.show();
        QVERIFY(QTest::qWaitForWindowExposed(&editor));

        editor.goToLine(150); // cursor bem abaixo, visível e centralizado
        QVERIFY(QTest::qWaitFor([&]() { return editor.viewport()->rect().intersects(editor.cursorRect()); }, 2000));

        // Estreita muito (reflui) e encurta: sem o ajuste, o cursor sairia de vista.
        editor.resize(240, 300);
        QVERIFY(QTest::qWaitFor([&]() { return editor.viewport()->rect().intersects(editor.cursorRect()); }, 2000));
    }

    // Formatação do servidor que chega depois de o usuário editar: as posições
    // não valem mais e as edições são descartadas (o done ainda é chamado).
    void staleFormatEditsAreDiscarded()
    {
        Document doc;
        CodeEditor e(&doc);
        doc.text()->setPlainText(QStringLiteral("int  x;\n"));
        std::function<void(QList<CodeEditor::TextEdit>)> pending;
        e.setFormatProvider([&pending](bool, int, int, int, int, std::function<void(QList<CodeEditor::TextEdit>)> done) {
            pending = done;
        });
        bool finished = false;
        e.formatDocument([&finished]() { finished = true; });
        QTextCursor c(doc.text());
        c.movePosition(QTextCursor::End);
        c.insertText(QStringLiteral("y")); // o usuário digitou enquanto o servidor formatava
        QVERIFY(pending);
        pending({{0, 0, 0, 7, QStringLiteral("int x;")}});
        QVERIFY(finished);
        QCOMPARE(doc.text()->toPlainText(), QStringLiteral("int  x;\ny"));
    }

    // Duas inserções na mesma posição saem na ordem do vetor (regra do LSP).
    void insertsAtSamePositionKeepServerOrder()
    {
        Document doc;
        CodeEditor e(&doc);
        doc.text()->setPlainText(QStringLiteral("x"));
        e.setFormatProvider([](bool, int, int, int, int, std::function<void(QList<CodeEditor::TextEdit>)> done) {
            done({{0, 0, 0, 0, QStringLiteral("A")}, {0, 0, 0, 0, QStringLiteral("B")}});
        });
        e.formatDocument();
        QCOMPARE(doc.text()->toPlainText(), QStringLiteral("ABx"));
    }

    // Casamento de chaves: acha o par perto e não varre além do limite.
    void bracketMatchIsBounded()
    {
        Document doc;
        CodeEditor e(&doc);
        auto matched = [&e](int pos) {
            for (const QTextEdit::ExtraSelection &s : e.extraSelections())
                if (s.cursor.selectionStart() == pos && s.cursor.selectionEnd() == pos + 1)
                    return true;
            return false;
        };
        auto moveTo = [&e, &doc](int pos) {
            QTextCursor c(doc.text());
            c.setPosition(1); // garante cursorPositionChanged
            e.setTextCursor(c);
            c.setPosition(pos);
            e.setTextCursor(c);
        };
        doc.text()->setPlainText(QStringLiteral("{ ( ) }"));
        moveTo(0);
        QVERIFY(matched(6)); // o "}" do par
        doc.text()->setPlainText(QStringLiteral("{") + QString(300000, QLatin1Char(' ')) + QStringLiteral("}"));
        moveTo(0);
        QVERIFY(!matched(300001)); // além do limite de varredura: não é procurado
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    TestViewSpace t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_viewspace.moc"
