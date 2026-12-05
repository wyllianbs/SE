#include "FindBar.h"

#include "Icons.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QTextEdit>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

static constexpr int kMaxHistory = 30;

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
    , m_find(new QComboBox(this))
    , m_replace(new QLineEdit(this))
    , m_replaceRow(new QWidget(this))
    , m_caseSensitive(new QCheckBox(tr("Aa"), this))
    , m_wholeWord(new QCheckBox(tr("Word"), this))
    , m_overlayTimer(new QTimer(this))
    , m_iconColor(QColor(0x9a, 0x9a, 0x9a))
{
    setObjectName(QStringLiteral("FindBar"));
    setAttribute(Qt::WA_StyledBackground);

    // Combo de busca editável, com histórico (como no Kate).
    m_find->setEditable(true);
    m_find->setInsertPolicy(QComboBox::NoInsert); // o histórico é gerido à mão
    m_find->setMinimumWidth(240);
    m_find->setMaxVisibleItems(15);
    m_find->lineEdit()->setPlaceholderText(tr("Find"));
    m_find->lineEdit()->setClearButtonEnabled(true);
    loadHistory();
    m_find->setCurrentIndex(-1);
    m_find->setCurrentText(QString());

    m_replace->setPlaceholderText(tr("Replace with"));
    m_replace->setClearButtonEnabled(true);
    m_caseSensitive->setToolTip(tr("Match case"));
    m_wholeWord->setToolTip(tr("Whole words only"));
    m_overlayTimer->setSingleShot(true);
    m_overlayTimer->setInterval(1800);
    connect(m_overlayTimer, &QTimer::timeout, this, &FindBar::hideOverlay);

    m_prev = new QPushButton(this);
    m_next = new QPushButton(this);
    m_prev->setToolTip(tr("Previous (Shift+Enter)"));
    m_next->setToolTip(tr("Next (Enter)"));
    m_prev->setAutoDefault(false);
    m_next->setAutoDefault(false);
    setIconColor(m_iconColor);

    auto *close = new QToolButton(this);
    close->setText(QStringLiteral("✕"));
    close->setAutoRaise(true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 6, 10, 6);
    layout->setSpacing(6);

    auto *row = new QHBoxLayout;
    row->addWidget(m_find, 1);
    row->addWidget(m_prev);
    row->addWidget(m_next);
    row->addWidget(m_caseSensitive);
    row->addWidget(m_wholeWord);
    row->addWidget(close);
    layout->addLayout(row);

    auto *rrow = new QHBoxLayout(m_replaceRow);
    rrow->setContentsMargins(0, 0, 0, 0);
    auto *replaceBtn = new QPushButton(tr("Replace"), m_replaceRow);
    auto *replaceAllBtn = new QPushButton(tr("Replace All"), m_replaceRow);
    replaceBtn->setAutoDefault(false);
    replaceAllBtn->setAutoDefault(false);
    rrow->addWidget(m_replace, 1);
    rrow->addWidget(replaceBtn);
    rrow->addWidget(replaceAllBtn);
    layout->addWidget(m_replaceRow);

    connect(m_find->lineEdit(), &QLineEdit::returnPressed, this, &FindBar::findNext);
    // Busca incremental conforme digita (ou escolhe do histórico).
    connect(m_find, &QComboBox::editTextChanged, this, [this]() {
        if (!m_editor)
            return;
        QTextCursor c = m_editor->textCursor();
        c.setPosition(c.selectionStart());
        m_editor->setTextCursor(c);
        find(false);
    });
    connect(m_prev, &QPushButton::clicked, this, &FindBar::findPrevious);
    connect(m_next, &QPushButton::clicked, this, &FindBar::findNext);
    connect(replaceBtn, &QPushButton::clicked, this, &FindBar::replaceOne);
    connect(replaceAllBtn, &QPushButton::clicked, this, &FindBar::replaceAll);
    connect(m_replace, &QLineEdit::returnPressed, this, &FindBar::replaceOne);
    connect(close, &QToolButton::clicked, this, &QWidget::hide);
    hide();
}

void FindBar::setIconColor(const QColor &color, const QColor &accent)
{
    m_iconColor = color;
    if (accent.isValid())
        m_accent = accent;
    if (m_prev)
        m_prev->setIcon(Icons::icon(Icons::ChevronUp, color, 16));
    if (m_next)
        m_next->setIcon(Icons::icon(Icons::ChevronDown, color, 16));
}

QString FindBar::pattern() const
{
    return m_find->currentText();
}

void FindBar::loadHistory()
{
    const QStringList hist = QSettings().value(QStringLiteral("find/history")).toStringList();
    m_find->addItems(hist);
}

void FindBar::saveHistory()
{
    QStringList hist;
    for (int i = 0; i < m_find->count(); ++i)
        hist << m_find->itemText(i);
    QSettings().setValue(QStringLiteral("find/history"), hist);
}

void FindBar::addToHistory(const QString &text)
{
    if (text.isEmpty())
        return;
    QSignalBlocker block(m_find); // não dispara busca ao mexer nos itens
    const int existing = m_find->findText(text);
    if (existing >= 0)
        m_find->removeItem(existing);
    m_find->insertItem(0, text);
    while (m_find->count() > kMaxHistory)
        m_find->removeItem(m_find->count() - 1);
    m_find->setCurrentIndex(0); // mantém o termo buscado no campo
    saveHistory();
}

void FindBar::activate(bool replace)
{
    m_replaceRow->setVisible(replace);
    if (m_editor && m_editor->textCursor().hasSelection()) {
        const QString sel = m_editor->textCursor().selectedText();
        if (!sel.contains(QChar::ParagraphSeparator))
            m_find->setCurrentText(sel);
    }
    show();
    m_find->setFocus();
    m_find->lineEdit()->selectAll();
}

