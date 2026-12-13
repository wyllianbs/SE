#pragma once

#include "Document.h" // Diagnostic
#include "Settings.h"

#include <QHash>
#include <QJsonArray>
#include <QObject>
#include <QPointer>

#include <functional>

class Document;
class LspClient;
class QTimer;

/** Servidor conhecido para uma linguagem. */
struct LspPreset
{
    QString name;     //< nome exibido
    QString command;  //< linha de comando
    QString install;  //< como instalar (exibido ao usuário)
};

/** Uma sugestão de completion vinda do servidor. */
struct LspCompletion
{
    QString label;
    QString insertText;
    QString detail;
};

/** Uma edição de texto do servidor (formatação): faixa em UTF-16, base 0. */
struct LspTextEdit
{
    int startLine = 0;
    int startColumn = 0;
    int endLine = 0;
    int endColumn = 0;
    QString newText;
};

/** Uma dica inline (inlay hint) do servidor: posição UTF-16, base 0. */
struct LspInlayHint
{
    int line = 0;
    int column = 0;
    QString label;
    int kind = 0; //< 1 = tipo, 2 = parâmetro
    bool paddingLeft = false;
    bool paddingRight = false;
};

/** Um destino de "ir para definição" (linha e coluna UTF-16, base 0). */
struct LspLocation
{
    QString uri;
    int line = 0;
    int column = 0;
    bool isValid() const { return !uri.isEmpty(); }
};

/**
 * Um servidor por linguagem, iniciado sob demanda quando um documento dela é
 * aberto. Sincroniza o texto (envio completo, com atraso curto), repassa
 * diagnósticos ao Document e atende pedidos de completion do editor.
 */
class LspManager : public QObject
{
    Q_OBJECT
public:
    explicit LspManager(QObject *parent = nullptr);
    ~LspManager() override;

    static QList<LspPreset> presets(const QString &languageId);
    /** Exemplo de configuração JSON do servidor do comando dado (placeholder); vazio = genérico. */
    static QString settingsExample(const QString &command);
    static bool isInstalled(const QString &command);
    /** Linguagens com servidor conhecido, na ordem exibida em Settings. */
    static QStringList languages();
    /** languageId do LSP para uma linguagem do editor (bash → shellscript, go.mod → "go.mod"). */
    static QString lspLanguageId(const QString &languageId, const QString &filePath = QString());

    void setSettings(const AppSettings &settings);
    /** Pasta do projeto aberto (vazio = nenhum): vira a raiz dos servidores para os arquivos dela. */
    void setProjectRoot(const QString &root);

    /** (Re)associa o documento ao servidor da sua linguagem, ou o solta. */
    void attach(Document *doc);
    void documentSaved(Document *doc);

    using CompletionCallback = std::function<void(const QList<LspCompletion> &)>;
    /** Pede sugestões na posição (linha e coluna UTF-16, base 0). */
    void complete(Document *doc, int line, int column, CompletionCallback callback);
    QStringList triggerCharacters(Document *doc) const;

    using DefinitionCallback = std::function<void(const LspLocation &)>;
    /** Pede a definição do símbolo na posição; callback com uri vazio = sem resultado. */
    void definition(Document *doc, int line, int column, DefinitionCallback callback);
    bool hasDefinition(Document *doc) const;

    using HoverCallback = std::function<void(const QString &)>;
    /** Pede a documentação (hover) na posição; callback com texto vazio = nada. */
    void hover(Document *doc, int line, int column, HoverCallback callback);
    bool hasHover(Document *doc) const;

    using FormatCallback = std::function<void(const QList<LspTextEdit> &)>;
    bool hasFormatting(Document *doc) const;
    bool hasRangeFormatting(Document *doc) const;
    /** Formata o documento inteiro. tabSize/insertSpaces vêm do editor. */
    void format(Document *doc, int tabSize, bool insertSpaces, FormatCallback callback);
    /** Formata só a faixa (linha/coluna UTF-16, base 0). */
    void formatRange(Document *doc, int startLine, int startColumn, int endLine, int endColumn, int tabSize,
                     bool insertSpaces, FormatCallback callback);

    using InlayHintsCallback = std::function<void(const QList<LspInlayHint> &)>;
    bool hasInlayHints(Document *doc) const;
    /** Pede as dicas inline da faixa (linha/coluna UTF-16, base 0). */
    void inlayHints(Document *doc, int startLine, int startColumn, int endLine, int endColumn,
                    InlayHintsCallback callback);

    /** Texto curto para o rodapé ("clangd", "pylsp — starting"…). */
    QString statusFor(Document *doc) const;

Q_SIGNALS:
    void statusChanged();
    void message(const QString &text);

private:
    struct Tracked
    {
        QPointer<LspClient> client;   //< servidor principal
        QPointer<LspClient> client2;  //< servidor secundário (opcional)
        QString uri;
        int version = 0;              //< versão enviada ao principal
        int version2 = 0;             //< versão enviada ao secundário
        QList<Diagnostic> diag;       //< últimos diagnósticos do principal
        QList<Diagnostic> diag2;      //< últimos diagnósticos do secundário
        QTimer *timer = nullptr;
    };

    LspClient *clientFor(const QString &languageId, const QString &rootPath);
    /** Cria/recupera um cliente por chave (principal ou secundário). */
    LspClient *makeClient(const QString &key, const QString &langId, const QString &command,
                          const QString &settingsJson, const QString &rootPath);
    /** Chave do cliente secundário de uma linguagem em m_clients. */
    static QString secondaryKey(const QString &languageId);
    /** Dentre principal/secundário, o primeiro que oferece a capacidade dada. */
    LspClient *provider(const Tracked &t, bool (LspClient::*has)() const) const;
    /** Reaplica no documento a união dos diagnósticos dos dois servidores. */
    void applyMerged(Document *doc);
    void restartClients();
    QString m_projectRoot;
    void sendChange(Document *doc);
    QString commandFor(const QString &languageId) const;
    QString rootFor(const QString &filePath) const;
    void onDiagnostics(const QString &uri, const QJsonArray &list);

    AppSettings m_settings;
    QHash<QString, QPointer<LspClient>> m_clients;  //< id da linguagem → servidor
    QHash<QString, int> m_failures;                  //< comando → quedas seguidas
    QHash<Document *, Tracked> m_docs;
};
