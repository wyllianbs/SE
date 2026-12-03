#include "PreviewServer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>

#include <memory>

namespace {

QByteArray contentType(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    static const QHash<QString, QByteArray> types{
        {"html", "text/html; charset=utf-8"}, {"htm", "text/html; charset=utf-8"},
        {"css", "text/css; charset=utf-8"}, {"js", "application/javascript; charset=utf-8"},
        {"mjs", "application/javascript; charset=utf-8"}, {"json", "application/json; charset=utf-8"},
        {"svg", "image/svg+xml"}, {"png", "image/png"}, {"jpg", "image/jpeg"}, {"jpeg", "image/jpeg"},
        {"gif", "image/gif"}, {"webp", "image/webp"}, {"ico", "image/x-icon"},
        {"woff", "font/woff"}, {"woff2", "font/woff2"}, {"ttf", "font/ttf"},
        {"txt", "text/plain; charset=utf-8"}, {"xml", "application/xml; charset=utf-8"},
        {"wasm", "application/wasm"}, {"map", "application/json; charset=utf-8"},
    };
    return types.value(ext, QByteArrayLiteral("application/octet-stream"));
}

// Cabeçalhos que ativam o isolamento de origem cruzada (habilita
// SharedArrayBuffer/Atomics — necessário para apps WASM com threads, como
// compiladores C/Python no navegador).
const QByteArray kCoiHeaders =
    "Cross-Origin-Opener-Policy: same-origin\r\n"
    "Cross-Origin-Embedder-Policy: require-corp\r\n"
    "Cross-Origin-Resource-Policy: cross-origin\r\n";

void writeResponse(QTcpSocket *sock, int code, const QByteArray &status, const QByteArray &type,
                   const QByteArray &body, const QByteArray &extra = {}, const QByteArray &cacheControl = {})
{
    QByteArray head = "HTTP/1.1 " + QByteArray::number(code) + ' ' + status + "\r\n";
    head += "Content-Type: " + type + "\r\n";
    head += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    head += "Cache-Control: " + (cacheControl.isEmpty() ? QByteArray("no-store") : cacheControl) + "\r\n";
    head += extra;
    head += "Connection: close\r\n\r\n";
    sock->write(head);
    sock->write(body);
    // Sem flush() bloqueante: disconnectFromHost() fecha depois que os dados
    // bufferizados forem enviados pelo laço de eventos (serve arquivos grandes,
    // ex.: WASM, sem travar a interface).
    sock->disconnectFromHost();
}

} // namespace

PreviewServer::PreviewServer(QObject *parent)
    : QObject(parent)
{
}

PreviewServer::~PreviewServer()
{
    stop();
}

bool PreviewServer::start(const QString &rootDir, const QString &host, quint16 port)
{
    stop();
    m_root = QDir(rootDir).absolutePath();
    m_host = host.isEmpty() ? QStringLiteral("127.0.0.1") : host;
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &PreviewServer::onNewConnection);
    const QHostAddress addr(m_host);
    if (!m_server->listen(addr.isNull() ? QHostAddress::LocalHost : addr, port)) {
        delete m_server;
        m_server = nullptr;
        return false;
    }
    m_port = m_server->serverPort();
    return true;
}

void PreviewServer::stop()
{
    if (m_intervalTimer) {
        m_intervalTimer->stop();
    }
    for (auto it = m_buffers.cbegin(); it != m_buffers.cend(); ++it)
        it.key()->deleteLater();
    m_buffers.clear();
    m_sseClients.clear();
    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
    m_port = 0;
}

bool PreviewServer::isRunning() const
{
    return m_server && m_server->isListening();
}

void PreviewServer::setReload(ReloadMode mode, int intervalMs)
{
    m_mode = mode;
    m_intervalMs = qMax(200, intervalMs);
    if (mode == Interval) {
        if (!m_intervalTimer) {
            m_intervalTimer = new QTimer(this);
            connect(m_intervalTimer, &QTimer::timeout, this, &PreviewServer::triggerReload);
        }
        m_intervalTimer->start(m_intervalMs);
    } else if (m_intervalTimer) {
        m_intervalTimer->stop();
    }
}

