#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include <optional>

/** Ferramenta, flags e extensões de uma linguagem embutida. */
struct LanguageConfig
{
    QString tool;
    QString flags;
    QString extensions; //< separadas por espaço ou vírgula
    bool runAfterBuild = true; //< compiladas: executar o binário após compilar
    QString displayName;       //< nome exibido; vazio = nome padrão do catálogo
    QString icon;              //< badge: vazio = padrão; "glyph:<chave>" ou caminho de imagem
    bool operator==(const LanguageConfig &o) const
    {
        return tool == o.tool && flags == o.flags && extensions == o.extensions
               && runAfterBuild == o.runAfterBuild && displayName == o.displayName && icon == o.icon;
    }
};

/** Servidor LSP de uma linguagem. */
/** Substituição de exibição: a sequência é mostrada como símbolo (texto intacto). */
struct SymbolRule
{
    QString sequence;
    QString symbol;
    bool enabled = true;
    bool operator==(const SymbolRule &o) const
    { return sequence == o.sequence && symbol == o.symbol && enabled == o.enabled; }
};

struct LspConfig
{
    bool enabled = true;
    QString command;      //< vazio = primeiro servidor conhecido
    QString settingsJson; //< configuração do servidor em JSON (ex. gopls); vazio = nenhuma
    // Servidor secundário opcional (hoje só exposto no Python): roda junto do
    // principal. Diagnósticos e completações dos dois são unidos; hover,
    // definição e formatação usam o principal e caem no secundário.
    bool secondaryEnabled = false;
    QString secondaryCommand;      //< comando do servidor secundário (vazio = nenhum)
    QString secondarySettingsJson; //< configuração JSON do secundário
    bool operator==(const LspConfig &o) const
    {
        return enabled == o.enabled && command == o.command && settingsJson == o.settingsJson
               && secondaryEnabled == o.secondaryEnabled && secondaryCommand == o.secondaryCommand
               && secondarySettingsJson == o.secondarySettingsJson;
    }
};

/** Linguagem definida pelo usuário: "<tool> <flags> arquivo". */
struct CustomLanguage
{
    QString name;
    QString tool;
    QString flags;
    QString extensions;
    bool compiled = false;       //< compila na pasta privada {out} (como C/C++); senão só roda o arquivo
    bool runAfterBuild = true;   //< se compilada, executa o binário após compilar
    QString icon;                //< badge: vazio = padrão; "glyph:<chave>" ou caminho de imagem
    bool operator==(const CustomLanguage &o) const
    {
        return name == o.name && tool == o.tool && flags == o.flags && extensions == o.extensions
               && compiled == o.compiled && runAfterBuild == o.runAfterBuild && icon == o.icon;
    }
};

/**
 * Todas as configurações do usuário. Gravadas como JSON no QSettings;
 * os perfis guardam o mesmo JSON sob um nome.
 */
struct AppSettings
{
    // Editor
    QString editorFont;          //< vazio = Hack (fonts-hack)
    int editorFontSize = 11;
    int tabWidth = 4;            //< largura visual de um caractere de tabulação (\t)
    int indentWidth = 4;        //< passo da indentação, em colunas (um nível)
    int indentMode = 0;         //< 0 = espaços, 1 = tabulações, 2 = tabulações + espaços
    bool lineNumbers = true;
    bool wordWrap = false;
    bool wrapIndent = false;     //< recua as linhas quebradas (opcional; ver crash no Wayland)
    int wrapIndentExtra = 0;     //< espaços extras no recuo das linhas quebradas (0 = modo VSCode)
    bool highlightCurrentLine = true;
    bool minimap = true;         //< mostra o minimap do código à direita (como no Kate)
    int minimapWidth = 55;       //< largura do minimap em px
    bool autoClosePairs = true;
    bool codeCompletion = true;
    bool codeFolding = true;
    bool autoReload = false;     //< relê sozinho arquivos alterados por outros programas
    bool autoSave = true;        //< salva automaticamente os arquivos editados (com nome)
    bool lspEnabled = false;     //< chave geral dos servidores de linguagem
    bool formatOnSave = false;   //< formata o documento (via LSP) antes de salvar
    bool inlayHints = false;     //< exibe dicas inline do LSP (tipos, nomes de parâmetros)
    bool editorCursorBlink = true;
    bool prettySymbols = false;  //< exibir sequências como símbolos (<= vira ≤); texto não muda

    // Projeto (pasta aberta)
    QStringList projectExclude;  //< padrões no estilo .gitignore escondidos na árvore e na busca; vazio = padrão
    QStringList effectiveProjectExclude() const;
    static QStringList defaultProjectExclude();
    /** Modo desempenho: 0 = desligado, 1 = automático (arquivos grandes; padrão), 2 = sempre.
     *  Desliga realce, dobramento, minimap, recuo do wrap, guias e destaque de ocorrências. */
    int performanceMode = 1;
    int performanceLines = 50000; //< modo automático: arquivos com mais linhas que isto…
    int performanceSizeMB = 5;    //< …ou maiores que isto (MB), ao abrir
    QList<SymbolRule> symbols;   //< regras de exibição; vazio = conjunto padrão

