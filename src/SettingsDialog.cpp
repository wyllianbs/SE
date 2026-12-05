#include "SettingsDialog.h"

#include "TerminalDock.h"
#include "Icons.h"

#include <algorithm>
#include "Language.h"
#include "LspManager.h"
#include "ThemeEditor.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFontDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QMenu>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSet>
#include <QRegularExpression>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

constexpr int kIdRole = Qt::UserRole;
constexpr int kCustomRole = Qt::UserRole + 1;

/**
 * Página com título, descrição e conteúdo rolável. Com expand, o conteúdo
 * ocupa a altura disponível (páginas com tabela ou lista crescem junto com a
 * janela); sem ele, fica no topo.
 */
QWidget *makePage(const QString &title, const QString &subtitle, QLayout *content, bool expand = false)
{
    auto *inner = new QWidget;
    auto *v = new QVBoxLayout(inner);
    v->setContentsMargins(28, 24, 28, 24);
    v->setSpacing(14);
    auto *h = new QLabel(title);
    h->setObjectName(QStringLiteral("PageTitle"));
    v->addWidget(h);
    if (!subtitle.isEmpty()) {
        auto *s = new QLabel(subtitle);
        s->setObjectName(QStringLiteral("PageSubtitle"));
        s->setWordWrap(true);
        v->addWidget(s);
    }
    v->addLayout(content, expand ? 1 : 0);
    if (!expand)
        v->addStretch(1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(inner);
    return scroll;
}

/** Cartão agrupando opções relacionadas. */
QWidget *card(const QString &title, QLayout *content)
{
    auto *box = new QWidget;
    box->setObjectName(QStringLiteral("Card"));
    box->setAttribute(Qt::WA_StyledBackground);
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(18, 14, 18, 16);
    v->setSpacing(10);
    if (!title.isEmpty()) {
        auto *l = new QLabel(title);
        l->setObjectName(QStringLiteral("CardTitle"));
        v->addWidget(l);
    }
    v->addLayout(content, 1);
    return box;
}

QStringList availableShells()
{
    QStringList shells;
    QFile f(QStringLiteral("/etc/shells"));
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&f);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith(QLatin1Char('/')) && QFile::exists(line) && !shells.contains(line)
                && !line.startsWith(QLatin1String("/usr/bin/")))
                shells << line;
        }
    }
    return shells;
}

} // namespace

SettingsDialog::SettingsDialog(const AppSettings &settings, const Theme &theme, QWidget *parent)
    : QDialog(parent)
    , m_detect(settings)
    , m_theme(theme)
    , m_nav(new QListWidget(this))
    , m_pages(new QStackedWidget(this))
{
    setWindowTitle(tr("Settings"));
    setObjectName(QStringLiteral("SettingsDialog"));
    resize(900, 620);

    m_nav->setObjectName(QStringLiteral("SettingsNav"));
    m_nav->setFixedWidth(240);
    m_nav->setIconSize(QSize(18, 18));
    m_nav->setFocusPolicy(Qt::NoFocus);

    addPage(tr("Profiles"), Icons::Profiles, buildProfilesPage());
    addPage(tr("Editor"), Icons::Code, buildEditorPage());
    addPage(tr("Appearance"), Icons::Palette, buildAppearancePage());
    addPage(tr("Terminal"), Icons::Terminal, buildTerminalPage());
    addPage(tr("Preview"), Icons::Server, buildPreviewPage());
    addPage(tr("Languages"), Icons::Languages, buildLanguagesPage());
    m_langPageIndex = m_nav->count() - 1; // para o atalho "Language Server Settings…"
    addPage(tr("Symbols"), Icons::Symbols, buildSymbolsPage());
    connect(m_nav, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);
    m_nav->setCurrentRow(1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply
                                         | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults);
    buttons->button(QDialogButtonBox::RestoreDefaults)->setText(tr("Restore Defaults"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        Q_EMIT applied(this->settings());
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this,
            [this]() { Q_EMIT applied(this->settings()); });
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, [this]() {
        if (QMessageBox::question(this, tr("Restore Defaults"),
                                  tr("Reset every setting to its default value? Saved profiles are kept."))
            == QMessageBox::Yes)
            setForm(AppSettings::defaults());
    });

    auto *right = new QVBoxLayout;
    right->setContentsMargins(0, 0, 16, 14);
    right->addWidget(m_pages, 1);
    right->addWidget(buttons);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(m_nav);
    root->addLayout(right, 1);

    setForm(settings);
}

void SettingsDialog::addPage(const QString &title, char32_t glyph, QWidget *page)
{
    auto *item = new QListWidgetItem(Icons::icon(static_cast<Icons::Glyph>(glyph), m_theme.primary, 18), title);
    item->setSizeHint(QSize(0, 40));
    m_nav->addItem(item);
    m_pages->addWidget(page);
}

// ------------------------------------------------------------ páginas

QWidget *SettingsDialog::buildProfilesPage()
{
    m_profiles = new QListWidget;
    m_profiles->setObjectName(QStringLiteral("ProfileList"));
    m_profiles->setMinimumHeight(140);
    m_profileName = new QLineEdit;
    m_profileName->setPlaceholderText(tr("Profile name"));
    m_activeProfile = new QLabel;
    m_activeProfile->setObjectName(QStringLiteral("Hint"));

    auto *save = new QPushButton(tr("Save Current Settings"));
    save->setDefault(false);
    save->setAutoDefault(false);
    auto *load = new QPushButton(tr("Load"));
    auto *remove = new QPushButton(tr("Delete"));
    load->setAutoDefault(false);
    remove->setAutoDefault(false);
    remove->setObjectName(QStringLiteral("Danger"));

    connect(save, &QPushButton::clicked, this, [this]() {
        const QString name = m_profileName->text().trimmed();
        if (name.isEmpty()) {
            m_profileName->setFocus();
            return;
        }
        if (AppSettings::profileNames().contains(name)
            && QMessageBox::question(this, tr("Save Profile"), tr("Overwrite profile “%1”?").arg(name))
                   != QMessageBox::Yes)
            return;
        AppSettings::saveProfile(name, settings());
        AppSettings::setActiveProfile(name);
        m_profileName->clear();
        refreshProfiles();
    });
    connect(m_profileName, &QLineEdit::returnPressed, save, &QPushButton::click);

    auto loadSelected = [this]() {
        auto *item = m_profiles->currentItem();
        if (!item)
            return;
        if (const auto profile = AppSettings::loadProfile(item->text())) {
            setForm(*profile);
            AppSettings::setActiveProfile(item->text());
            refreshProfiles();
            Q_EMIT applied(settings());
        }
    };
    connect(load, &QPushButton::clicked, this, loadSelected);
    connect(m_profiles, &QListWidget::itemDoubleClicked, this, loadSelected);
    connect(remove, &QPushButton::clicked, this, [this]() {
        auto *item = m_profiles->currentItem();
        if (!item)
            return;
        if (QMessageBox::question(this, tr("Delete Profile"), tr("Delete profile “%1”?").arg(item->text()))
            == QMessageBox::Yes) {
            AppSettings::deleteProfile(item->text());
            refreshProfiles();
        }
    });

    auto *saveRow = new QHBoxLayout;
    saveRow->addWidget(m_profileName, 1);
    saveRow->addWidget(save);
    auto *saveBox = new QVBoxLayout;
    saveBox->addLayout(saveRow);

    auto *actions = new QHBoxLayout;
    actions->addWidget(m_activeProfile, 1);
    actions->addWidget(load);
    actions->addWidget(remove);
    auto *listBox = new QVBoxLayout;
    listBox->addWidget(m_profiles, 1);
    listBox->addLayout(actions);

    auto *layout = new QVBoxLayout;
    layout->setSpacing(14);
    layout->addWidget(card(tr("New profile"), saveBox));
    layout->addWidget(card(tr("Saved profiles"), listBox), 1);
    refreshProfiles();
    return makePage(tr("Profiles"),
                    tr("A profile stores every setting under a name, so you can switch setups in one click "
                       "(for example “Class”, “Presentation”, “Home”)."),
                    layout, true);
}