void FindBar::setEditor(QTextEdit *editor)
{
    if (editor != m_editor && m_overlay) // aviso pertence ao editor anterior
        m_overlay->hide();
    m_editor = editor;
}

void FindBar::showOverlay(const QString &text, char32_t glyph)
{
    if (!m_editor)
        return;
    const QColor accent = m_accent.isValid() ? m_accent : m_editor->palette().color(QPalette::Highlight);
    if (!m_overlay || m_overlay->parentWidget() != m_editor) {
        delete m_overlay; // editor anterior (se ainda existir)
        auto *box = new QFrame(m_editor);
        box->setObjectName(QStringLiteral("FindOverlay"));
        box->setAttribute(Qt::WA_TransparentForMouseEvents); // não atrapalha clicar no texto
        auto *row = new QHBoxLayout(box);
        row->setContentsMargins(10, 5, 12, 5);
        row->setSpacing(6);
        m_overlayIcon = new QLabel(box);
        m_overlayText = new QLabel(box);
        row->addWidget(m_overlayIcon);
        row->addWidget(m_overlayText);
        box->setGraphicsEffect(new QGraphicsOpacityEffect(box));
        m_overlay = box;
    }
    const QColor bg = m_editor->palette().color(QPalette::Base);
    m_overlay->setStyleSheet(QStringLiteral("#FindOverlay { background: %1; border: 1px solid %2; border-radius: 6px; }"
                                            "#FindOverlay QLabel { color: %2; background: transparent; }")
                                 .arg(bg.name(), accent.name()));
    m_overlayIcon->setPixmap(Icons::icon(Icons::Glyph(glyph), accent, 14).pixmap(14, 14));
    m_overlayText->setText(text);
    m_overlay->adjustSize();
    // Canto inferior direito da área de texto (fora do minimap e da barra de rolagem).
    const QRect area = m_editor->viewport()->geometry();
    m_overlay->move(area.right() - m_overlay->width() - 12, area.bottom() - m_overlay->height() - 10);
    if (auto *fx = qobject_cast<QGraphicsOpacityEffect *>(m_overlay->graphicsEffect()))
        fx->setOpacity(1.0);
    m_overlay->show();
    m_overlay->raise();
    m_overlayTimer->start();
}

void FindBar::hideOverlay()
{
    if (!m_overlay || !m_overlay->isVisible())
        return;
    auto *fx = qobject_cast<QGraphicsOpacityEffect *>(m_overlay->graphicsEffect());
    if (!fx) {
        m_overlay->hide();
        return;
    }
    // Some suavemente, como no Kate.
    auto *fade = new QPropertyAnimation(fx, "opacity", fx);
    fade->setDuration(250);
    fade->setStartValue(1.0);
    fade->setEndValue(0.0);
    QPointer<QWidget> box = m_overlay;
    connect(fade, &QPropertyAnimation::finished, this, [this, box]() {
        if (box && !m_overlayTimer->isActive()) // um aviso novo não é escondido
            box->hide();
    });
    fade->start(QAbstractAnimation::DeleteWhenStopped);
}

bool FindBar::find(bool backward)
{
    if (!m_editor || pattern().isEmpty())
        return false;
    QTextDocument::FindFlags flags;
    if (backward) flags |= QTextDocument::FindBackward;
    if (m_caseSensitive->isChecked()) flags |= QTextDocument::FindCaseSensitively;
    if (m_wholeWord->isChecked()) flags |= QTextDocument::FindWholeWords;

    if (m_editor->find(pattern(), flags))
        return true; // achou adiante, sem dar a volta
    // Nada daqui até o extremo: recomeça do outro extremo (wrap-around).
    QTextCursor c = m_editor->textCursor();
    c.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
    m_editor->setTextCursor(c);
    if (m_editor->find(pattern(), flags)) {
        // Deu a volta: avisa (seta para onde a busca recomeçou), para não parecer sem fim.
        showOverlay(tr("Search wrapped"), backward ? Icons::ChevronDown : Icons::ChevronUp);
        return true;
    }
    showOverlay(tr("Not found"), Icons::Search);
    return false;
}

void FindBar::findNext()
{
    addToHistory(pattern());
    find(false);
}

void FindBar::findPrevious()
{
    addToHistory(pattern());
    find(true);
}

void FindBar::replaceOne()
{
    if (!m_editor)
        return;
    QTextCursor c = m_editor->textCursor();
    const Qt::CaseSensitivity cs = m_caseSensitive->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (c.hasSelection() && c.selectedText().compare(pattern(), cs) == 0)
        c.insertText(m_replace->text());
    find(false);
}

void FindBar::replaceAll()
{
    if (!m_editor || pattern().isEmpty())
        return;
    addToHistory(pattern());
    QTextCursor start = m_editor->textCursor();
    start.movePosition(QTextCursor::Start);
    m_editor->setTextCursor(start);
    int count = 0;
    QTextCursor edit = m_editor->textCursor();
    edit.beginEditBlock();
    QTextDocument::FindFlags flags;
    if (m_caseSensitive->isChecked()) flags |= QTextDocument::FindCaseSensitively;
    if (m_wholeWord->isChecked()) flags |= QTextDocument::FindWholeWords;
    while (m_editor->find(pattern(), flags)) {
        m_editor->textCursor().insertText(m_replace->text());
        ++count;
    }
    edit.endEditBlock();
    showOverlay(tr("%n replaced", nullptr, count), Icons::Info);
}

void FindBar::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        hide();
        if (m_editor)
            m_editor->setFocus();
        return;
    }
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        && (event->modifiers() & Qt::ShiftModifier)) {
        findPrevious();
        return;
    }
    QWidget::keyPressEvent(event);
}
