#pragma once

#include "Icons.h"
#include "Language.h"
#include "Settings.h"
#include "Theme.h"

#include <QMainWindow>
#include <QPointer>

#include <functional>

class CodeEditor;
class FindBar;
class QAction;
class QLabel;
class QSpinBox;
class QMenu;
class QPushButton;
class QStackedWidget;
class QSplitter;
class Document;
class ViewSpace;
class QToolBar;
class QToolButton;
class TerminalDock;
class LspManager;
class PreviewServer;
class QProcess;
class QTimer;
class DebugSession;
class DebugPanel;
class Project;
class ProjectPanel;
class ProjectSearch;
struct DebugFrame;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void openFiles(const QStringList &paths);
    /** Diretório onde os diálogos de abrir começam: o da aba ativa, ou o último usado. */
    QString currentFileDir() const;

protected:
    void closeEvent(QCloseEvent *event) override;
    // Arrastar arquivos para áreas não cobertas pelos editores (tela de abertura,
    // barras) os abre em novas abas.
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void createActions();
    void restoreSession();
    void saveSession();
    // Abas abertas, sob uma chave: "session" (sem projeto) ou a do projeto.
    QString sessionKey() const;
    void saveTabs(const QString &key);
    void restoreTabs(const QString &key);
    bool closeAllTabs();

    // Projeto (pasta aberta), como no VS Code / Kate.
    void openFolder();
    bool openProject(const QString &root, bool restore = true, bool saveCurrent = true);
    void closeProject();
    void quickOpen();
    void findInProject();
    void openAt(const QString &path, int line, int column, int length);
    // Compilar/executar o projeto (detectado pela raiz, ou configurado).
    struct ProjectCommands { QString system, build, run; };
    ProjectCommands projectCommands() const;
    void runProject(bool build, bool run);
    void configureProjectCommands();
    void addRecentProject(const QString &root);
    void rebuildRecentProjectsMenu();
    // Arquivo principal (master) do projeto: âncora da compilação C/C++.
    void setMasterFile(const QString &path); //< (des)marca; persiste e atualiza a UI
    void loadMasterFile();                   //< lê o master salvo do projeto atual
    void updateMasterIndicators();           //< estrela nas abas, na árvore e nos espaços

    CodeEditor *newTab();
    void newFileFromTemplate();
    QWidget *buildEmptyState();
    void updateEmptyState();
    CodeEditor *currentEditor() const;

    // Split view
    ViewSpace *createViewSpace();
    QList<ViewSpace *> viewSpaces() const;
    QList<CodeEditor *> allEditors() const;
    QList<CodeEditor *> editorsFor(Document *doc) const;
    void setActiveSpace(ViewSpace *space);
    void splitSpace(ViewSpace *space, Qt::Orientation orientation, bool moveDocument);
    bool closeSpace(ViewSpace *space);
    void removeSpace(ViewSpace *space);
    void cycleSpace(int step);
    void updateSpaceActions();

    Document *createDocument();
    CodeEditor *openView(Document *doc, ViewSpace *space);
    void releaseView(CodeEditor *editor);
    void updateDocumentTitles(Document *doc);
    void tabAction(ViewSpace *space, int index, const QString &action);
    void renameFile(CodeEditor *editor);
    void openFile(const QString &path);
    /** Abre o arquivo (se preciso) e posiciona o cursor em linha/coluna (base 0). */
    void openFileAt(const QString &path, int line, int column);
    /** "Ir para definição" no editor atual (via servidor LSP). */
    void goToDefinition();
    void formatDocument();
    void formatSelection();
    /** Formata C/C++ via clang-format com o estilo da indentação das Settings
     *  (ou o .clang-format do projeto, se existir). false = clang-format ausente
     *  ou falhou (o chamador cai no formatador do LSP). */
    bool clangFormat(class Document *doc, bool selectionOnly, int startLine, int endLine, QString *out) const;
    // Arquivos recentes (como no Kate): lista persistida em QSettings.
    void addRecentFile(const QString &path);
    void rebuildRecentMenu();
    /** allowFormat=false pula o auto-formatar (assíncrono): usado ao fechar, onde
     * a gravação precisa concluir antes de o editor ser destruído. */
    bool save(CodeEditor *editor, bool allowFormat = true);
    bool saveAs(CodeEditor *editor);
    /** Auto-formatar ao salvar: formata (via LSP) e chama write ao terminar;
     * devolve true se iniciou a formatação (a gravação ocorre depois). */
    bool formatBeforeSave(CodeEditor *editor, std::function<void()> write);
    /** Grava um editor no modo auto-save (sem diálogos de erro). */
    bool autoSaveWrite(CodeEditor *editor);
    bool closeTab(ViewSpace *space, int index);
    bool maybeSave(CodeEditor *editor);
    void runCurrent(bool interactive = false);
    void previewCurrent(CodeEditor *editor); //< HTML: abre no navegador (servidor de preview)
    void startDebugging();
    void showExecutionPoint(const DebugFrame &frame);
    void clearExecutionPoint();
    void updateDebugActions();
    QHash<QString, QList<int>> collectBreakpoints() const;
    void goToLine();            //< ativa a barra inline "ir para linha" (Ctrl+G)
    QWidget *buildGoToBar();
    void showAbout();
    void showHelp();
    void saveAll();
    // Barra de ferramentas configurável (como no Kate)
    static QStringList defaultToolbarActions();
    void rebuildToolbar();
    void showToolbarMenu(const QPoint &globalPos);
    void configureToolbars();
    QWidget *buildDiskBar();
    void updateDiskBar();
    void showDiskDifference(Document *doc);
    void restartApplication();

    void applySettings(const AppSettings &settings);
    void applyTheme(const QString &themeId);
    void applyFontSize(int pointSize);
    void toggleDarkMode();
    void configureEditor(CodeEditor *editor) const;
    void showSettings();
    Language languageForPath(const QString &path) const;
    Language languageById(const QString &id) const;
    QFont editorFont() const;
    QFont terminalFont() const;
    void refreshIcons();
    void updateStatus();
    void polishThemeChrome();
    QString styleSheetFor(const Theme &theme) const;
    void scheduleSettingsSave();

    QSplitter *m_rootSplitter = nullptr;
    ViewSpace *m_activeSpace = nullptr;
    bool m_inactiveHidden = false;
    QStackedWidget *m_stack = nullptr;
    QList<QPair<QPushButton *, Icons::Glyph>> m_emptyButtons;
    FindBar *m_findBar;
    QWidget *m_gotoBar = nullptr;       //< barra inline "ir para linha" (Kate-style)
    QSpinBox *m_gotoSpin = nullptr;
    int m_gotoOriginalPos = 0;          //< posição do cursor ao abrir (para Esc cancelar)
    TerminalDock *m_terminal;
    QToolBar *m_toolbar = nullptr;
    QLabel *m_languageLabel; //< só indica a linguagem da aba ativa (trocar é via Salvar como)
    QToolButton *m_cursorLabel;        //< posição do cursor; clicar abre "ir para linha"
    QLabel *m_branchLabel = nullptr;
    QToolButton *m_modeLabel = nullptr; //< INSERT/OVERWRITE; clicar alterna o modo
    QLabel *m_perfLabel = nullptr; //< "Performance" quando o modo desempenho está em vigor
    QToolButton *m_tabsButton = nullptr;
    QToolButton *m_encodingButton = nullptr;
    QToolButton *m_lspLabel = nullptr;
    QLabel *m_diagLabel = nullptr;
    LspManager *m_lsp = nullptr;
    PreviewServer *m_preview = nullptr;
    QProcess *m_previewProcess = nullptr; //< servidor externo (ex.: php -S)
    quint16 m_previewBackendPort = 0;     //< porta interna em que o servidor externo roda
    QTimer *m_previewReloadTimer = nullptr;
    QTimer *m_autoSaveTimer = nullptr;
    QTimer *m_saveSettingsTimer = nullptr;
    QTimer *m_themeChromeTimer = nullptr;
    QSet<CodeEditor *> m_autoSavePending;
    QSet<CodeEditor *> m_formatSaving; //< editores em ciclo de auto-formatar ao salvar
    void autoSavePending();
    void changeEncoding(const QString &encoding, bool bom);
    void buildStatusBar();
    QString gitBranchFor(const QString &filePath) const;      //< com cache de 3 s por pasta
    QString gitBranchUncached(const QString &filePath) const;
    mutable QHash<QString, QPair<QString, qint64>> m_branchCache; //< pasta → (branch, lido em ms)
    Theme m_theme;
    AppSettings m_settings;
    QString m_lastDir;
    QMenu *m_recentMenu = nullptr;      //< submenu "Open Recent"
    QMenu *m_recentProjectsMenu = nullptr;
    QStringList m_recentProjects;
    Project *m_project = nullptr;
    QString m_masterFile; //< caminho absoluto do arquivo principal (master), ou vazio
    ProjectPanel *m_projectPanel = nullptr;
    ProjectSearch *m_projectSearch = nullptr;
    QList<QAction *> m_projectActions; //< ativas só com projeto aberto
    QStringList m_recentFiles;          //< caminhos recentes, mais recente primeiro
    QList<QPair<QAction *, Icons::Glyph>> m_iconActions;
    QAction *m_runAction = nullptr;
    QAction *m_darkModeAction = nullptr;
    QList<QAction *> m_debugToolbarActions; //< passo/continuar/parar na barra: só durante o debug
    QAction *m_runToolbarAction = nullptr;
    QAction *m_runInteractiveAction = nullptr;
    QAction *m_livePreviewAction = nullptr;
    void setLivePreview(bool on);
    DebugSession *m_debug = nullptr;
    DebugPanel *m_debugPanel = nullptr;
    QList<QAction *> m_stepActions; //< ativas só com o programa pausado
    QAction *m_debugAction = nullptr;
    QAction *m_stopDebugAction = nullptr;
    QPointer<Document> m_execDoc;
    bool m_focusProgramOnRun = true;
    // Arquivos alterados por outros programas (valor: apagado?).
    QHash<Document *, bool> m_diskChanged;
    QWidget *m_diskBar = nullptr;
    QLabel *m_diskIcon = nullptr;
    QLabel *m_diskLabel = nullptr;
    QPushButton *m_diskAutoReload = nullptr;
    QPushButton *m_diskReload = nullptr;
    QPushButton *m_diskDiff = nullptr;
    QPushButton *m_diskOverwrite = nullptr;
    QPushButton *m_diskIgnore = nullptr;
    QAction *m_lspAction = nullptr;
    QList<QPair<QAction *, bool AppSettings::*>> m_settingToggles;
    QList<QPair<QString, QAction *>> m_toolbarRegistry; //< id → ação que pode ir para a barra
};
