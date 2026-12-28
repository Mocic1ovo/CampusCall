#pragma once
#include <pjsua-lib/pjsua.h>
#include <pjmedia/tonegen.h>
#include <QtCore>
#include <QImage>
#include <atomic>
#include "room.h"

struct Config {
    RoomConfig room;
    QString user = "1001", server, password, stun, turn, turnUser, turnPassword, ip;
    int port = 5060, rtp = 4000;
    bool ice = false, lab = false, h264 = true;
};
struct Stream {
    QString codec, route;
    unsigned tx = 0, rx = 0, loss = 0;
    double jitter = 0;
};
struct Sink {
    pjmedia_port port{};
    int slot = -1, input = -1;
    QMutex mutex;
    QImage image;
    std::atomic<int> frames{0};
    bool init(pj_pool_t *pool);
    void link(int source);
    void reset();
    QImage latest();
};
class Engine : public QObject {
    Q_OBJECT
  public:
    Config cfg;
    int account = -1, call = -1, camera = -1, toneSlot = -1, audioSlot = -1, preview = -1;
    bool started = false, ready = false, inbound = false, online = false, video = false, muted = false,
         sending = false;
    bool pausedByUser = false;
    QString peer, device, registration, lastError;
    bool paired = false;
    RoomLink *link = nullptr;
    QString roomStatus;
    Stream audio, picture;
    Sink local, remote;
    QElapsedTimer duration;
    QFile logFile, wire;
    QTimer pump;
    pj_pool_t *pool = nullptr;
    pjmedia_port *tone = nullptr;
    explicit Engine(Config c);
    ~Engine();
    bool start();
    void connectRoom();
    void stop();
    void dial(QString uri, bool withVideo);
    void answer(bool withVideo);
    void end();
    void mute();
    void cameraToggle();
    void stats();
    void note(QString text);
    QString uri(QString input) const;
    static QString from(pj_str_t s);
    static bool validUser(QString s);
    static bool validHost(QString s);
  signals:
    void roomReady();
    void eventLine(QString);
    void changed(QString);
    void ringing();
    void finished(QString, bool, int, bool);

  private:
    bool check(pj_status_t status, QString action);
    void updateMedia();
    void state(int id, int code, int status, QString reason);
    static void incoming(int, int, pjsip_rx_data *);
    static void progress(int, pjsip_event *);
    static void media(int);
    static void registrationChanged(int);
    static void logger(int, const char *, int);
};