QWidget *SettingsDialog::buildEditorPage()
{
    // Fonte do editor como no Kate: um rótulo "Família Tamanho" e um botão de
    // edição (lápis) que abre o seletor de fonte (QFontDialog), em vez de um
    // combo de família + um spin de tamanho.
    m_editorFontLabel = new QLabel;
    m_editorFontEdit = new QToolButton;
    m_editorFontEdit->setObjectName(QStringLiteral("StatusButton"));
    m_editorFontEdit->setAutoRaise(true);
    m_editorFontEdit->setToolTip(tr("Choose the editor font…"));
    m_editorFontEdit->setIcon(Icons::icon(Icons::SaveAs, m_theme.text, 16));
    m_editorFontEdit->setIconSize(QSize(16, 16));
    auto *fontRow = new QWidget;
    auto *fontRowLayout = new QHBoxLayout(fontRow);
    fontRowLayout->setContentsMargins(0, 0, 0, 0);
    fontRowLayout->addWidget(m_editorFontLabel);
    fontRowLayout->addStretch(1);
    fontRowLayout->addWidget(m_editorFontEdit);
    auto chooseFont = [this]() {
        bool ok = false;
        const QFont f = QFontDialog::getFont(&ok, m_editorFontValue, this, tr("Select Font"),
                                             QFontDialog::MonospacedFonts);
        if (ok) {
            m_editorFontValue = f;
            m_editorFontLabel->setText(QStringLiteral("%1 %2").arg(f.family()).arg(f.pointSize()));
        }
    };
    connect(m_editorFontEdit, &QToolButton::clicked, this, chooseFont);

    m_tabWidth = new QSpinBox;
    m_tabWidth->setRange(1, 16);
    m_tabWidth->setSuffix(tr(" columns"));
    m_tabWidth->setToolTip(tr("Visual width of a tab character (\\t)"));
    m_indentWidth = new QSpinBox;
    m_indentWidth->setRange(1, 16);
    m_indentWidth->setSuffix(tr(" columns"));
    m_indentWidth->setToolTip(tr("Width of one indentation level"));
    m_indentMode = new QComboBox;
    m_indentMode->addItem(tr("Spaces"));              // 0
    m_indentMode->addItem(tr("Tabulators"));          // 1
    m_indentMode->addItem(tr("Tabulators && Spaces")); // 2

    auto *font = new QFormLayout;
    font->setLabelAlignment(Qt::AlignLeft);
    font->setHorizontalSpacing(24);
    font->addRow(tr("Font"), fontRow);
    font->addRow(tr("Tab width"), m_tabWidth);
    font->addRow(tr("Indentation width"), m_indentWidth);
    font->addRow(tr("Indentation mode"), m_indentMode);

    m_lineNumbers = new QCheckBox(tr("Show line numbers"));
    m_wordWrap = new QCheckBox(tr("Wrap long lines"));
    m_highlightLine = new QCheckBox(tr("Highlight the current line"));
    m_minimap = new QCheckBox(tr("Show the code minimap (overview on the right)"));
    m_editorBlink = new QCheckBox(tr("Blinking cursor"));
    auto *display = new QVBoxLayout;
    for (QCheckBox *c : {m_lineNumbers, m_wordWrap, m_highlightLine, m_minimap, m_editorBlink})
        display->addWidget(c);
    m_wrapIndent = new QCheckBox(tr("Indent wrapped lines (experimental — may be unstable on Wayland)"));
    m_wrapIndent->setToolTip(tr("Indent the continuation of wrapped lines to the line's own indentation. "
                                "Disabled by default because it has crashed Qt's text drawing on some Wayland "
                                "setups while searching."));
    display->addWidget(m_wrapIndent);
    // Recuo extra das linhas quebradas (0 = modo VSCode).
    m_wrapIndentExtra = new QSpinBox;
    m_wrapIndentExtra->setRange(0, 32);
    m_wrapIndentExtra->setSuffix(tr(" spaces"));
    m_wrapIndentExtra->setToolTip(tr("Extra indentation for wrapped lines, beyond the line's own indentation. "
                                     "0 aligns the continuation under the first character (like VS Code)."));
    auto *wrapIndentRow = new QHBoxLayout;
    auto *wrapIndentLabel = new QLabel(tr("Extra indent on wrapped lines"));
    wrapIndentRow->addWidget(wrapIndentLabel);
    wrapIndentRow->addStretch(1);
    wrapIndentRow->addWidget(m_wrapIndentExtra);
    display->addLayout(wrapIndentRow);

    m_autoPairs = new QCheckBox(tr("Auto-close brackets and quotes  ( )  [ ]  { }  \" \"  ' '"));
    m_completion = new QCheckBox(tr("Code completion (words in the file + language keywords, Ctrl+Space)"));
    m_folding = new QCheckBox(tr("Code folding (arrows next to the line numbers, Ctrl+Shift+[ / ])"));
    m_lspEnabled = new QCheckBox(tr("Language servers (LSP): diagnostics and smarter completion"));
    m_autoSave = new QCheckBox(tr("Auto-save edited files"));
    auto *typing = new QVBoxLayout;
    typing->addWidget(m_autoPairs);
    typing->addWidget(m_completion);
    typing->addWidget(m_folding);
    typing->addWidget(m_lspEnabled);
    typing->addWidget(m_autoSave);

    // Projeto: padrões escondidos na árvore, no Quick Open e na busca.
    m_projectExclude = new QPlainTextEdit;
    m_projectExclude->setPlaceholderText(AppSettings::defaultProjectExclude().join(QLatin1Char('\n')));
    m_projectExclude->setToolTip(tr("One pattern per line, like .gitignore (\"build/\", \"*.o\", \"/dist\"). "
                                    "Empty = the defaults shown. The project's .gitignore is also honored "
                                    "by Quick Open and Find in Project."));
    m_projectExclude->setFixedHeight(110);
    // Placeholder em ~45% de opacidade para indicar visualmente que o campo é editável.
    {
        QPalette p = m_projectExclude->palette();
        QColor ph = p.color(QPalette::Text);
        ph.setAlphaF(0.45);
        p.setColor(QPalette::PlaceholderText, ph);
        m_projectExclude->setPalette(p);
    }
    auto *project = new QVBoxLayout;
    project->addWidget(new QLabel(tr("Hidden files and folders (one pattern per line, .gitignore style)")));
    project->addWidget(m_projectExclude);
    // Modo desempenho: desliga os recursos caros (padrão: automático).
    m_performanceMode = new QComboBox;
    m_performanceMode->addItem(tr("Off"), 0);
    m_performanceMode->addItem(tr("Automatic (large files)"), 1);
    m_performanceMode->addItem(tr("Always"), 2);
    m_performanceMode->setToolTip(tr("Turns off syntax highlighting, code folding, the minimap, wrapped-line "
                                     "indent, indent guides and occurrence highlighting. Automatic decides when "
                                     "a file is opened, like VS Code; reopen the file to re-evaluate."));
    m_performanceLines = new QSpinBox;
    m_performanceLines->setRange(1000, 10000000);
    m_performanceLines->setSingleStep(5000);
    m_performanceLines->setSuffix(tr(" lines"));
    m_performanceLines->setToolTip(tr("Automatic mode turns on for files with more lines than this…"));
    m_performanceSize = new QSpinBox;
    m_performanceSize->setRange(1, 2048);
    m_performanceSize->setSuffix(tr(" MB"));
    m_performanceSize->setToolTip(tr("…or larger than this. Files with a line longer than 10,000 characters "
                                     "(minified code) also count as large."));
    auto *performance = new QFormLayout;
    performance->setLabelAlignment(Qt::AlignLeft);
    performance->setHorizontalSpacing(24);
    performance->addRow(tr("Performance mode"), m_performanceMode);
    performance->addRow(tr("Large file from"), m_performanceLines);
    performance->addRow(tr("or from"), m_performanceSize);
    connect(m_performanceMode, &QComboBox::currentIndexChanged, this, [this]() {
        const bool automatic = m_performanceMode->currentData().toInt() == 1;
        m_performanceLines->setEnabled(automatic);
        m_performanceSize->setEnabled(automatic);
    });

    auto *layout = new QVBoxLayout;
    layout->setSpacing(14);
    layout->addWidget(card(tr("Font"), font));
    layout->addWidget(card(tr("Display"), display));
    layout->addWidget(card(tr("Features"), typing));
    layout->addWidget(card(tr("Project"), project));
    layout->addWidget(card(tr("Performance"), performance));
    return makePage(tr("Editor"), QString(), layout);
}

QWidget *SettingsDialog::buildSymbolsPage()
{
    m_prettySymbols = new QCheckBox(tr("Display sequences as symbols (the file text is not changed)"));

    m_symbolsTable = new QTableWidget(0, 3);
    m_symbolsTable->setObjectName(QStringLiteral("LanguageTable"));
    m_symbolsTable->setHorizontalHeaderLabels({tr("On"), tr("Sequence"), tr("Symbol")});
    m_symbolsTable->verticalHeader()->hide();
    m_symbolsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_symbolsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_symbolsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_symbolsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_symbolsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_symbolsTable->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                                    | QAbstractItemView::AnyKeyPressed);
    m_symbolsTable->setShowGrid(false);
    m_symbolsTable->setAlternatingRowColors(true);
    m_symbolsTable->setEnabled(m_prettySymbols->isChecked());
    connect(m_prettySymbols, &QCheckBox::toggled, m_symbolsTable, &QWidget::setEnabled);

    auto *add = new QPushButton(tr("Add Symbol"));
    auto *remove = new QPushButton(tr("Remove"));
    auto *restore = new QPushButton(tr("Restore Defaults"));
    for (QPushButton *b : {add, remove, restore})
        b->setAutoDefault(false);
    remove->setObjectName(QStringLiteral("Danger"));
    connect(add, &QPushButton::clicked, this, [this]() {
        addSymbolRow({QStringLiteral("<>"), QString::fromUtf8("≠"), true});
        m_symbolsTable->setCurrentCell(m_symbolsTable->rowCount() - 1, 1);
        m_symbolsTable->editItem(m_symbolsTable->item(m_symbolsTable->rowCount() - 1, 1));
    });
    connect(remove, &QPushButton::clicked, this, [this]() {
        if (m_symbolsTable->currentRow() >= 0)
            m_symbolsTable->removeRow(m_symbolsTable->currentRow());
    });
    connect(restore, &QPushButton::clicked, this, [this]() {
        m_symbolsTable->setRowCount(0);
        for (const SymbolRule &r : AppSettings::defaultSymbols())
            addSymbolRow(r);
    });

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(add);
    buttons->addWidget(restore);
    buttons->addStretch(1);
    buttons->addWidget(remove);

    auto *box = new QVBoxLayout;
    box->addWidget(m_prettySymbols);
    box->addWidget(m_symbolsTable, 1);
    box->addLayout(buttons);

    auto *layout = new QVBoxLayout;
    layout->addWidget(card(QString(), box), 1);
    return makePage(tr("Symbols"),
                    tr("Show typed sequences as symbols without changing the file: for example “<=” as ≤, “->” as "
                       "→. Off by default. The sequence under the cursor is shown as typed so you can edit it. "
                       "Double-click a cell to change it."),
                    layout, true);
}

void SettingsDialog::addSymbolRow(const SymbolRule &rule)
{
    const int row = m_symbolsTable->rowCount();
    m_symbolsTable->insertRow(row);
    auto *onHolder = new QWidget;
    auto *onLayout = new QHBoxLayout(onHolder);
    onLayout->setContentsMargins(0, 0, 0, 0);
    onLayout->setAlignment(Qt::AlignCenter);
    auto *on = new QCheckBox;
    on->setChecked(rule.enabled);
    onLayout->addWidget(on);
    m_symbolsTable->setCellWidget(row, 0, onHolder);
    m_symbolsTable->setItem(row, 1, new QTableWidgetItem(rule.sequence));
    auto *sym = new QTableWidgetItem(rule.symbol);
    QFont f = sym->font();
    f.setPointSize(f.pointSize() + 2);
    sym->setFont(f);
    m_symbolsTable->setItem(row, 2, sym);
}