void PreviewServer::setBackend(const QString &host, quint16 port)
{
    m_backendHost = host.isEmpty() ? QStringLiteral("127.0.0.1") : host;
    m_backendPort = port;
}

void PreviewServer::triggerReload()
{
    ++m_token;
    // Notifica todos os clientes SSE conectados; sem polling, sem delay.
    const QByteArray event = "data: reload\n\n";
    for (QTcpSocket *s : std::as_const(m_sseClients))
        s->write(event);
}

QUrl PreviewServer::urlForFile(const QString &filePath) const
{
    if (!isRunning())
        return {};
    const QString abs = QFileInfo(filePath).absoluteFilePath();
    const QString rel = QDir(m_root).relativeFilePath(abs);
    if (rel.startsWith(QLatin1String("..")))
        return {};
    return QUrl(QStringLiteral("http://%1:%2/%3").arg(m_host).arg(m_port).arg(QString::fromUtf8(QUrl::toPercentEncoding(rel, "/"))));
}

void PreviewServer::onNewConnection()
{
    while (m_server && m_server->hasPendingConnections()) {
        QTcpSocket *sock = m_server->nextPendingConnection();
        // Limite de conexões abertas: um cliente não esgota os descritores do editor.
        if (m_buffers.size() >= 128) {
            sock->abort();
            sock->deleteLater();
            continue;
        }
        // Requisição que não chega inteira em 10 s: fecha (conexão "pendurada").
        QTimer::singleShot(10000, sock, [sock]() {
            if (!sock->property("served").toBool())
                sock->abort();
        });
        m_buffers.insert(sock, QByteArray());
        connect(sock, &QTcpSocket::readyRead, this, [this, sock]() {
            QByteArray &buf = m_buffers[sock];
            buf += sock->readAll();
            if (buf.indexOf("\r\n\r\n") < 0 && buf.size() < 65536)
                return; // aguarda o fim dos cabeçalhos
            const QByteArray request = buf;
            disconnect(sock, &QTcpSocket::readyRead, this, nullptr); // processa uma vez
            serve(sock, request);
        });
        connect(sock, &QTcpSocket::disconnected, this, [this, sock]() {
            m_buffers.remove(sock);
            m_sseClients.removeOne(sock);
            sock->deleteLater();
        });
    }
}

