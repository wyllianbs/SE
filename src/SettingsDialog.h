#pragma once

#include "Settings.h"
#include "Theme.h"

#include <QDialog>
#include <QFont>

class QCheckBox;
class QToolButton;
class QComboBox;
class QFontComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QSlider;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QPushButton;

/**
 * Configurações, no mesmo espírito do painel do Slayer Editor para Android:
 * perfis, editor, aparência, terminal e linguagens.
 * "Aplicar" emite applied() com os valores do formulário.
 */
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    SettingsDialog(const AppSettings &settings, const Theme &theme, QWidget *parent = nullptr);

    AppSettings settings() const;

    /** Abre a página Linguagens e seleciona a linguagem dada (e o seu servidor
     * LSP). Usado pelo atalho do indicador de LSP na barra de status. */
    void showLanguageServer(const QString &languageId);

Q_SIGNALS:
    void applied(const AppSettings &settings);

private:
    QWidget *buildProfilesPage();
    QWidget *buildEditorPage();
    QWidget *buildAppearancePage();
    QWidget *buildTerminalPage();
    QWidget *buildPreviewPage();
    QWidget *buildLanguagesPage();
    QWidget *buildSymbolsPage();
    void addSymbolRow(const SymbolRule &rule);
    struct LangEntry
    {
        QString id;      //< vazio = linguagem personalizada
        QString name;
        bool custom = false;
        bool compiled = false; //< personalizada compilada: gera binário
        LanguageConfig cfg;    //< tool/flags/extensions e runAfterBuild
        LspConfig lsp;
    };
    void refreshLanguageList(int select);
    /** Ordena m_entries por nome (alfabética, sensível à localidade). */
    void sortLanguageEntries();
    void loadLanguageForm();
    void storeLanguageForm();
    void updateLanguageStatus();
    /** Rótulo do botão de badge para um "spec" (Padrão / nome da biblioteca / arquivo). */
    QString badgeLabel(const QString &spec) const;
    QString effectiveLspCommand(const LangEntry &e) const;
    void rebuildThemeList(const QString &selectId);
    QString currentThemeId() const;
    void addPage(const QString &title, char32_t glyph, QWidget *page);

    void setForm(const AppSettings &s);
    void refreshProfiles();

    AppSettings m_detect; //< configurações iniciais, para detectar o que está instalado
    Theme m_theme;
    QListWidget *m_nav;
    QStackedWidget *m_pages;
    int m_langPageIndex = -1; //< linha de "Languages" no m_nav (índice da página)

    // Perfis
    QListWidget *m_profiles = nullptr;
    QLineEdit *m_profileName = nullptr;
    QLabel *m_activeProfile = nullptr;

    // Editor
    QLabel *m_editorFontLabel = nullptr;  //< mostra "Família Tamanho" (como no Kate)
    QToolButton *m_editorFontEdit = nullptr;
    QFont m_editorFontValue;              //< fonte escolhida no modal
    QSpinBox *m_tabWidth = nullptr;
    QSpinBox *m_indentWidth = nullptr;
    QComboBox *m_indentMode = nullptr;
    QCheckBox *m_lineNumbers = nullptr;
    QCheckBox *m_wordWrap = nullptr;
    QCheckBox *m_highlightLine = nullptr;
    QCheckBox *m_minimap = nullptr;
    class QPlainTextEdit *m_projectExclude = nullptr;
    QComboBox *m_performanceMode = nullptr;
    QSpinBox *m_performanceLines = nullptr;
    QSpinBox *m_performanceSize = nullptr;
    QSpinBox *m_minimapWidth = nullptr;
    QCheckBox *m_wrapIndent = nullptr;
    QSpinBox *m_wrapIndentExtra = nullptr;
    QCheckBox *m_autoPairs = nullptr;
    QCheckBox *m_completion = nullptr;
    QCheckBox *m_folding = nullptr;
    QCheckBox *m_lspEnabled = nullptr;
    QCheckBox *m_editorBlink = nullptr;
    QCheckBox *m_prettySymbols = nullptr;
    class QTableWidget *m_symbolsTable = nullptr;

    // Aparência
    QListWidget *m_themes = nullptr;
    QList<Theme> m_userThemes; //< em edição; vão para AppSettings::userThemes
    QPushButton *m_modeDark = nullptr;
    QPushButton *m_modeLight = nullptr;
    QCheckBox *m_followSystem = nullptr;
    bool m_showDark = true;
    void setMode(bool dark);
    QComboBox *m_toolbarIconSize = nullptr;
    QSlider *m_uiScale = nullptr;
    QComboBox *m_uiLanguage = nullptr;
    QLabel *m_uiScaleLabel = nullptr;

    // Terminal
    QFontComboBox *m_terminalFont = nullptr;
    QSpinBox *m_terminalFontSize = nullptr;
    QComboBox *m_shell = nullptr;
    QCheckBox *m_autoSave = nullptr;
    QLineEdit *m_previewCommand = nullptr;
    QLabel *m_previewHint = nullptr;
    QLineEdit *m_previewHost = nullptr;
    QSpinBox *m_previewPort = nullptr;
    QCheckBox *m_previewRandomPort = nullptr;
    QComboBox *m_previewBrowser = nullptr;
    QComboBox *m_previewReload = nullptr;
    QComboBox *m_runFocus = nullptr;
    QCheckBox *m_askRunScope = nullptr;
    QSpinBox *m_previewInterval = nullptr;
    QSpinBox *m_previewDebounce = nullptr;
    QCheckBox *m_previewCoi = nullptr;
    class QPlainTextEdit *m_previewAllowed = nullptr;
    QCheckBox *m_terminalBlink = nullptr;
    QSlider *m_terminalTransparency = nullptr;
    QComboBox *m_terminalScheme = nullptr;
    QComboBox *m_terminalCursorShape = nullptr;
    QComboBox *m_terminalHistory = nullptr;
    QComboBox *m_terminalScrollbar = nullptr;
    QLabel *m_terminalTransparencyLabel = nullptr;

    // Linguagens (com o servidor de linguagem de cada uma)
    QListWidget *m_langList = nullptr;
    QList<LangEntry> m_entries;
    int m_currentEntry = -1;
    bool m_loadingLanguage = false;
    QLineEdit *m_langName = nullptr;      //< nome exibido (linguagens personalizadas)
    QLineEdit *m_langTool = nullptr;
    QLineEdit *m_langFlags = nullptr;
    QLineEdit *m_langExtensions = nullptr;
    QCheckBox *m_langCompiled = nullptr;  //< personalizada: compilar (vs interpretar)
    QCheckBox *m_langRunAfter = nullptr;  //< compilada: executar após compilar
    QToolButton *m_langBadge = nullptr;   //< badge: abre menu (biblioteca + arquivo)
    QLabel *m_langRunHint = nullptr;
    QPushButton *m_langReset = nullptr;
    QPushButton *m_langRemove = nullptr;
    QWidget *m_lspCard = nullptr;
    QCheckBox *m_lspOn = nullptr;
    QComboBox *m_lspCommand = nullptr;
    QLabel *m_lspStatus = nullptr;
    class QPlainTextEdit *m_lspSettings = nullptr;    //< configuração do servidor em JSON
    QLabel *m_lspSettingsStatus = nullptr;            //< validade do JSON
    void updateLspSettingsStatus();
    void updateLspSettingsPlaceholder(); //< exemplo conforme o servidor selecionado
    // Servidor secundário opcional (hoje só exposto no Python).
    QWidget *m_lspSecondaryCard = nullptr;
    QCheckBox *m_lspSecondaryOn = nullptr;
    class QComboBox *m_lspSecondaryCommand = nullptr;
    class QPlainTextEdit *m_lspSecondarySettings = nullptr;
    QLabel *m_lspSecondaryStatus = nullptr;
    QLabel *m_missingLanguages = nullptr;
    QMap<QString, LanguageConfig> m_hiddenLanguages; //< configs de linguagens não instaladas, preservadas
    QMap<QString, LspConfig> m_hiddenLsp;
};