QWidget *SettingsDialog::buildAppearancePage()
{
    m_themes = new QListWidget;
    m_themes->setObjectName(QStringLiteral("ThemeList"));
    m_themes->setViewMode(QListView::IconMode);
    m_themes->setIconSize(QSize(120, 72));
    m_themes->setGridSize(QSize(150, 110));
    m_themes->setMovement(QListView::Static);
    m_themes->setResizeMode(QListView::Adjust);
    m_themes->setMinimumHeight(240);
    m_themes->setSpacing(6);
    auto makeSlider = [](QSlider *&slider, QLabel *&label, int min, int max) {
        slider = new QSlider(Qt::Horizontal);
        slider->setRange(min / 10, max / 10);
        slider->setPageStep(1);
        slider->setTickPosition(QSlider::TicksBelow);
        label = new QLabel;
        label->setMinimumWidth(48);
        QObject::connect(slider, &QSlider::valueChanged, label,
                         [label](int v) { label->setText(QStringLiteral("%1%").arg(v * 10)); });
        auto *row = new QHBoxLayout;
        row->addWidget(slider, 1);
        row->addWidget(label);
        return row;
    };

    auto *scale = new QFormLayout;
    scale->setHorizontalSpacing(24);
    m_toolbarIconSize = new QComboBox;
    for (const auto &[label, px] : QList<QPair<QString, int>>{{tr("Small (16x16)"), 16}, {tr("Medium (22x22)"), 22},
                                                              {tr("Large (32x32)"), 32}, {tr("Huge (48x48)"), 48}})
        m_toolbarIconSize->addItem(label, px);
    m_toolbarIconSize->setToolTip(tr("More options: right-click the toolbar"));
    scale->addRow(tr("Toolbar icons"), m_toolbarIconSize);
    scale->addRow(tr("Interface"), makeSlider(m_uiScale, m_uiScaleLabel, 80, 200));
    m_minimapWidth = new QSpinBox;
    m_minimapWidth->setRange(20, 400);
    m_minimapWidth->setSuffix(tr(" px"));
    m_minimapWidth->setToolTip(tr("Width of the code minimap (View ▸ Show Minimap)"));
    scale->addRow(tr("Minimap width"), m_minimapWidth);

    m_uiLanguage = new QComboBox;
    m_uiLanguage->addItem(tr("Automatic (system language)"), QStringLiteral("auto"));
    m_uiLanguage->addItem(QStringLiteral("English"), QStringLiteral("en"));
    m_uiLanguage->addItem(QStringLiteral("Português (Brasil)"), QStringLiteral("pt_BR"));
    auto *languageForm = new QFormLayout;
    languageForm->setHorizontalSpacing(24);
    languageForm->addRow(tr("Interface language"), m_uiLanguage);

    auto *customize = new QPushButton(tr("Customize…"));
    customize->setAutoDefault(false);
    customize->setToolTip(tr("Create your own themes or change the colors of the built-in ones"));
    connect(customize, &QPushButton::clicked, this, [this]() {
        ThemeEditor editor(m_userThemes, currentThemeId(), m_theme, this);
        if (editor.exec() == QDialog::Accepted) {
            m_userThemes = editor.userThemes();
            rebuildThemeList(editor.selectedId());
        }
    });
    auto *customizeRow = new QHBoxLayout;
    auto *customizeHint = new QLabel(tr("✦ your themes   ✎ customized built-in themes"));
    customizeHint->setObjectName(QStringLiteral("Hint"));
    customizeRow->addWidget(customizeHint, 1);
    customizeRow->addWidget(customize);

    // Escuro / Claro: filtra a grade e troca o tema pelo seu par.
    m_modeDark = new QPushButton(tr("Dark"));
    m_modeLight = new QPushButton(tr("Light"));
    m_modeDark->setObjectName(QStringLiteral("SegmentLeft"));
    m_modeLight->setObjectName(QStringLiteral("SegmentRight"));
    for (QPushButton *b : {m_modeDark, m_modeLight}) {
        b->setCheckable(true);
        b->setAutoDefault(false);
    }
    m_modeDark->setIcon(Icons::icon(Icons::Moon, m_theme.textSecondary, 16));
    m_modeLight->setIcon(Icons::icon(Icons::Sun, m_theme.textSecondary, 16));
    connect(m_modeDark, &QPushButton::clicked, this, [this]() { setMode(true); });
    connect(m_modeLight, &QPushButton::clicked, this, [this]() { setMode(false); });
    m_followSystem = new QCheckBox(tr("Follow the system"));
    m_followSystem->setToolTip(tr("Use the light or dark variant of the chosen theme according to the desktop, "
                                  "switching automatically when it changes"));
    auto *modeRow = new QHBoxLayout;
    modeRow->setSpacing(0);
    modeRow->addWidget(m_modeDark);
    modeRow->addWidget(m_modeLight);
    modeRow->addSpacing(18);
    modeRow->addWidget(m_followSystem);
    modeRow->addStretch(1);

    auto *themeBox = new QVBoxLayout;
    themeBox->addLayout(modeRow);
    themeBox->addWidget(m_themes, 1);
    themeBox->addLayout(customizeRow);

    auto *layout = new QVBoxLayout;
    layout->setSpacing(14);
    layout->addWidget(card(tr("Theme"), themeBox), 1);
    layout->addWidget(card(tr("Scale"), scale));
    layout->addWidget(card(tr("Language"), languageForm));
    return makePage(tr("Appearance"), tr("The theme colors the interface, the editor and the terminal."), layout, true);
}

QWidget *SettingsDialog::buildTerminalPage()
{
    m_terminalFont = new QFontComboBox;
    m_terminalFont->setFontFilters(QFontComboBox::MonospacedFonts);
    m_terminalFontSize = new QSpinBox;
    m_terminalFontSize->setRange(6, 48);
    m_terminalFontSize->setSuffix(QStringLiteral(" pt"));
    m_shell = new QComboBox;
    m_shell->setEditable(true);
    m_shell->addItem(tr("Default ($SHELL)"), QString());
    for (const QString &s : availableShells())
        m_shell->addItem(s, s);
    m_terminalBlink = new QCheckBox(tr("Blinking cursor"));

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(24);
    form->addRow(tr("Font"), m_terminalFont);
    form->addRow(tr("Size"), m_terminalFontSize);
    form->addRow(tr("Shell"), m_shell);
    form->addRow(QString(), m_terminalBlink);
    m_runFocus = new QComboBox;
    m_runFocus->addItem(tr("Terminal only when input is needed"), 2);
    m_runFocus->addItem(tr("Terminal (for programs that read input)"), 0);
    m_runFocus->addItem(tr("Editor"), 1);
    m_runFocus->setToolTip(tr("Interactive runs always focus the terminal. Otherwise the editor keeps the "
                              "focus until the program waits for keyboard input."));
    form->addRow(tr("Focus on run"), m_runFocus);

    m_askRunScope = new QCheckBox(tr("Ask whether to run the project or only the file"));
    m_askRunScope->setToolTip(tr("Only in a folder with a build system (Make, CMake…). When off (the "
                                 "default), Run (F5) follows the build system: it builds the project if one "
                                 "is detected, otherwise it compiles the file (using the main file). "
                                 "Run Project is always on F4."));
    form->addRow(QString(), m_askRunScope);

    m_terminalTransparency = new QSlider(Qt::Horizontal);
    m_terminalTransparency->setRange(0, 90);
    m_terminalTransparency->setSingleStep(5);
    m_terminalTransparency->setPageStep(10);
    m_terminalTransparencyLabel = new QLabel;
    m_terminalTransparencyLabel->setMinimumWidth(48);
    connect(m_terminalTransparency, &QSlider::valueChanged, this, [this](int v) {
        m_terminalTransparencyLabel->setText(v == 0 ? tr("Off") : QStringLiteral("%1%").arg(v));
    });
    auto *transparencyRow = new QHBoxLayout;
    transparencyRow->addWidget(m_terminalTransparency, 1);
    transparencyRow->addWidget(m_terminalTransparencyLabel);
    form->addRow(tr("Transparency"), transparencyRow);

    // Também no botão direito do terminal ▸ Configurar.
    m_terminalScheme = new QComboBox;
    m_terminalScheme->addItem(tr("Follow the theme"), QString());
    for (const QString &name : TerminalDock::colorSchemes())
        m_terminalScheme->addItem(name, name);
    form->addRow(tr("Color scheme"), m_terminalScheme);
    m_terminalCursorShape = new QComboBox;
    m_terminalCursorShape->addItem(tr("Block"), 0);
    m_terminalCursorShape->addItem(tr("Underline"), 1);
    m_terminalCursorShape->addItem(tr("I-Beam"), 2);
    form->addRow(tr("Cursor shape"), m_terminalCursorShape);
    m_terminalHistory = new QComboBox;
    for (int lines : {1000, 10000, 50000, 100000})
        m_terminalHistory->addItem(tr("%L1 lines").arg(lines), lines);
    m_terminalHistory->addItem(tr("Unlimited"), -1);
    form->addRow(tr("History"), m_terminalHistory);
    m_terminalScrollbar = new QComboBox;
    m_terminalScrollbar->addItem(tr("Right"), 2);
    m_terminalScrollbar->addItem(tr("Left"), 1);
    m_terminalScrollbar->addItem(tr("Hidden"), 0);
    form->addRow(tr("Scrollbar"), m_terminalScrollbar);

    auto *hint = new QLabel(tr("Move the terminal to the left, top, right or bottom with the ▥ button on its "
                               "title bar, or drag it by the title. Typing “exit” starts a new shell.<br><br>"
                               "Transparency applies to the detached terminal (❐ button): the desktop shows "
                               "through it. Docked, the terminal stays opaque."));
    hint->setObjectName(QStringLiteral("Hint"));
    hint->setWordWrap(true);
    auto *tips = new QVBoxLayout;
    tips->addWidget(hint);

    auto *layout = new QVBoxLayout;
    layout->setSpacing(14);
    layout->addWidget(card(QString(), form));
    layout->addWidget(card(tr("Tip"), tips));
    return makePage(tr("Terminal"), QString(), layout);
}