void PreviewServer::serve(QTcpSocket *sock, const QByteArray &request)
{
    sock->setProperty("served", true);
    const int eol = request.indexOf("\r\n");
    const QByteArray requestLine = request.left(eol < 0 ? request.size() : eol);
    const QList<QByteArray> parts = requestLine.split(' ');
    if (parts.size() < 2 || parts.at(0) != "GET") {
        writeResponse(sock, 405, "Method Not Allowed", "text/plain", "Only GET\n");
        return;
    }
    // Só aceita os nomes deste servidor no Host: bloqueia DNS rebinding (um
    // site que aponta o próprio domínio para 127.0.0.1 leria os arquivos).
    if (!hostAllowed(request)) {
        writeResponse(sock, 403, "Forbidden", "text/plain", "Invalid Host header\n");
        return;
    }
    QByteArray target = parts.at(1);
    const int q = target.indexOf('?');
    if (q >= 0)
        target = target.left(q);
    QString path = QUrl::fromPercentEncoding(target);
    // Pastas e arquivos ocultos (.git, .env, .ssh…) nunca são servidos (nem pelo proxy).
    for (const QString &seg : path.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        if (seg.startsWith(QLatin1Char('.')) && seg != QLatin1String(".well-known")) {
            writeResponse(sock, 403, "Forbidden", "text/plain", "Forbidden\n");
            return;
        }
    }

    if (path == QLatin1String("/__slayer_live_sse__")) {
        if (m_sseClients.size() >= 32) {
            writeResponse(sock, 503, "Service Unavailable", "text/plain", "Too many live-reload clients\n");
            return;
        }
        // Mantém a conexão aberta para Server-Sent Events; sem polling.
        const QByteArray headers =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/event-stream\r\n"
            "Cache-Control: no-cache\r\n"
            "Connection: keep-alive\r\n"
            + (m_coi ? kCoiHeaders : QByteArray())
            + "\r\n";
        sock->write(headers);
        sock->write("data: connected\n\n"); // confirma que o canal está aberto
        m_sseClients.append(sock);
        return;
    }

    if (m_backendPort != 0) { // modo proxy: encaminha ao servidor externo
        proxyTo(sock, request);
        return;
    }

    if (!path.startsWith(QLatin1Char('/')))
        path.prepend(QLatin1Char('/'));
    if (path.endsWith(QLatin1Char('/')))
        path += QStringLiteral("index.html");
    // Resolve dentro do root (sem permitir sair dele). O "/" final evita que
    // "/../site-x/…" passe por "/…/site" (prefixo igual, outra pasta).
    const QString abs = QDir::cleanPath(m_root + path);
    const QString rootSlash = m_root.endsWith(QLatin1Char('/')) ? m_root : m_root + QLatin1Char('/');
    if (!abs.startsWith(rootSlash)) {
        writeResponse(sock, 403, "Forbidden", "text/plain", "Forbidden\n");
        return;
    }
    // Symlink dentro da raiz apontando para fora dela (ex.: link → $HOME): recusa.
    const QString realFile = QFileInfo(abs).canonicalFilePath(); // vazio se não existe
    if (!realFile.isEmpty()) {
        const QString realRoot = QDir(m_root).canonicalPath();
        const QString realRootSlash = realRoot.endsWith(QLatin1Char('/')) ? realRoot : realRoot + QLatin1Char('/');
        if (!realFile.startsWith(realRootSlash)) {
            writeResponse(sock, 403, "Forbidden", "text/plain", "Forbidden\n");
            return;
        }
    }
    QByteArray body;
    bool have = m_provider && m_provider(abs, body); // conteúdo ao vivo do editor
    if (!have) {
        QFile file(abs);
        if (!QFileInfo(abs).isFile() || !file.open(QIODevice::ReadOnly)) {
            writeResponse(sock, 404, "Not Found", "text/plain", "Not Found\n");
            return;
        }
        // Lido inteiro na thread da interface: arquivos enormes são recusados.
        if (file.size() > 256LL * 1024 * 1024) {
            writeResponse(sock, 413, "Payload Too Large", "text/plain", "File too large\n");
            return;
        }
        body = file.readAll();
    }
    const QByteArray type = contentType(abs);
    if (m_mode != Never && type.startsWith("text/html"))
        body = injectReload(body);
    // Fontes (html/css/js/json/xml/texto) ficam sempre frescas para o live-reload;
    // binários pesados (wasm, .data, octet-stream, imagens, fontes) podem ser
    // cacheados por pouco tempo, para não rebaixar cada recarga a um novo
    // download de vários MB (ex.: runtimes WASM).
    const bool source = type.startsWith("text/") || type.startsWith("application/javascript")
                        || type.startsWith("application/json") || type.startsWith("application/xml");
    const QByteArray cache = source ? QByteArray() : QByteArrayLiteral("max-age=30");
    writeResponse(sock, 200, "OK", type, body, m_coi ? kCoiHeaders : QByteArray(), cache);
}

static QByteArray withContentLength(const QByteArray &headers, int len)
{
    QByteArray out;
    bool set = false;
    for (const QByteArray &raw : headers.split('\n')) {
        QByteArray l = raw;
        if (l.endsWith('\r'))
            l.chop(1);
        if (l.isEmpty())
            continue;
        if (l.toLower().startsWith("content-length:")) {
            out += "Content-Length: " + QByteArray::number(len) + "\r\n";
            set = true;
        } else {
            out += l + "\r\n";
        }
    }
    if (!set)
        out += "Content-Length: " + QByteArray::number(len) + "\r\n";
    if (out.endsWith("\r\n"))
        out.chop(2);
    return out;
}

