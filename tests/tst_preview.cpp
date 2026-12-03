#include "../src/PreviewServer.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

class TestPreview : public QObject
{
    Q_OBJECT

    static QByteArray get(quint16 port, const QByteArray &path, QByteArray host = {})
    {
        if (host.isEmpty())
            host = "127.0.0.1:" + QByteArray::number(port);
        QTcpSocket c;
        c.connectToHost(QStringLiteral("127.0.0.1"), port);
        if (!c.waitForConnected(2000))
            return {};
        c.write("GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\n\r\n");
        QByteArray resp;
        QElapsedTimer t;
        t.start();
        while (c.state() == QAbstractSocket::ConnectedState && t.elapsed() < 3000) {
            QCoreApplication::processEvents();
            c.waitForReadyRead(20);
            resp += c.readAll();
        }
        return resp + c.readAll();
    }

private Q_SLOTS:
    void servesOnlyInsideRoot()
    {
        QTemporaryDir tmp;
        QDir(tmp.path()).mkpath("site");
        QDir(tmp.path()).mkpath("site-secret"); // vizinha com o mesmo prefixo
        auto write = [](const QString &path, const QByteArray &data) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(data);
        };
        write(tmp.filePath("site/index.html"), "<p>ok</p>");
        write(tmp.filePath("site-secret/password.txt"), "TOP SECRET");

        PreviewServer server;
        QVERIFY(server.start(tmp.filePath("site"), QStringLiteral("127.0.0.1"), 0));
        QVERIFY(get(server.port(), "/").startsWith("HTTP/1.1 200"));
        for (const QByteArray &bad : {QByteArray("/../site-secret/password.txt"),
                                      QByteArray("/%2e%2e/site-secret/password.txt"),
                                      QByteArray("../site-secret/password.txt"), QByteArray("/../../etc/hostname")}) {
            const QByteArray resp = get(server.port(), bad);
            QVERIFY2(resp.startsWith("HTTP/1.1 403"), bad.constData());
            QVERIFY(!resp.contains("TOP SECRET"));
        }
    }

    // Host estranho (DNS rebinding), arquivos ocultos e symlink para fora da raiz: 403.
    void rejectsForeignHostHiddenFilesAndSymlinks()
    {
        QTemporaryDir tmp;
        QDir(tmp.path()).mkpath("site/.git");
        QDir(tmp.path()).mkpath("outside");
        auto write = [](const QString &path, const QByteArray &data) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(data);
        };
        write(tmp.filePath("site/index.html"), "<p>ok</p>");
        write(tmp.filePath("site/.env"), "TOKEN=1");
        write(tmp.filePath("site/.git/config"), "[core]");
        write(tmp.filePath("outside/secret.txt"), "TOP SECRET");
        QVERIFY(QFile::link(tmp.filePath("outside"), tmp.filePath("site/link")));
        PreviewServer server;
        QVERIFY(server.start(tmp.filePath("site"), QStringLiteral("127.0.0.1"), 0));
        QVERIFY(get(server.port(), "/").startsWith("HTTP/1.1 200"));
        QVERIFY(get(server.port(), "/", "localhost:" + QByteArray::number(server.port())).startsWith("HTTP/1.1 200"));
        QVERIFY(get(server.port(), "/", "evil.example").startsWith("HTTP/1.1 403"));
        QVERIFY(get(server.port(), "/", "evil.example:" + QByteArray::number(server.port())).startsWith("HTTP/1.1 403"));
        for (const QByteArray &hidden : {QByteArray("/.env"), QByteArray("/.git/config"), QByteArray("/%2egit/config")})
            QVERIFY2(get(server.port(), hidden).startsWith("HTTP/1.1 403"), hidden.constData());
        const QByteArray viaLink = get(server.port(), "/link/secret.txt");
        QVERIFY(viaLink.startsWith("HTTP/1.1 403"));
        QVERIFY(!viaLink.contains("TOP SECRET"));
    }

    // Raiz do site: livre por padrão (sobe até a pasta com os caminhos absolutos,
    // mesmo fora do HOME); com pastas permitidas, nunca sai delas.
    void siteRootHonorsAllowedFolders()
    {
        QTemporaryDir tmp;
        const QString site = tmp.filePath(QStringLiteral("disk/work/website"));
        QDir().mkpath(site + QStringLiteral("/dist"));
        QDir().mkpath(site + QStringLiteral("/disciplines/x"));
        const QString page = site + QStringLiteral("/disciplines/x/a.html");
        const QString html = QStringLiteral("<link href=\"/dist/reveal.css\">");
        // Padrão (lista vazia): permissivo, como antes.
        QCOMPARE(PreviewServer::siteRoot(page, html), site);
        // Permitido acima do site: sobe normalmente.
        QCOMPARE(PreviewServer::siteRoot(page, html, {tmp.filePath(QStringLiteral("disk"))}), site);
        // Permitido só a pasta da página: não sobe.
        QCOMPARE(PreviewServer::siteRoot(page, html, {site + QStringLiteral("/disciplines")}),
                 site + QStringLiteral("/disciplines/x"));
        // Página fora de todas as pastas permitidas: recusa.
        QVERIFY(PreviewServer::siteRoot(page, html, {tmp.filePath(QStringLiteral("other"))}).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestPreview)
#include "tst_preview.moc"