QWidget *SettingsDialog::buildPreviewPage()
{
    m_previewCommand = new QLineEdit;
    m_previewCommand->setPlaceholderText(tr("Built-in server (leave empty), or e.g.  php -S {host}:{port}"));
    m_previewHost = new QLineEdit;
    m_previewPort = new QSpinBox;
    m_previewPort->setRange(1, 65535);
    m_previewBrowser = new QComboBox;
    m_previewBrowser->addItem(tr("System default"), QString());
    static const QList<QPair<QString, QString>> known{
        {QStringLiteral("firefox"), QStringLiteral("Firefox")},
        {QStringLiteral("chromium"), QStringLiteral("Chromium")},
        {QStringLiteral("chromium-browser"), QStringLiteral("Chromium")},
        {QStringLiteral("google-chrome"), QStringLiteral("Google Chrome")},
        {QStringLiteral("google-chrome-stable"), QStringLiteral("Google Chrome")},
        {QStringLiteral("brave-browser"), QStringLiteral("Brave")},
        {QStringLiteral("microsoft-edge"), QStringLiteral("Microsoft Edge")},
        {QStringLiteral("opera"), QStringLiteral("Opera")},
        {QStringLiteral("vivaldi"), QStringLiteral("Vivaldi")},
        {QStringLiteral("epiphany"), QStringLiteral("GNOME Web")},
        {QStringLiteral("falkon"), QStringLiteral("Falkon")},
        {QStringLiteral("konqueror"), QStringLiteral("Konqueror")},
    };
    QSet<QString> seen;
    for (const auto &b : known) {
        if (seen.contains(b.second) || QStandardPaths::findExecutable(b.first).isEmpty())
            continue;
        seen.insert(b.second);
        m_previewBrowser->addItem(b.second, b.first);
    }
    m_previewReload = new QComboBox;
    m_previewReload->addItem(tr("On all changes in the editor"), 1);
    m_previewReload->addItem(tr("Never"), 0);
    m_previewReload->addItem(tr("Every N seconds"), 2);
    m_previewInterval = new QSpinBox;
    m_previewInterval->setRange(1, 3600);
    m_previewInterval->setSuffix(tr(" s"));
    m_previewDebounce = new QSpinBox;
    m_previewDebounce->setRange(50, 5000);
    m_previewDebounce->setSuffix(tr(" ms"));
    m_previewDebounce->setToolTip(tr("How long to wait after the last keystroke before reloading (debounce)."));
    auto updateReloadWidgets = [this]() {
        const int mode = m_previewReload->currentData().toInt();
        m_previewInterval->setEnabled(mode == 2);
        m_previewDebounce->setEnabled(mode == 1);
    };
    connect(m_previewReload, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [updateReloadWidgets]() { updateReloadWidgets(); });

    m_previewHint = new QLabel;
    m_previewHint->setWordWrap(true);
    m_previewHint->setObjectName(QStringLiteral("EmptyHint"));
    // Aviso dinâmico de qual servidor está em uso + desabilita host/port quando o
    // comando já traz o próprio endereço (sem {host}/{port}).
    static const QRegularExpression cmdAddr(QStringLiteral("(\\[[^\\]]+\\]|[A-Za-z0-9_.-]+)?:(\\d{2,5})(?!\\d)"));
    auto updateHint = [this]() {
        const QString cmd = m_previewCommand->text().trimmed();
        if (cmd.isEmpty()) {
            m_previewHint->setText(tr("Default: built-in live-preview server. The browser opens at the "
                                      "host and port above, with live reload."));
            return;
        }
        // Se o comando traz host:porta, é esse o endereço aberto (o backend roda
        // numa porta interna); senão, abre no Host/porta acima.
        const auto m = cmdAddr.match(cmd);
        if (m.hasMatch() && !cmd.contains(QLatin1String("{port}"))) {
            QString h = m.captured(1);
            if (h.isEmpty() || h == QLatin1String("0.0.0.0"))
                h = QStringLiteral("127.0.0.1");
            m_previewHint->setText(tr("Backend: %1. The preview opens at %2:%3 (from the command) with live "
                                      "reload; the Host/port above is used only when the command has no port.")
                                       .arg(cmd, h, m.captured(2)));
        } else {
            m_previewHint->setText(tr("Backend: %1. Slayer serves at the host and port above and forwards "
                                      "to it, adding live reload.").arg(cmd));
        }
    };
    connect(m_previewCommand, &QLineEdit::textChanged, this, [updateHint]() { updateHint(); });
    updateHint();

    auto *server = new QFormLayout;
    server->setHorizontalSpacing(24);
    server->addRow(tr("Server command"), m_previewCommand);
    server->addRow(QString(), m_previewHint);
    auto *hp = new QHBoxLayout;
    hp->addWidget(m_previewHost, 1);
    hp->addWidget(new QLabel(QStringLiteral(":")));
    hp->addWidget(m_previewPort);
    // Porta aleatória: o sistema escolhe uma livre (útil se a porta fixa estiver ocupada).
    m_previewRandomPort = new QCheckBox(tr("Random port"));
    m_previewRandomPort->setToolTip(tr("Let the system pick a free port each time instead of the port above"));
    connect(m_previewRandomPort, &QCheckBox::toggled, m_previewPort, &QWidget::setDisabled);
    hp->addWidget(m_previewRandomPort);
    server->addRow(tr("Host / port"), hp);
    server->addRow(tr("Browser"), m_previewBrowser);
    m_previewCoi = new QCheckBox(tr("Cross-origin isolation (COOP/COEP)"));
    m_previewCoi->setToolTip(tr("Send the headers that enable SharedArrayBuffer — needed by in-browser "
                                "WASM apps that use threads (C/Python compilers, some games). May block "
                                "cross-origin resources that lack CORP/CORS."));
    server->addRow(QString(), m_previewCoi);

    auto *reload = new QFormLayout;
    reload->setHorizontalSpacing(24);
    reload->addRow(tr("Live reload"), m_previewReload);
    reload->addRow(tr("Debounce delay"), m_previewDebounce);
    reload->addRow(tr("Interval"), m_previewInterval);

    // Pastas que podem virar a raiz do site (o servidor publica a raiz inteira).
    m_previewAllowed = new QPlainTextEdit;
    m_previewAllowed->setPlaceholderText(tr("Empty: any folder (the root may go up to /)\n"
                                            "e.g. ~/www\n/media"));
    m_previewAllowed->setToolTip(tr("When the page uses absolute paths (/css/…), the preview serves the folder "
                                    "that contains them — everything inside it is readable by the page's "
                                    "JavaScript. List folders (one per line, ~/ = home) to keep the root inside "
                                    "them; pages outside every listed folder are not previewed."));
    m_previewAllowed->setFixedHeight(90);
    auto *access = new QVBoxLayout;
    access->addWidget(new QLabel(tr("Allowed site folders (one per line; empty = no restriction)")));
    access->addWidget(m_previewAllowed);

    auto *layout = new QVBoxLayout;
    layout->setSpacing(14);
    layout->addWidget(card(tr("Server"), server));
    layout->addWidget(card(tr("Live reload"), reload));
    layout->addWidget(card(tr("Access"), access));
    return makePage(tr("Preview"),
                    tr("Run opens HTML in the browser. Leave the server command empty to use the "
                       "built-in live-preview server (best for static HTML/CSS/JS); set a command "
                       "like “php -S {host}:{port}” for a backend."),
                    layout);
}

/**
 * Linguagens e servidores de linguagem numa página só: lista à esquerda,
 * detalhes da linguagem escolhida à direita (execução e LSP).
 */
