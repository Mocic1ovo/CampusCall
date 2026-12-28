#include "room.h"
#include <QNetworkDatagram>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <winhttp.h>

QString RoomConfig::endpoint() {
    QFile f(QCoreApplication::applicationDirPath() + "/signal.txt");
    if (!f.open(QFile::ReadOnly))
        return {};
    QString h = QString::fromLatin1(f.read(240)).trimmed().toLower();
    return QRegularExpression("^campuscall-signal[.][a-z0-9-]+[.]workers[.]dev$").match(h).hasMatch()
               ? h
               : QString();
}
QByteArray RoomConfig::ownerKey(const QString &host) {
    QFile file(QCoreApplication::applicationDirPath() + "/data/host.bin");
    if (!file.open(QFile::ReadOnly))
        return {};
    auto bytes = file.read(4096);
    DATA_BLOB in{DWORD(bytes.size()), reinterpret_cast<BYTE *>(bytes.data())}, out{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
        return {};
    QByteArray buf(reinterpret_cast<char *>(out.pbData), int(out.cbData));
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    auto parts = buf.split(' ');
    if (parts.size() != 2 || parts[0] != host.toLatin1() || parts[1].size() != 44)
        return {};
    return parts[1];
}
namespace {
struct Http {
    HINTERNET h;
    ~Http() {
        if (h)
            WinHttpCloseHandle(h);
    }
};
} // namespace
void RoomSocket::finish() {
    requestInterruption();
    writeMessage("leave", false);
}
bool RoomSocket::writeMessage(QByteArray payload, bool binary) {
    QMutexLocker guard(&mutex);
    return handle && WinHttpWebSocketSend(handle,
                                          binary ? WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE
                                                 : WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,
                                          payload.data(), DWORD(payload.size())) == NO_ERROR;
}
void RoomSocket::run() {
    auto failed = [&](DWORD err) {
        emit offline("连接失败 · Windows " + QString::number(err) + "，请检查网络后重新进房");
    };
    Http session{WinHttpOpen(L"CampusCall/2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                             WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.h) {
        failed(GetLastError());
        return;
    }
    WinHttpSetTimeouts(session.h, 5000, 7000, 5000, 12000);
    Http server{
        WinHttpConnect(session.h, config.host.toStdWString().c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!server.h) {
        failed(GetLastError());
        return;
    }
    Http req{WinHttpOpenRequest(server.h, L"GET", L"/v1/call", nullptr, WINHTTP_NO_REFERER,
                                WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    if (!req.h) {
        failed(GetLastError());
        return;
    }
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)) ||
        !WinHttpSetOption(req.h, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0)) {
        failed(GetLastError());
        return;
    }
    QString headers =
        "X-CC-Room: " + config.code + "\r\nX-CC-Side: " + (config.owner ? "A" : "B") + "\r\n";
    if (config.owner)
        headers += "X-CC-Owner: " + QString::fromLatin1(RoomConfig::ownerKey(config.host)) + "\r\n";
    if (!WinHttpSendRequest(req.h, headers.toStdWString().c_str(), DWORD(-1), nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(req.h, nullptr)) {
        failed(GetLastError());
        return;
    }
    DWORD status = 0, size = sizeof(status);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    if (status != 101) {
        emit offline(status == 403   ? "房主凭据不可用"
                     : status == 409 ? "房间已被占用，请先退出旧房间"
                     : status == 404 ? "邀请码无效或房主已离开"
                                     : "信令服务返回 HTTP " + QString::number(status));
        return;
    }
    Http ws{WinHttpWebSocketCompleteUpgrade(req.h, 0)};
    if (!ws.h) {
        failed(GetLastError());
        return;
    }
    DWORD timeout = 1500;
    WinHttpSetOption(ws.h, WINHTTP_OPTION_WEB_SOCKET_CLOSE_TIMEOUT, &timeout, sizeof(timeout));
    {
        QMutexLocker guard(&mutex);
        handle = ws.h;
    }
    QByteArray msg;
    while (!isInterruptionRequested()) {
        char buf[8192];
        DWORD got = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
        DWORD err = WinHttpWebSocketReceive(ws.h, buf, sizeof(buf), &got, &type);
        if (err || type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE || msg.size() + got > 16384)
            break;
        msg.append(buf, int(got));
        if (type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE ||
            type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) {
            emit received(msg, type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE);
            msg.clear();
        }
    }
    {
        QMutexLocker guard(&mutex);
        handle = nullptr;
    }
    WinHttpWebSocketClose(ws.h, 1000, nullptr, 0);
    emit offline("房间连接已断开，请重新进入");
}
RoomLink::~RoomLink() {
    // A slow Windows network stack must not hold up the Qt event loop on exit.
    disconnect(channel, nullptr, this, nullptr);
    channel->finish();
    if (channel->wait(550))
        delete channel;
    else {
        connect(channel, &QThread::finished, channel, &QObject::deleteLater, Qt::QueuedConnection);
        if (channel->isFinished())
            channel->deleteLater();
    }
}
RoomLink::RoomLink(RoomConfig c) : channel(new RoomSocket(c)) {
    connect(channel, &RoomSocket::received, this, &RoomLink::packet, Qt::QueuedConnection);
    connect(channel, &RoomSocket::offline, this, &RoomLink::fail, Qt::QueuedConnection);
    connect(&udp, &QUdpSocket::readyRead, this, [this] {
        while (udp.hasPendingDatagrams()) {
            auto d = udp.receiveDatagram();
            if (!paired || d.senderAddress() != QHostAddress::LocalHost || d.senderPort() != sipPort)
                continue;
            if (!channel->writeMessage(d.data(), true))
                fail("信令发送失败，请重进房间");
#ifdef CAMPUS_STUDY
            else
                emit forwarded(d.data(), sipPort, udp.localPort());
#endif
        }
    });
    connect(&ping, &QTimer::timeout, this, [this] {
        if (last.elapsed() > 51000 || !channel->writeMessage("ping", false))
            fail("信令连接超时，请重进房间");
    });
}
void RoomLink::open(const RoomConfig &c) {
    if (!udp.bind(QHostAddress::LocalHost, quint16(c.bridge()), QUdpSocket::DontShareAddress)) {
        fail("本机房间端口被占用，请关闭重复窗口");
        return;
    }
    channel->start();
}
void RoomLink::fail(QString s) {
    if (failed)
        return;
    paired = false;
    failed = true;
    ping.stop();
    emit status(s, false);
}
void RoomLink::initialized(quint16 port) {
    sipPort = port;
    if (!channel->writeMessage("ready", false))
        fail("房间初始化失败");
}
void RoomLink::packet(QByteArray msg, bool binary) {
    if (failed)
        return;
    last.start();
    if (binary) {
        if (paired && sipPort && msg.size() <= 16384) {
            const auto n = udp.writeDatagram(msg, QHostAddress::LocalHost, sipPort);
#ifdef CAMPUS_STUDY
            if (n == msg.size())
                emit forwarded(msg, udp.localPort(), sipPort);
#else
            Q_UNUSED(n);
#endif
        }
        return;
    }
    auto obj = QJsonDocument::fromJson(msg).object();
    QString type = obj["type"].toString();
    if (type == "setup" && !ping.isActive()) {
        ping.start(20000);
        emit setup(obj["username"].toString(), obj["password"].toString(), obj["turnError"].toBool());
    } else if (type == "paired") {
        paired = true;
        emit status("双方已就绪，可以呼叫", true);
    } else if (type == "waiting" || type == "left") {
        paired = false;
        emit status(type == "left" ? "对方已退出，等待重新加入" : "已入房，等待对方加入", false);
    }
}
