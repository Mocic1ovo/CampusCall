#pragma once
#include <QtCore>
#include <QUdpSocket>

struct RoomConfig {
    QString host, code;
    bool owner = false;
    bool active() const { return !code.isEmpty(); }
    int bridge(bool remote = false) const { return owner != remote ? 31561 : 31562; }
    QString peer() const { return owner ? "1002" : "1001"; }
    static QString endpoint();
    static QByteArray ownerKey(const QString &host);
};

// WinHTTP provides system certificate validation and the Windows proxy settings.
class RoomSocket : public QThread {
    Q_OBJECT
    RoomConfig config;
    QMutex mutex;
    void *handle = nullptr;
    void run() override;

  public:
    explicit RoomSocket(RoomConfig c) : config(c) {}
    void finish();
    bool writeMessage(QByteArray payload, bool binary);
  signals:
    void received(QByteArray, bool);
    void offline(QString);
};
class RoomLink : public QObject {
    Q_OBJECT
    RoomSocket *channel;
    QUdpSocket udp;
    QTimer ping;
    QElapsedTimer last;
    quint16 sipPort = 0;
    bool paired = false, failed = false;
    void packet(QByteArray, bool);
    void fail(QString);

  public:
    explicit RoomLink(RoomConfig c);
    ~RoomLink() override;
    void open(const RoomConfig &c);
    void initialized(quint16 port);
  signals:
    void setup(QString user, QString password, bool turnError);
    void status(QString, bool);
#ifdef CAMPUS_STUDY
    void forwarded(QByteArray, quint16, quint16);
#endif
};