    // Aparência
    QString theme = QStringLiteral("catppuccin-mocha");
    bool themeFollowSystem = true;  //< usa a variante clara/escura conforme o desktop (padrão)
    int buttonScale = 100;       //< (obsoleto; substituído por toolbarIconSize)
    // Barra de ferramentas (botão direito nela, como no Kate)
    int toolbarIconSize = 22;    //< 16, 22, 32 ou 48
    int toolbarStyle = 0;        //< Qt::ToolButtonStyle (0 = só ícones)
    bool toolbarLocked = false;
    QStringList toolbarActions;  //< ids na ordem; vazio = padrão
    int uiScale = 100;           //< % — aplicado ao reiniciar
    QString uiLanguage = QStringLiteral("auto"); //< "auto" (pt_BR do sistema, senão en), "en", "pt_BR"

    // Terminal
    QString terminalFont;
    int terminalFontSize = 11;
    QString shell;               //< vazio = $SHELL
    bool terminalCursorBlink = true;
    int terminalTransparency = 0; //< % (0 = opaco, máx. 90)
    QString terminalColorScheme;  //< esquema do QTermWidget; vazio = cores do tema
    int terminalCursorShape = 0;  //< 0 = bloco, 1 = sublinhado, 2 = barra
    int terminalHistory = 10000;  //< linhas de histórico; -1 = ilimitado
    int terminalScrollbar = 2;    //< 0 = oculta, 1 = esquerda, 2 = direita
    int runFocus = 2;             //< foco ao executar: 0 = terminal, 1 = editor, 2 = terminal só se pedir entrada (padrão)
    bool askRunScope = false;     //< em projeto com build system, perguntar "projeto ou só o arquivo?" (padrão: não; F5 segue o build system)

    // Pré-visualização de HTML/CSS/JS (Run abre no navegador)
    QString previewCommand;      //< servidor externo, ex. "php -S {host}:{port}"; vazio = servidor embutido
    QString previewHost = QStringLiteral("127.0.0.1");
    int previewPort = 8080;
    bool previewRandomPort = false; //< porta livre escolhida pelo sistema (ignora previewPort)
    QString previewBrowser;      //< comando do navegador; vazio = padrão do sistema
    int previewReload = 1;         //< 0 = nunca, 1 = a cada mudança, 2 = por intervalo
    int previewReloadInterval = 3; //< segundos (modo intervalo)
    int previewDebounceMs = 500;   //< antirrebote do live-reload no modo "a cada mudança"
    bool previewCrossOriginIsolation = true;  //< COOP/COEP (SharedArrayBuffer p/ WASM com threads)
    /** Pastas onde a raiz do site pode ficar (o preview publica a raiz inteira).
     *  Vazio = permissivo (padrão): a raiz sobe livremente, até "/". */
    QStringList previewAllowedDirs;

    // Linguagens
    QMap<QString, LanguageConfig> languages; //< id da linguagem embutida → config
    QList<CustomLanguage> customLanguages;
    QMap<QString, LspConfig> lsp;           //< id da linguagem → servidor
    /** Temas do usuário (JSON de Theme): mesmo id de um tema do app = personalização. */
    QJsonArray userThemes;

    static AppSettings defaults();
    static LanguageConfig defaultLanguageConfig(const QString &languageId);
    /** Conjunto padrão de substituições de símbolos. */
    static QList<SymbolRule> defaultSymbols();
    /** Regras ativas, ordenadas da sequência mais longa para a mais curta. */
    QList<SymbolRule> effectiveSymbols() const;

    /** Config efetiva de uma linguagem embutida (com os padrões preenchidos). */
    LanguageConfig languageConfig(const QString &languageId) const;
    /** Nome exibido de uma linguagem embutida: a personalização, senão o do catálogo. */
    QString languageDisplayName(const QString &languageId) const;
    /** Badge personalizado de uma linguagem embutida (vazio = badge padrão). */
    QString languageIconSpec(const QString &languageId) const;
    /** A ferramenta da linguagem (e o que mais ela exigir) existe no sistema? */
    bool languageInstalled(const QString &languageId) const;
    /** Linguagens embutidas disponíveis neste sistema, na ordem do catálogo. */
    QStringList installedLanguages() const;
    /** Config efetiva do LSP (comando padrão preenchido). */
    LspConfig lspConfig(const QString &languageId) const;

    QJsonObject toJson() const;
    static AppSettings fromJson(const QJsonObject &json);

    static AppSettings load();
    void save() const;

    // Perfis
    static QStringList profileNames();
    static void saveProfile(const QString &name, const AppSettings &settings);
    static std::optional<AppSettings> loadProfile(const QString &name);
    static void deleteProfile(const QString &name);
    static QString activeProfile();
    static void setActiveProfile(const QString &name);
};