// Encaminha a requisição ao backend (ex.: php -S) e injeta o live-reload nas
// respostas HTML. Totalmente assíncrono: nenhuma espera bloqueante no laço de
// eventos, para que a interface não trave enquanto o backend responde.
void PreviewServer::proxyTo(QTcpSocket *client, const QByteArray &request)
{
    QPointer<QTcpSocket> clientPtr(client);
    auto *back = new QTcpSocket(this);
    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    auto resp = std::make_shared<QByteArray>();
    auto finished = std::make_shared<bool>(false);

    auto cleanup = [back, timer, finished]() {
        if (*finished)
            return;
        *finished = true;
        back->disconnect();
        timer->stop();
        timer->deleteLater();
        back->deleteLater();
    };

    connect(timer, &QTimer::timeout, this, [this, clientPtr, resp, cleanup]() {
        if (clientPtr) {
            if (resp->isEmpty())
                writeResponse(clientPtr, 504, "Gateway Timeout", "text/plain", "Preview backend timed out\n");
            else
                finishProxyResponse(clientPtr, *resp); // entrega o que chegou
        }
        cleanup();
    });
    connect(back, &QTcpSocket::connected, this, [back, request]() {
        // Cabeçalhos hop-by-hop do navegador saem; "Connection: close" marca o fim
        // da resposta e, sem Accept-Encoding, o HTML chega sem gzip (o script de
        // live-reload é injetado no texto).
        const int he = request.indexOf("\r\n\r\n");
        const QList<QByteArray> lines = (he >= 0 ? request.left(he) : request).split('\n');
        QByteArray out;
        for (int i = 0; i < lines.size(); ++i) {
            QByteArray l = lines.at(i);
            if (l.endsWith('\r'))
                l.chop(1);
            const QByteArray low = l.toLower();
            if (i > 0 && (low.startsWith("connection:") || low.startsWith("keep-alive:")
                          || low.startsWith("proxy-connection:") || low.startsWith("accept-encoding:")
                          || low.startsWith("upgrade:")))
                continue;
            if (!l.isEmpty())
                out += l + "\r\n";
        }
        out += "Connection: close\r\n\r\n";
        back->write(out);
    });
    connect(back, &QTcpSocket::readyRead, this, [back, resp, timer]() {
        *resp += back->readAll();
        timer->start(15000); // enquanto chegam dados, adia o timeout
    });
    connect(back, &QTcpSocket::disconnected, this, [this, clientPtr, resp, cleanup]() {
        if (clientPtr)
            finishProxyResponse(clientPtr, *resp);
        cleanup();
    });
    connect(back, &QTcpSocket::errorOccurred, this,
            [this, clientPtr, resp, cleanup](QAbstractSocket::SocketError e) {
        if (e == QAbstractSocket::RemoteHostClosedError)
            return; // fim normal da resposta: tratado em disconnected
        if (resp->isEmpty() && clientPtr)
            writeResponse(clientPtr, 502, "Bad Gateway", "text/plain", "Preview backend not reachable\n");
        cleanup();
    });

    timer->start(15000);
    back->connectToHost(m_backendHost, m_backendPort);
}

void PreviewServer::finishProxyResponse(QTcpSocket *client, const QByteArray &resp)
{
    if (resp.isEmpty()) {
        writeResponse(client, 502, "Bad Gateway", "text/plain", "Empty response from backend\n");
        return;
    }
    const int rhe = resp.indexOf("\r\n\r\n");
    if (rhe < 0) {
        client->write(resp);
        client->disconnectFromHost();
        return;
    }
    QByteArray headers = resp.left(rhe);
    QByteArray body = resp.mid(rhe + 4);
    const QByteArray lower = headers.toLower();
    const bool isHtml = lower.contains("content-type: text/html");
    const bool chunked = lower.contains("transfer-encoding: chunked");
    if (m_mode != Never && isHtml && !chunked) {
        body = injectReload(body);
        headers = withContentLength(headers, body.size());
    }
    if (m_coi) {
        // Substitui quaisquer cabeçalhos de isolamento do backend pelos nossos.
        QByteArray filtered;
        for (const QByteArray &raw : headers.split('\n')) {
            QByteArray l = raw;
            if (l.endsWith('\r'))
                l.chop(1);
            const QByteArray low = l.toLower();
            if (low.startsWith("cross-origin-opener-policy:")
                || low.startsWith("cross-origin-embedder-policy:")
                || low.startsWith("cross-origin-resource-policy:"))
                continue;
            if (!l.isEmpty())
                filtered += l + "\r\n";
        }
        if (filtered.endsWith("\r\n"))
            filtered.chop(2);
        headers = filtered + "\r\n" + kCoiHeaders.chopped(2);
    }
    client->write(headers + "\r\n\r\n" + body);
    client->disconnectFromHost();
}