QWidget *SettingsDialog::buildLanguagesPage()
{
    m_langList = new QListWidget;
    m_langList->setObjectName(QStringLiteral("ProfileList"));
    m_langList->setFixedWidth(210);
    m_langList->setIconSize(QSize(16, 16));

    auto *add = new QPushButton(tr("Add Language…"));
    m_langRemove = new QPushButton(tr("Remove"));
    m_langReset = new QPushButton(tr("Reset"));
    for (QPushButton *b : {add, m_langRemove, m_langReset})
        b->setAutoDefault(false);
    m_langRemove->setObjectName(QStringLiteral("Danger"));

    // ── Execução ──
    m_langName = new QLineEdit;
    m_langName->setPlaceholderText(tr("shown in the list, e.g. LLVM"));
    m_langTool = new QLineEdit;
    m_langFlags = new QLineEdit;
    m_langExtensions = new QLineEdit;
    m_langTool->setPlaceholderText(tr("compiler or interpreter"));
    m_langExtensions->setPlaceholderText(tr("e.g. rb, rake"));
    m_langCompiled = new QCheckBox(tr("Compiled — build to a binary (like C/C++)"));
    m_langCompiled->setToolTip(tr("Compiles into the private output folder instead of just passing the file to the tool"));
    m_langRunAfter = new QCheckBox(tr("Run after building"));
    m_langRunAfter->setToolTip(tr("Execute the compiled binary after building (off: build only)"));

    // ── Badge (ícone exibido na lista, nas abas e na barra de status) ──
    m_langBadge = new QToolButton;
    m_langBadge->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_langBadge->setPopupMode(QToolButton::InstantPopup);
    m_langBadge->setIconSize(QSize(18, 18));
    m_langBadge->setToolTip(tr("Pick a ready-made badge or an image file; the default follows the language"));
    auto *badgeMenu = new QMenu(m_langBadge);
    m_langBadge->setMenu(badgeMenu);
    // Define o badge da entrada atual e atualiza botão, lista e pré-visualização.
    auto setBadge = [this](const QString &spec) {
        if (m_currentEntry < 0 || m_currentEntry >= m_entries.size())
            return;
        m_entries[m_currentEntry].cfg.icon = spec;
        loadLanguageForm();
        if (m_currentEntry < m_langList->count()) {
            const LangEntry &e = m_entries[m_currentEntry];
            const QString iconId = e.custom ? QStringLiteral("custom:") + e.name : e.id;
            m_langList->item(m_currentEntry)->setIcon(Icons::badgeIcon(e.cfg.icon, iconId, 16));
        }
    };
    badgeMenu->addAction(tr("Default (follows the language)"), this, [setBadge]() { setBadge(QString()); });
    auto *libMenu = badgeMenu->addMenu(tr("Ready-made badges"));
    QList<Icons::Badge> badges = Icons::badgeLibrary();
    std::sort(badges.begin(), badges.end(), [](const Icons::Badge &a, const Icons::Badge &b) {
        return a.label.localeAwareCompare(b.label) < 0; // ordem alfabética
    });
    for (const Icons::Badge &b : std::as_const(badges)) {
        const QString spec = QStringLiteral("glyph:") + b.key;
        libMenu->addAction(Icons::icon(Icons::Glyph(b.glyph), b.color, 18), b.label, this,
                           [setBadge, spec]() { setBadge(spec); });
    }
    badgeMenu->addSeparator();
    badgeMenu->addAction(tr("Choose image file…"), this, [this, setBadge]() {
        const QString file = QFileDialog::getOpenFileName(
            this, tr("Choose badge image"), QString(),
            tr("Images (*.png *.svg *.svgz *.jpg *.jpeg *.webp *.ico *.xpm *.bmp)"));
        if (!file.isEmpty())
            setBadge(file);
    });

    auto *runForm = new QFormLayout;
    runForm->setHorizontalSpacing(18);
    runForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    runForm->addRow(tr("Language name"), m_langName);
    runForm->addRow(tr("Badge"), m_langBadge);
    runForm->addRow(tr("Tool"), m_langTool);
    runForm->addRow(tr("Flags"), m_langFlags);
    runForm->addRow(tr("Extensions"), m_langExtensions);
    runForm->addRow(QString(), m_langCompiled);
    runForm->addRow(QString(), m_langRunAfter);
    m_langRunHint = new QLabel;
    m_langRunHint->setObjectName(QStringLiteral("Hint"));
    m_langRunHint->setWordWrap(true);
    m_langRunHint->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_langRunHint->setTextFormat(Qt::PlainText);
    runForm->addRow(QString(), m_langRunHint);

    // ── Servidor de linguagem ──
    m_lspOn = new QCheckBox(tr("Use a language server (diagnostics and completion)"));
    m_lspCommand = new QComboBox;
    m_lspCommand->setEditable(true);
    m_lspStatus = new QLabel;
    m_lspStatus->setWordWrap(true);
    m_lspStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *lspForm = new QFormLayout;
    lspForm->setHorizontalSpacing(18);
    lspForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_lspCommand->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_lspSettings = new QPlainTextEdit;
    m_lspSettings->setFont(QFont(Icons::monoFamily()));
    m_lspSettings->setTabChangesFocus(false);
    m_lspSettings->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_lspSettings->setPlaceholderText(QStringLiteral("{\n  \n}")); // ajustado por servidor em loadLanguageForm()
    m_lspSettings->setMinimumHeight(140);
    m_lspSettingsStatus = new QLabel;
    m_lspSettingsStatus->setObjectName(QStringLiteral("Hint"));
    m_lspSettingsStatus->setWordWrap(true);
    m_lspSettingsStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lspForm->addRow(m_lspOn);
    lspForm->addRow(tr("Server"), m_lspCommand);
    lspForm->addRow(tr("Status"), m_lspStatus);
    lspForm->addRow(tr("Settings (JSON)"), m_lspSettings);
    lspForm->addRow(QString(), m_lspSettingsStatus);
    m_lspCard = card(tr("Language server (LSP)"), lspForm);

    // ── Servidor secundário (roda junto do principal; hoje só o Python o expõe) ──
    m_lspSecondaryOn = new QCheckBox(tr("Also run a secondary server (merges diagnostics and completion)"));
    m_lspSecondaryCommand = new QComboBox;
    m_lspSecondaryCommand->setEditable(true);
    m_lspSecondaryCommand->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_lspSecondarySettings = new QPlainTextEdit;
    m_lspSecondarySettings->setFont(QFont(Icons::monoFamily()));
    m_lspSecondarySettings->setTabChangesFocus(false);
    m_lspSecondarySettings->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_lspSecondarySettings->setPlaceholderText(QStringLiteral("{\n  \n}"));
    m_lspSecondarySettings->setMinimumHeight(120);
    m_lspSecondaryStatus = new QLabel;
    m_lspSecondaryStatus->setObjectName(QStringLiteral("Hint"));
    m_lspSecondaryStatus->setWordWrap(true);
    m_lspSecondaryStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *lspSecForm = new QFormLayout;
    lspSecForm->setHorizontalSpacing(18);
    lspSecForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    lspSecForm->addRow(m_lspSecondaryOn);
    lspSecForm->addRow(tr("Server"), m_lspSecondaryCommand);
    lspSecForm->addRow(tr("Settings (JSON)"), m_lspSecondarySettings);
    lspSecForm->addRow(QString(), m_lspSecondaryStatus);
    m_lspSecondaryCard = card(tr("Secondary language server"), lspSecForm);

    auto *details = new QVBoxLayout;
    details->setSpacing(12);
    details->addWidget(card(tr("Run (F5)"), runForm));
    details->addWidget(m_lspCard);
    details->addWidget(m_lspSecondaryCard);
    details->addStretch(1);

    auto *listBox = new QVBoxLayout;
    listBox->addWidget(m_langList, 1);
    auto *listButtons = new QHBoxLayout;
    listButtons->addWidget(add);
    listBox->addLayout(listButtons);
    auto *detailButtons = new QHBoxLayout;
    detailButtons->addStretch(1);
    detailButtons->addWidget(m_langReset);
    detailButtons->addWidget(m_langRemove);
    details->addLayout(detailButtons);

    auto *row = new QHBoxLayout;
    row->setSpacing(14);
    row->addLayout(listBox);
    row->addLayout(details, 1);

    m_missingLanguages = new QLabel;
    m_missingLanguages->setObjectName(QStringLiteral("Hint"));
    m_missingLanguages->setWordWrap(true);

    auto *layout = new QVBoxLayout;
    layout->addLayout(row, 1);
    layout->addWidget(m_missingLanguages);

    connect(m_langList, &QListWidget::currentRowChanged, this, [this](int r) {
        storeLanguageForm();
        m_currentEntry = r;
        loadLanguageForm();
    });
    // O que se digita vai para a entrada atual na hora (lista e status refletem).
    for (QLineEdit *e : {m_langTool, m_langFlags, m_langExtensions})
        connect(e, &QLineEdit::textEdited, this, [this]() { storeLanguageForm(); updateLanguageStatus(); });
    // Nome: atualiza também o texto do item na lista.
    connect(m_langName, &QLineEdit::textEdited, this, [this]() {
        storeLanguageForm();
        if (m_currentEntry >= 0 && m_currentEntry < m_langList->count())
            m_langList->item(m_currentEntry)->setText(m_entries[m_currentEntry].name);
        updateLanguageStatus();
    });
    for (QCheckBox *cb : {m_langCompiled, m_langRunAfter})
        connect(cb, &QCheckBox::toggled, this, [this]() {
            if (!m_loadingLanguage) {
                storeLanguageForm();
                updateLanguageStatus();
                loadLanguageForm(); // reavalia visibilidade (run-after depende de compiled)
            }
        });
    connect(m_lspOn, &QCheckBox::toggled, this, [this]() { storeLanguageForm(); updateLanguageStatus(); });
    connect(m_lspSettings, &QPlainTextEdit::textChanged, this, [this]() {
        if (!m_loadingLanguage) {
            storeLanguageForm();
            updateLspSettingsStatus();
        }
    });
    connect(m_lspCommand, &QComboBox::currentTextChanged, this, [this]() {
        updateLspSettingsPlaceholder(); // exemplo acompanha o servidor, mesmo durante a carga
        if (!m_loadingLanguage) {
            storeLanguageForm();
            updateLanguageStatus();
        }
    });
    // Servidor secundário: mesmos gatilhos do principal.
    connect(m_lspSecondaryOn, &QCheckBox::toggled, this, [this]() {
        if (!m_loadingLanguage) {
            storeLanguageForm();
            updateLanguageStatus();
            updateLspSettingsStatus();
        }
    });
    connect(m_lspSecondaryCommand, &QComboBox::currentTextChanged, this, [this]() {
        updateLspSettingsPlaceholder();
        if (!m_loadingLanguage) {
            storeLanguageForm();
            updateLanguageStatus();
        }
    });
    connect(m_lspSecondarySettings, &QPlainTextEdit::textChanged, this, [this]() {
        if (!m_loadingLanguage) {
            storeLanguageForm();
            updateLspSettingsStatus();
        }
    });

    connect(add, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString tool = QInputDialog::getText(
            this, tr("Add Language"),
            tr("Interpreter or compiler (e.g. ruby, lua, perl, php, Rscript):"), QLineEdit::Normal, QString(), &ok)
                                 .trimmed();
        if (!ok || tool.isEmpty())
            return;
        const QString ext = QInputDialog::getText(this, tr("Add Language"), tr("File extensions (e.g. rb):"),
                                                  QLineEdit::Normal, QString(), &ok)
                                .trimmed();
        if (!ok)
            return;
        storeLanguageForm();
        m_entries.append({QString(), tool, true, false, {tool, QString(), ext}, {}});
        sortLanguageEntries(); // mantém a ordem alfabética
        int newRow = 0;        // seleciona a linguagem recém-adicionada no seu lugar ordenado
        for (int i = 0; i < m_entries.size(); ++i)
            if (m_entries[i].custom && m_entries[i].name == tool) { newRow = i; break; }
        refreshLanguageList(newRow);
    });
    connect(m_langRemove, &QPushButton::clicked, this, [this]() {
        if (m_currentEntry < 0 || !m_entries[m_currentEntry].custom)
            return;
        m_entries.removeAt(m_currentEntry);
        m_currentEntry = -1;
        refreshLanguageList(0);
    });
    connect(m_langReset, &QPushButton::clicked, this, [this]() {
        if (m_currentEntry < 0 || m_entries[m_currentEntry].custom)
            return;
        LangEntry &e = m_entries[m_currentEntry];
        e.cfg = AppSettings::defaultLanguageConfig(e.id);
        e.name = Language::byId(e.id).displayName; // volta ao nome do catálogo
        e.lsp = LspConfig();
        loadLanguageForm();
    });

    return makePage(tr("Languages"),
                    tr("Languages found on this system. Run (F5) saves the file and runs “tool flags file” in the "
                       "terminal (C, C++, Rust… are compiled into a private folder first; for C and C++ the sibling "
                       "source files in the folder without their own main() are compiled together, so multi-file "
                       "programs link without a Makefile). The language server adds diagnostics, completion, go to "
                       "definition and hover; turn all servers off in Settings → Editor."),
                    layout, true);
}

