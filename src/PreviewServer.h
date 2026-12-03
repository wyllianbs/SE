#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

class QTcpServer;
class QTcpSocket;
class QTimer;

/**
 * Servidor HTTP estático embutido para a pré-visualização de HTML/CSS/JS.
 * Serve os arquivos de um diretório e, quando o live-reload está ligado,
 * injeta um pequeno script que recarrega a página no navegador do sistema
 * quando o conteúdo muda (ou em intervalos). Assim o "render em tempo real"
 * funciona em qualquer navegador, sem depender de ferramentas externas.
 */
class PreviewServer : public QObject
{
    Q_OBJECT
public:
    enum ReloadMode { Never, OnChange, Interval };

    explicit PreviewServer(QObject *parent = nullptr);
    ~PreviewServer() override;

    /** Serve rootDir em host:port (port 0 = porta livre). false se falhar. */
    bool start(const QString &rootDir, const QString &host, quint16 port);
    void stop();
    bool isRunning() const;

    const QString &rootDir() const { return m_root; }
    const QString &host() const { return m_host; }
    quint16 port() const { return m_port; }

    /**
     * Modo proxy: em vez de servir arquivos, encaminha as requisições para um
     * servidor backend (ex.: "php -S") e injeta o live-reload nas respostas
     * HTML. Assim o render em tempo real funciona com qualquer servidor.
     * Porta 0 desliga o proxy (volta a servir arquivos).
     */
    void setBackend(const QString &host, quint16 port);

    /**
     * Isolamento de origem cruzada: envia os cabeçalhos COOP/COEP/CORP, que
     * habilitam SharedArrayBuffer/Atomics (apps WASM com threads, como
     * compiladores C/Python no navegador). Vale para arquivos e para o proxy.
     */
    void setCrossOriginIsolation(bool on) { m_coi = on; }

    /** Modo de recarga e intervalo (ms) usado no modo Interval. */
    void setReload(ReloadMode mode, int intervalMs);
    /** Marca que o conteúdo mudou (modo OnChange): recarrega na próxima sondagem. */
    void triggerReload();

    /** URL http:// para um arquivo dentro do rootDir (vazia se fora dele). */
    QUrl urlForFile(const QString &filePath) const;

    /**
     * Fonte de conteúdo ao vivo: dado o caminho absoluto, preenche "out" com o
     * texto atual do editor (se o arquivo estiver aberto e modificado) e
     * devolve true; caso contrário, false (serve do disco). Permite recarregar
     * mostrando edições não salvas.
     */
    using ContentProvider = std::function<bool(const QString &absPath, QByteArray &out)>;
    void setContentProvider(ContentProvider provider) { m_provider = std::move(provider); }

    /**
     * Raiz a servir para pré-visualizar filePath. Se o HTML usa caminhos
     * absolutos ("/css/…"), sobe até 8 níveis até o ancestral que mais os
     * contém. Com `allowedDirs` vazio (padrão) a subida é livre, até "/"; senão
     * a raiz fica dentro dessas pastas ("~/" = HOME) e devolve vazio se a página
     * estiver fora de todas.
     */
    static QString siteRoot(const QString &filePath, const QString &html, const QStringList &allowedDirs = {});

private:
    void onNewConnection();
    void serve(QTcpSocket *sock, const QByteArray &request);
    void proxyTo(QTcpSocket *client, const QByteArray &request);
    void finishProxyResponse(QTcpSocket *client, const QByteArray &resp);
    QByteArray injectReload(const QByteArray &html) const;
    /** O cabeçalho Host da requisição é um nome deste servidor? (anti DNS rebinding) */
    bool hostAllowed(const QByteArray &request) const;

    QTcpServer *m_server = nullptr;
    QString m_root;
    QString m_host;
    quint16 m_port = 0;
    ReloadMode m_mode = Never;
    int m_intervalMs = 1000;
    quint64 m_token = 1;
    QTimer *m_intervalTimer = nullptr;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QList<QTcpSocket *> m_sseClients; //< conexões SSE abertas (uma por aba do browser)
    ContentProvider m_provider;
    QString m_backendHost;
    quint16 m_backendPort = 0; //< 0 = servir arquivos; >0 = proxy
    bool m_coi = false;        //< envia COOP/COEP/CORP (isolamento de origem cruzada)
};