QByteArray PreviewServer::injectReload(const QByteArray &html) const
{
    // SSE: o browser mantém uma conexão aberta; o servidor envia "data: reload"
    // apenas quando o conteúdo muda — zero requisições periódicas.
    const QByteArray script =
        "\n<script>(function(){var es=new EventSource('/__slayer_live_sse__');"
        "es.onmessage=function(e){if(e.data==='reload')location.reload();};"
        "})();</script>\n";
    QByteArray out = html;
    const int pos = out.lastIndexOf("</body>");
    if (pos >= 0)
        out.insert(pos, script);
    else
        out += script;
    return out;
}

bool PreviewServer::hostAllowed(const QByteArray &request) const
{
    // Ligado em todas as interfaces (0.0.0.0 / ::): o usuário escolheu expor na rede.
    const QHostAddress bound(m_host);
    if (bound == QHostAddress(QHostAddress::AnyIPv4) || bound == QHostAddress(QHostAddress::AnyIPv6))
        return true;
    const int end = request.indexOf("\r\n\r\n");
    const QList<QByteArray> lines = request.left(end < 0 ? request.size() : end).split('\n');
    QByteArray host;
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray l = lines.at(i).trimmed();
        if (l.toLower().startsWith("host:")) {
            host = l.mid(5).trimmed().toLower();
            break;
        }
    }
    if (host.isEmpty())
        return false;
    const QByteArray port = ':' + QByteArray::number(m_port);
    const QByteArray mine = m_host.toLower().toUtf8();
    for (const QByteArray &name : {QByteArray("127.0.0.1"), QByteArray("localhost"), QByteArray("[::1]"), mine,
                                   QByteArray('[' + mine + ']')}) {
        if (host == name || host == name + port)
            return true;
    }
    return false;
}

QString PreviewServer::siteRoot(const QString &filePath, const QString &html, const QStringList &allowedDirs)
{
    // Caminho canônico (symlinks resolvidos); se não existir, o absoluto.
    const auto canon = [](const QString &dir) {
        const QString c = QDir(dir).canonicalPath();
        return c.isEmpty() ? QDir(dir).absolutePath() : c;
    };
    QStringList tops; // pastas permitidas, canônicas (vazio = permissivo)
    for (const QString &d : allowedDirs) {
        QString c = canon(QDir::cleanPath(d.startsWith(QLatin1String("~/")) ? QDir::homePath() + d.mid(1) : d));
        if (c.endsWith(QLatin1Char('/')) && c.size() > 1)
            c.chop(1);
        tops << c;
    }
    const auto inside = [&tops](const QString &c) {
        for (const QString &t : tops)
            if (c == t || t == QLatin1String("/") || c.startsWith(t + QLatin1Char('/')))
                return true;
        return false;
    };
    const bool restricted = !tops.isEmpty();

    const QString fileDir = QFileInfo(filePath).absolutePath();
    if (restricted && !inside(canon(fileDir)))
        return QString(); // a própria página está fora das pastas permitidas
    QString root = fileDir;
    static const QRegularExpression re(QStringLiteral("(?:href|src)\\s*=\\s*[\"']/([^/\"'?#]+)"));
    QSet<QString> segs;
    for (auto it = re.globalMatch(html); it.hasNext();)
        segs.insert(it.next().captured(1));
    if (!segs.isEmpty()) {
        QDir d(fileDir);
        int bestCount = 0;
        for (int up = 0; up <= 8; ++up) {
            if (restricted && !inside(canon(d.absolutePath())))
                break; // não sobe além das pastas permitidas
            int count = 0;
            for (const QString &seg : std::as_const(segs))
                if (d.exists(seg))
                    ++count;
            if (count > bestCount) {
                bestCount = count;
                root = d.absolutePath();
            }
            if (!d.cdUp())
                break;
        }
    }
    return root;
}