void SettingsDialog::sortLanguageEntries()
{
    std::sort(m_entries.begin(), m_entries.end(), [](const LangEntry &a, const LangEntry &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
}

void SettingsDialog::refreshLanguageList(int select)
{
    const QSignalBlocker blocker(m_langList);
    m_langList->clear();
    for (const LangEntry &e : std::as_const(m_entries)) {
        const QString iconId = e.custom ? QStringLiteral("custom:") + e.name : e.id;
        auto *item = new QListWidgetItem(Icons::badgeIcon(e.cfg.icon, iconId, 16), e.name);
        // Indicador do LSP: ● ativo e instalado, ○ ativo mas não encontrado.
        const QString cmd = effectiveLspCommand(e);
        if (!e.custom && e.lsp.enabled && !cmd.isEmpty())
            item->setText(e.name + (LspManager::isInstalled(cmd) ? QStringLiteral("   ●") : QStringLiteral("   ○")));
        m_langList->addItem(item);
    }
    m_currentEntry = qBound(-1, select, int(m_entries.size()) - 1);
    m_langList->setCurrentRow(m_currentEntry);
    loadLanguageForm();
}

QString SettingsDialog::effectiveLspCommand(const LangEntry &e) const
{
    if (!e.lsp.command.trimmed().isEmpty())
        return e.lsp.command.trimmed();
    const QList<LspPreset> presets = LspManager::presets(e.id);
    return presets.isEmpty() ? QString() : presets.first().command;
}

void SettingsDialog::loadLanguageForm()
{
    const bool has = m_currentEntry >= 0 && m_currentEntry < m_entries.size();
    for (QWidget *w : std::initializer_list<QWidget *>{m_langName, m_langTool, m_langFlags, m_langExtensions,
                                                       m_lspCard, m_langReset, m_langRemove, m_langCompiled,
                                                       m_langRunAfter, m_langBadge})
        w->setEnabled(has);
    if (!has)
        return;
    m_loadingLanguage = true;
    const LangEntry &e = m_entries[m_currentEntry];
    m_langName->setText(e.name);
    m_langTool->setText(e.cfg.tool);
    m_langFlags->setText(e.cfg.flags);
    m_langExtensions->setText(e.cfg.extensions);
    m_langReset->setVisible(!e.custom);
    m_langRemove->setVisible(e.custom);
    // Nome exibido: editável em todas as linguagens (embutidas e personalizadas).
    m_langName->setVisible(true);
    // "Compilada" só nas personalizadas (as embutidas já têm o comando certo).
    m_langCompiled->setVisible(e.custom);
    m_langCompiled->setChecked(e.compiled);
    // "Executar após compilar": para toda linguagem compilada (embutida ou
    // personalizada marcada como compilada).
    const bool compiled = e.custom ? e.compiled : Language::byId(e.id).isCompiled();
    m_langRunAfter->setVisible(compiled);
    m_langRunAfter->setChecked(e.cfg.runAfterBuild);
    // Badge atual no botão: ícone resolvido + rótulo (padrão / biblioteca / arquivo).
    const QString iconId = e.custom ? QStringLiteral("custom:") + e.name : e.id;
    m_langBadge->setIcon(Icons::badgeIcon(e.cfg.icon, iconId, 18));
    m_langBadge->setText(badgeLabel(e.cfg.icon));

    const QList<LspPreset> presets = e.custom ? QList<LspPreset>() : LspManager::presets(e.id);
    m_lspCard->setVisible(!presets.isEmpty());
    m_lspCommand->clear();
    // Mostra só o nome do servidor (ex.: "clangd"); o comando real fica no dado
    // do item. Um comando próprio (digitado) aparece como o texto completo.
    for (const LspPreset &p : presets)
        m_lspCommand->addItem(p.name, p.command);
    m_lspOn->setChecked(e.lsp.enabled);
    m_lspSettings->setPlainText(e.lsp.settingsJson);
    const QString cmd = effectiveLspCommand(e);
    const int idx = m_lspCommand->findData(cmd);
    if (idx >= 0)
        m_lspCommand->setCurrentIndex(idx);
    else
        m_lspCommand->setEditText(cmd);

    // Servidor secundário: só o Python o expõe, e só quando há 2+ servidores.
    const bool secondarySupported = (e.id == QLatin1String("python")) && presets.size() >= 2;
    m_lspSecondaryCard->setVisible(secondarySupported);
    if (secondarySupported) {
        m_lspSecondaryCommand->clear();
        for (const LspPreset &p : presets)
            m_lspSecondaryCommand->addItem(p.name, p.command);
        m_lspSecondaryOn->setChecked(e.lsp.secondaryEnabled);
        m_lspSecondarySettings->setPlainText(e.lsp.secondarySettingsJson);
        // Comando do secundário: o salvo ou, se vazio, o complementar ao principal.
        QString sec = e.lsp.secondaryCommand.trimmed();
        if (sec.isEmpty()) {
            for (const LspPreset &p : presets)
                if (p.command != cmd) { sec = p.command; break; }
        }
        const int si = m_lspSecondaryCommand->findData(sec);
        if (si >= 0)
            m_lspSecondaryCommand->setCurrentIndex(si);
        else
            m_lspSecondaryCommand->setEditText(sec);
        m_lspSecondaryCommand->setEnabled(e.lsp.secondaryEnabled);
        m_lspSecondarySettings->setEnabled(e.lsp.secondaryEnabled);
    }

    updateLspSettingsPlaceholder(); // exemplo do servidor desta linguagem
    m_loadingLanguage = false;
    updateLanguageStatus();
    updateLspSettingsStatus();
}

void SettingsDialog::updateLspSettingsPlaceholder()
{
    // Comando do servidor atualmente selecionado (dado do item, ou texto digitado).
    const int idx = m_lspCommand->currentIndex();
    const QString cmd = (idx >= 0 && m_lspCommand->itemText(idx) == m_lspCommand->currentText())
                            ? m_lspCommand->itemData(idx).toString()
                            : m_lspCommand->currentText().trimmed();
    const QString example = LspManager::settingsExample(cmd);
    m_lspSettings->setPlaceholderText(example.isEmpty() ? QStringLiteral("{\n  \n}") : example);

    if (m_lspSecondaryCard && m_lspSecondaryCard->isVisible()) {
        const int si = m_lspSecondaryCommand->currentIndex();
        const QString sc = (si >= 0 && m_lspSecondaryCommand->itemText(si) == m_lspSecondaryCommand->currentText())
                               ? m_lspSecondaryCommand->itemData(si).toString()
                               : m_lspSecondaryCommand->currentText().trimmed();
        const QString ex2 = LspManager::settingsExample(sc);
        m_lspSecondarySettings->setPlaceholderText(ex2.isEmpty() ? QStringLiteral("{\n  \n}") : ex2);
    }
}

void SettingsDialog::showLanguageServer(const QString &languageId)
{
    if (m_langPageIndex >= 0)
        m_nav->setCurrentRow(m_langPageIndex); // página Linguagens (não Preview)
    // Seleciona a linguagem do documento ativo: a seleção dispara loadLanguageForm,
    // que revela o cartão do servidor de linguagem (com o campo Settings JSON).
    for (int i = 0; i < m_entries.size(); ++i) {
        if (!m_entries[i].custom && m_entries[i].id == languageId) {
            m_langList->setCurrentRow(i);
            break;
        }
    }
}

QString SettingsDialog::badgeLabel(const QString &spec) const
{
    if (spec.isEmpty())
        return tr("Default");
    if (spec.startsWith(QLatin1String("glyph:"))) {
        const QString key = spec.mid(6);
        for (const Icons::Badge &b : Icons::badgeLibrary())
            if (b.key == key)
                return b.label;
        return tr("Default");
    }
    return QFileInfo(spec).fileName(); // arquivo de imagem
}

/** Grava o formulário na entrada atual. */
void SettingsDialog::storeLanguageForm()
{
    if (m_loadingLanguage || m_currentEntry < 0 || m_currentEntry >= m_entries.size())
        return;
    LangEntry &e = m_entries[m_currentEntry];
    const QString badge = e.cfg.icon; // o badge vem do menu próprio, não dos campos de texto
    e.cfg = {m_langTool->text().trimmed(), m_langFlags->text().trimmed(), m_langExtensions->text().trimmed(),
             m_langRunAfter->isChecked()};
    e.cfg.icon = badge;
    e.compiled = m_langCompiled->isChecked();
    if (e.custom) {
        const QString typed = m_langName->text().trimmed();
        e.name = !typed.isEmpty() ? typed : (e.cfg.tool.isEmpty() ? e.name : e.cfg.tool);
    } else {
        // Embutida: guarda só a diferença; nome igual ao do catálogo = padrão (sem override).
        const QString typed = m_langName->text().trimmed();
        const QString def = Language::byId(e.id).displayName;
        e.cfg.displayName = (typed.isEmpty() || typed == def) ? QString() : typed;
        e.name = typed.isEmpty() ? def : typed;
    }
    e.lsp.enabled = m_lspOn->isChecked();
    // Item da lista guarda o comando; texto digitado vale como comando próprio.
    const int idx = m_lspCommand->currentIndex();
    QString cmd = (idx >= 0 && m_lspCommand->itemText(idx) == m_lspCommand->currentText())
                      ? m_lspCommand->itemData(idx).toString()
                      : m_lspCommand->currentText().trimmed();
    const QList<LspPreset> presets = LspManager::presets(e.id);
    if (!presets.isEmpty() && cmd == presets.first().command)
        cmd.clear(); // padrão: acompanha mudanças futuras do preset
    e.lsp.command = cmd;
    e.lsp.settingsJson = m_lspSettings->toPlainText();

    // Servidor secundário (só o Python o expõe hoje).
    if (m_lspSecondaryCard->isVisible()) {
        e.lsp.secondaryEnabled = m_lspSecondaryOn->isChecked();
        const int si = m_lspSecondaryCommand->currentIndex();
        e.lsp.secondaryCommand = (si >= 0 && m_lspSecondaryCommand->itemText(si) == m_lspSecondaryCommand->currentText())
                                     ? m_lspSecondaryCommand->itemData(si).toString()
                                     : m_lspSecondaryCommand->currentText().trimmed();
        e.lsp.secondarySettingsJson = m_lspSecondarySettings->toPlainText();
    }
}

void SettingsDialog::updateLspSettingsStatus()
{
    auto validate = [this](const QString &text, QLabel *status) {
        const QString raw = text.trimmed();
        if (raw.isEmpty()) {
            status->setText(tr("Optional: paste the server configuration as JSON "
                               "(e.g. {\"gopls\": {…}}). It is sent to the language server."));
            status->setStyleSheet(QString());
            return;
        }
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString why = doc.isObject() || err.error == QJsonParseError::NoError
                                    ? tr("must be a JSON object")
                                    : err.errorString();
            status->setText(tr("Invalid JSON: %1").arg(why));
            status->setStyleSheet(QStringLiteral("color: #f38ba8;"));
        } else {
            status->setText(tr("Valid JSON"));
            status->setStyleSheet(QStringLiteral("color: #a6e3a1;"));
        }
    };
    validate(m_lspSettings->toPlainText(), m_lspSettingsStatus);
    if (m_lspSecondaryCard && m_lspSecondaryCard->isVisible())
        validate(m_lspSecondarySettings->toPlainText(), m_lspSecondaryStatus);
}

void SettingsDialog::updateLanguageStatus()
{
    if (m_currentEntry < 0 || m_currentEntry >= m_entries.size())
        return;
    const LangEntry &e = m_entries[m_currentEntry];
    // Comando de execução resultante, para conferência.
    const Language lang = e.custom ? Language::custom(e.name, Language::splitExtensions(e.cfg.extensions), e.compiled)
                                   : Language::byId(e.id);
    const QString example = Language::splitExtensions(e.cfg.extensions).value(0, QStringLiteral("txt"));
    QString hint = tr("Runs: %1")
                       .arg(lang.commandFor(QStringLiteral("/dir/file.") + example, e.cfg.tool, e.cfg.flags,
                                            false, e.cfg.runAfterBuild));
    // Como cada linguagem lida com um programa repartido em vários arquivos da
    // mesma pasta (o exemplo acima, numa pasta fictícia, mostra só um arquivo).
    QString multiFile;
    if (e.id == QLatin1String("c") || e.id == QLatin1String("cpp"))
        multiFile = tr("The other source files in the same folder that have no main() of their own are compiled "
                       "together, so a program split across files (a module and its .h header) links without a "
                       "Makefile.");
    else if (e.id == QLatin1String("rust"))
        multiFile = tr("rustc compiles the modules this file declares with “mod” (helper.rs, …), so a multi-file "
                       "crate builds from its root file.");
    else if (e.id == QLatin1String("python") || e.id == QLatin1String("javascript")
             || e.id == QLatin1String("ruby") || e.id == QLatin1String("perl")
             || e.id == QLatin1String("lua") || e.id == QLatin1String("php"))
        multiFile = tr("The other files in the same folder are available as modules (import/require), resolved "
                       "from this file’s location.");
    if (!multiFile.isEmpty())
        hint += QLatin1Char('\n') + multiFile;
    m_langRunHint->setText(hint);

    const QString cmd = effectiveLspCommand(e);
    m_lspCommand->setEnabled(e.lsp.enabled);
    // O JSON permanece editável mesmo com o servidor desligado, para o usuário
    // preparar a configuração antes de ligá-lo.
    if (!e.lsp.enabled) {
        m_lspStatus->setText(tr("Off"));
        m_lspStatus->setStyleSheet(QString());
    } else if (LspManager::isInstalled(cmd)) {
        m_lspStatus->setText(tr("Installed"));
        m_lspStatus->setStyleSheet(QStringLiteral("color: #a6e3a1;"));
    } else {
        QString install;
        for (const LspPreset &p : LspManager::presets(e.id)) {
            if (p.command == cmd)
                install = p.install;
        }
        m_lspStatus->setText(install.isEmpty() ? tr("Not found")
                                               : tr("Not found — install with: %1").arg(install));
        m_lspStatus->setStyleSheet(QStringLiteral("color: #f38ba8;"));
    }
    // Marcador ●/○ da lista acompanha a mudança.
    if (QListWidgetItem *item = m_langList->item(m_currentEntry)) {
        QString text = e.name;
        if (!e.custom && e.lsp.enabled && !cmd.isEmpty())
            text += LspManager::isInstalled(cmd) ? QStringLiteral("   ●") : QStringLiteral("   ○");
        item->setText(text);
    }
}

QString SettingsDialog::currentThemeId() const
{
    auto *item = m_themes->currentItem();
    return item ? item->data(kIdRole).toString() : Theme::builtIns().first().id;
}

void SettingsDialog::setMode(bool dark)
{
    // O tema atual vai para a variante do modo escolhido (Mocha ↔ Latte…).
    const QList<Theme> themes = Theme::compose(m_userThemes);
    QString id = currentThemeId();
    for (const Theme &t : themes) {
        if (t.id == id && t.dark != dark && !t.counterpart.isEmpty())
            id = t.counterpart;
    }
    m_showDark = dark;
    rebuildThemeList(id);
}

/** Miniaturas dos temas (do app, personalizados e do usuário) do modo atual. */
void SettingsDialog::rebuildThemeList(const QString &selectId)
{
    const QList<Theme> themes = Theme::compose(m_userThemes);
    for (const Theme &t : themes) {
        if (t.id == selectId)
            m_showDark = t.dark; // o tema selecionado define o modo exibido
    }
    m_modeDark->setChecked(m_showDark);
    m_modeLight->setChecked(!m_showDark);
    m_themes->clear();
    for (const Theme &t : themes) {
        if (t.dark != m_showDark)
            continue;
        // Miniatura: fundo, barra de título e três linhas de "código".
        QPixmap pm(120, 72);
        pm.fill(t.surface);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(0, 0, 120, 12, t.window);
        p.fillRect(0, 56, 120, 16, t.terminalBackground);
        const QColor colors[] = {t.keyword, t.string, t.function, t.comment};
        for (int i = 0; i < 4; ++i) {
            p.setBrush(colors[i]);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(10, 17 + i * 9, 30 + (i * 23) % 60, 5, 2, 2);
        }
        p.setBrush(t.primary);
        p.drawEllipse(QPoint(110, 6), 3, 3);
        p.end();
        QString label = t.name;
        bool customized = false;
        for (const Theme &u : std::as_const(m_userThemes))
            customized |= (u.id == t.id);
        if (!Theme::isBuiltIn(t.id))
            label += QStringLiteral(" ✦");
        else if (customized)
            label += QStringLiteral(" ✎");
        auto *item = new QListWidgetItem(QIcon(pm), label);
        item->setData(kIdRole, t.id);
        m_themes->addItem(item);
        if (t.id == selectId)
            m_themes->setCurrentItem(item);
    }
    if (!m_themes->currentItem() && m_themes->count() > 0)
        m_themes->setCurrentRow(0);
}

// ---------------------------------------------------------- formulário

void SettingsDialog::refreshProfiles()
{
    const QString active = AppSettings::activeProfile();
    m_profiles->clear();
    for (const QString &name : AppSettings::profileNames()) {
        auto *item = new QListWidgetItem(name);
        if (name == active) {
            QFont f = item->font();
            f.setBold(true);
            item->setFont(f);
            item->setIcon(Icons::icon(Icons::Check, m_theme.primary, 14));
        }
        m_profiles->addItem(item);
    }
    m_activeProfile->setText(active.isEmpty() ? tr("No active profile") : tr("Active: %1").arg(active));
    if (m_profiles->count() == 0)
        m_activeProfile->setText(tr("No saved profiles yet."));
}

void SettingsDialog::setForm(const AppSettings &s)
{
    m_editorFontValue = QFont(s.editorFont.isEmpty() ? Icons::monoFamily() : s.editorFont);
    m_editorFontValue.setPointSize(s.editorFontSize);
    m_editorFontLabel->setText(QStringLiteral("%1 %2").arg(m_editorFontValue.family()).arg(s.editorFontSize));
    m_tabWidth->setValue(s.tabWidth);
    m_indentWidth->setValue(s.indentWidth);
    m_indentMode->setCurrentIndex(qBound(0, s.indentMode, 2));
    m_lineNumbers->setChecked(s.lineNumbers);
    m_wordWrap->setChecked(s.wordWrap);
    m_wrapIndent->setChecked(s.wrapIndent);
    m_wrapIndentExtra->setValue(s.wrapIndentExtra);
    m_highlightLine->setChecked(s.highlightCurrentLine);
    m_minimap->setChecked(s.minimap);
    m_projectExclude->setPlainText(s.projectExclude.join(QLatin1Char('\n')));
    m_performanceMode->setCurrentIndex(qMax(0, m_performanceMode->findData(s.performanceMode)));
    m_performanceLines->setValue(s.performanceLines);
    m_performanceLines->setEnabled(s.performanceMode == 1);
    m_performanceSize->setValue(s.performanceSizeMB);
    m_performanceSize->setEnabled(s.performanceMode == 1);
    m_autoPairs->setChecked(s.autoClosePairs);
    m_completion->setChecked(s.codeCompletion);
    m_folding->setChecked(s.codeFolding);
    m_lspEnabled->setChecked(s.lspEnabled);
    m_prettySymbols->setChecked(s.prettySymbols);
    m_symbolsTable->setEnabled(s.prettySymbols);
    m_symbolsTable->setRowCount(0);
    const QList<SymbolRule> rules = s.symbols.isEmpty() ? AppSettings::defaultSymbols() : s.symbols;
    for (const SymbolRule &r : rules)
        addSymbolRow(r);
    m_editorBlink->setChecked(s.editorCursorBlink);

    m_userThemes.clear();
    for (const QJsonValue &v : s.userThemes)
        m_userThemes << Theme::fromJson(v.toObject());
    rebuildThemeList(s.theme);
    m_followSystem->setChecked(s.themeFollowSystem);
    m_toolbarIconSize->setCurrentIndex(qMax(0, m_toolbarIconSize->findData(s.toolbarIconSize)));
    m_minimapWidth->setValue(s.minimapWidth);
    m_uiScale->setValue(s.uiScale / 10);
    m_uiScaleLabel->setText(QStringLiteral("%1%").arg(m_uiScale->value() * 10));
    m_uiLanguage->setCurrentIndex(qMax(0, m_uiLanguage->findData(s.uiLanguage)));

    m_terminalFont->setCurrentFont(QFont(s.terminalFont.isEmpty() ? Icons::monoFamily() : s.terminalFont));
    m_terminalFontSize->setValue(s.terminalFontSize);
    const int shellIndex = m_shell->findData(s.shell);
    if (shellIndex >= 0)
        m_shell->setCurrentIndex(shellIndex);
    else
        m_shell->setEditText(s.shell);
    m_terminalBlink->setChecked(s.terminalCursorBlink);
    m_terminalTransparency->setValue(s.terminalTransparency);
    if (m_terminalScheme->findData(s.terminalColorScheme) < 0) // esquema que sumiu do sistema
        m_terminalScheme->addItem(s.terminalColorScheme, s.terminalColorScheme);
    m_terminalScheme->setCurrentIndex(qMax(0, m_terminalScheme->findData(s.terminalColorScheme)));
    m_terminalCursorShape->setCurrentIndex(qMax(0, m_terminalCursorShape->findData(s.terminalCursorShape)));
    if (m_terminalHistory->findData(s.terminalHistory) < 0)
        m_terminalHistory->addItem(tr("%L1 lines").arg(s.terminalHistory), s.terminalHistory);
    m_terminalHistory->setCurrentIndex(qMax(0, m_terminalHistory->findData(s.terminalHistory)));
    m_terminalScrollbar->setCurrentIndex(qMax(0, m_terminalScrollbar->findData(s.terminalScrollbar)));

    m_autoSave->setChecked(s.autoSave);
    m_previewCommand->setText(s.previewCommand);
    m_previewHost->setText(s.previewHost);
    m_previewPort->setValue(s.previewPort);
    m_previewRandomPort->setChecked(s.previewRandomPort);
    m_previewPort->setDisabled(s.previewRandomPort);
    m_previewBrowser->setCurrentIndex(qMax(0, m_previewBrowser->findData(s.previewBrowser)));
    m_previewReload->setCurrentIndex(qMax(0, m_previewReload->findData(s.previewReload)));
    m_runFocus->setCurrentIndex(qMax(0, m_runFocus->findData(s.runFocus)));
    m_askRunScope->setChecked(s.askRunScope);
    m_previewInterval->setValue(s.previewReloadInterval);
    m_previewDebounce->setValue(s.previewDebounceMs);
    m_previewCoi->setChecked(s.previewCrossOriginIsolation);
    m_previewAllowed->setPlainText(s.previewAllowedDirs.join(QLatin1Char('\n')));
    m_previewInterval->setEnabled(s.previewReload == 2);
    m_previewDebounce->setEnabled(s.previewReload == 1);
    m_terminalTransparencyLabel->setText(s.terminalTransparency == 0 ? tr("Off")
                                                                      : QStringLiteral("%1%").arg(s.terminalTransparency));

    // Só as linguagens instaladas no sistema; as demais guardam o que tinham.
    m_entries.clear();
    m_hiddenLanguages.clear();
    m_hiddenLsp.clear();
    QStringList missing;
    for (const Language &lang : Language::all()) {
        if (s.languageInstalled(lang.id)) {
            m_entries.append({lang.id, s.languageDisplayName(lang.id), false, false,
                              s.languageConfig(lang.id), s.lsp.value(lang.id)});
        } else {
            missing << lang.displayName;
            if (s.languages.contains(lang.id))
                m_hiddenLanguages.insert(lang.id, s.languages.value(lang.id));
            if (s.lsp.contains(lang.id))
                m_hiddenLsp.insert(lang.id, s.lsp.value(lang.id));
        }
    }
    for (const CustomLanguage &c : s.customLanguages)
        m_entries.append({QString(), c.name, true, c.compiled,
                          {c.tool, c.flags, c.extensions, c.runAfterBuild, QString(), c.icon}, {}});
    sortLanguageEntries(); // lista em ordem alfabética (embutidas e personalizadas juntas)
    m_missingLanguages->setText(missing.isEmpty() ? QString()
                                                  : tr("Not installed on this system (hidden): %1. Install a "
                                                       "compiler or interpreter and it appears here.")
                                                        .arg(missing.join(QStringLiteral(", "))));
    m_currentEntry = -1;
    refreshLanguageList(0);
}

AppSettings SettingsDialog::settings() const
{
    AppSettings s;
    const QString ef = m_editorFontValue.family();
    s.editorFont = (ef == Icons::monoFamily()) ? QString() : ef;
    s.editorFontSize = m_editorFontValue.pointSize();
    s.tabWidth = m_tabWidth->value();
    s.indentWidth = m_indentWidth->value();
    s.indentMode = m_indentMode->currentIndex();
    s.lineNumbers = m_lineNumbers->isChecked();
    s.wordWrap = m_wordWrap->isChecked();
    s.wrapIndent = m_wrapIndent->isChecked();
    s.wrapIndentExtra = m_wrapIndentExtra->value();
    s.highlightCurrentLine = m_highlightLine->isChecked();
    s.minimap = m_minimap->isChecked();
    s.projectExclude.clear();
    for (const QString &line : m_projectExclude->toPlainText().split(QLatin1Char('\n')))
        if (!line.trimmed().isEmpty())
            s.projectExclude << line.trimmed();
    s.performanceMode = m_performanceMode->currentData().toInt();
    s.performanceLines = m_performanceLines->value();
    s.performanceSizeMB = m_performanceSize->value();
    s.autoClosePairs = m_autoPairs->isChecked();
    s.codeCompletion = m_completion->isChecked();
    s.codeFolding = m_folding->isChecked();
    s.lspEnabled = m_lspEnabled->isChecked();
    s.prettySymbols = m_prettySymbols->isChecked();
    for (int row = 0; row < m_symbolsTable->rowCount(); ++row) {
        const bool on = m_symbolsTable->cellWidget(row, 0)->findChild<QCheckBox *>()->isChecked();
        const QString seq = m_symbolsTable->item(row, 1) ? m_symbolsTable->item(row, 1)->text() : QString();
        const QString sym = m_symbolsTable->item(row, 2) ? m_symbolsTable->item(row, 2)->text() : QString();
        if (!seq.isEmpty() && !sym.isEmpty())
            s.symbols.append({seq, sym, on});
    }
    // Igual ao padrão? Não grava, para acompanhar mudanças futuras do padrão.
    if (s.symbols == AppSettings::defaultSymbols())
        s.symbols.clear();
    s.editorCursorBlink = m_editorBlink->isChecked();

    if (auto *item = m_themes->currentItem())
        s.theme = item->data(kIdRole).toString();
    for (const Theme &t : m_userThemes)
        s.userThemes.append(t.toJson());
    s.themeFollowSystem = m_followSystem->isChecked();
    s.toolbarIconSize = m_toolbarIconSize->currentData().toInt();
    s.minimapWidth = m_minimapWidth->value();
    // Opções da barra que não estão neste formulário (botão direito nela).
    s.toolbarStyle = m_detect.toolbarStyle;
    s.toolbarLocked = m_detect.toolbarLocked;
    s.toolbarActions = m_detect.toolbarActions;
    s.uiScale = m_uiScale->value() * 10;
    s.uiLanguage = m_uiLanguage->currentData().toString();

    const QString tf = m_terminalFont->currentFont().family();
    s.terminalFont = (tf == Icons::monoFamily()) ? QString() : tf;
    s.terminalFontSize = m_terminalFontSize->value();
    const int shellIndex = m_shell->currentIndex();
    s.shell = (shellIndex >= 0 && m_shell->itemText(shellIndex) == m_shell->currentText())
                  ? m_shell->itemData(shellIndex).toString()
                  : m_shell->currentText().trimmed();
    s.terminalCursorBlink = m_terminalBlink->isChecked();
    s.terminalTransparency = m_terminalTransparency->value();
    s.terminalColorScheme = m_terminalScheme->currentData().toString();
    s.terminalCursorShape = m_terminalCursorShape->currentData().toInt();
    s.terminalHistory = m_terminalHistory->currentData().toInt();
    s.terminalScrollbar = m_terminalScrollbar->currentData().toInt();

    s.autoSave = m_autoSave->isChecked();
    s.previewCommand = m_previewCommand->text().trimmed();
    s.previewHost = m_previewHost->text().trimmed().isEmpty() ? QStringLiteral("127.0.0.1")
                                                              : m_previewHost->text().trimmed();
    s.previewPort = m_previewPort->value();
    s.previewRandomPort = m_previewRandomPort->isChecked();
    s.previewBrowser = m_previewBrowser->currentData().toString();
    s.previewReload = m_previewReload->currentData().toInt();
    s.runFocus = m_runFocus->currentData().toInt();
    s.askRunScope = m_askRunScope->isChecked();
    s.previewReloadInterval = m_previewInterval->value();
    s.previewDebounceMs = m_previewDebounce->value();
    s.previewCrossOriginIsolation = m_previewCoi->isChecked();
    s.previewAllowedDirs.clear();
    for (const QString &line : m_previewAllowed->toPlainText().split(QLatin1Char('\n')))
        if (!line.trimmed().isEmpty())
            s.previewAllowedDirs << line.trimmed();
    // Preserva opções fora deste formulário.
    s.autoReload = m_detect.autoReload;
    s.formatOnSave = m_detect.formatOnSave;
    s.inlayHints = m_detect.inlayHints;

    const_cast<SettingsDialog *>(this)->storeLanguageForm();
    s.languages = m_hiddenLanguages;
    s.lsp = m_hiddenLsp;
    for (const LangEntry &e : m_entries) {
        if (e.custom) {
            if (!e.name.trimmed().isEmpty())
                s.customLanguages.append({e.name.trimmed(), e.cfg.tool.isEmpty() ? e.name : e.cfg.tool, e.cfg.flags,
                                          e.cfg.extensions, e.compiled, e.cfg.runAfterBuild, e.cfg.icon});
            continue;
        }
        // Só guarda o que difere do padrão: padrões futuros continuam valendo.
        const LanguageConfig def = AppSettings::defaultLanguageConfig(e.id);
        if (e.cfg.tool != def.tool || e.cfg.flags != def.flags || e.cfg.extensions != def.extensions
            || e.cfg.runAfterBuild != def.runAfterBuild || e.cfg.displayName != def.displayName
            || e.cfg.icon != def.icon)
            s.languages.insert(e.id, e.cfg);
        if (!e.lsp.enabled || !e.lsp.command.isEmpty() || !e.lsp.settingsJson.trimmed().isEmpty())
            s.lsp.insert(e.id, e.lsp);
    }

    return s;
}
