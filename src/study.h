#pragma once
#include "engine.h"
#include <QWidget>

// Dedicated study build only. A data record is one SIP message accepted by
// the room bridge. Exported PDU (DLT 252) contains no synthetic IP/UDP header.
class StudyCapture : public QObject {
    QFile file, events;
    QTimer sample;
    static void tag(QDataStream &s, quint16 code, quint32 value) { s << code << quint16(4) << value; }
    static QByteArray pdu(const QByteArray &msg, quint16 src, quint16 dst) {
        QByteArray bytes;
        QDataStream s(&bytes, QIODevice::WriteOnly);
        tag(s, 12, 0x73697000); // sip followed by NUL
        tag(s, 20, 0x7f000001);
        tag(s, 21, 0x7f000001);
        tag(s, 24, 3); // UDP port type
        tag(s, 25, src);
        tag(s, 26, dst);
        s << quint32(0);
        return bytes + msg;
    }

  public:
    void attach(Engine &e, QWidget &window) {
        const QString folder = QDir::cleanPath(QCoreApplication::applicationDirPath() +
                                               (e.cfg.lab ? "/../tests/results" : "/../captures"));
        const auto name = QString(e.cfg.lab ? "test-sip-" : "room-sip-") +
                          QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + "-" +
                          e.cfg.user;
        file.setFileName(folder + "/" + name + ".pcap");
        events.setFileName(folder + "/" + name + ".log");
        if (!QDir().mkpath(folder) || !file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            window.setWindowTitle("抓包未启动，请检查 captures 的写入权限");
            e.note("无法创建 SIP 记录");
            return;
        }
        events.open(QIODevice::WriteOnly | QIODevice::NewOnly);
        window.setWindowTitle("正在记录跨网 SIP / SDP    " + name + ".pcap");
        connect(&e, &Engine::eventLine, this, [this](const QString &line) {
            if (events.isOpen()) {
                events.write(line.toUtf8() + "\n");
                events.flush();
            }
        });
        e.note("本机信令桥记录  " + name + ".pcap");
        connect(e.link, &RoomLink::forwarded, this,
                [this, &e, &window](const QByteArray &msg, quint16 src, quint16 dst) {
                    if (!file.isOpen())
                        return;
                    const auto now = QDateTime::currentMSecsSinceEpoch();
                    const auto b = pdu(msg, src, dst);
                    QDataStream out(&file);
                    out.setByteOrder(QDataStream::LittleEndian);
                    if (file.pos() == 0)
                        out << quint32(0xa1b2c3d4) << quint16(2) << quint16(4) << quint32(0)
                            << quint32(0) << quint32(65535) << quint32(252);
                    out << quint32(now / 1000) << quint32((now % 1000) * 1000) << quint32(b.size())
                        << quint32(b.size());
                    if (out.writeRawData(b.constData(), b.size()) != b.size() ||
                        out.status() != QDataStream::Ok || !file.flush()) {
                        file.close();
                        window.setWindowTitle("信令写入失败，请检查磁盘空间");
                        e.note("写入失败，已停止信令记录");
                    }
                });
        connect(&sample, &QTimer::timeout, this, [this, &e] {
            if (!events.isOpen() || !e.online)
                return;
            QString line = QTime::currentTime().toString("HH:mm:ss.zzz");
            for (const auto *p : {&e.audio, &e.picture})
                if (!p->codec.isEmpty())
                    line += QString("  %1 tx=%2 rx=%3 loss=%4 jitter_ms=%5")
                                .arg(p->codec)
                                .arg(p->tx)
                                .arg(p->rx)
                                .arg(p->loss)
                                .arg(p->jitter);
            events.write(line.toUtf8() + "\n");
            events.flush();
        });
        sample.start(1000);
    }
    ~StudyCapture() override {
        if (file.isOpen() && file.size() == 0)
            file.remove();
    }
};
