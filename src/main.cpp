#include "runner.h"
#include "window.h"
#ifdef CAMPUS_STUDY
#include "study.h"
#endif
void labTrace(QString);
#include <QNetworkInterface>

int main(int argc, char **argv) {
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication a(argc, argv);
    a.setApplicationName("CampusCall");
    a.setFont(QFont("Microsoft YaHei UI", 10));
    QStringList args = a.arguments();
    auto value = [&](QString option) {
        int i = args.indexOf(option);
        return i < 0 ? QString() : args.value(i + 1);
    };
    QString lab = value("--lab"), mode = value("--mode");
    const bool demo = mode == "demo" && !lab.isEmpty();
    if (!lab.isEmpty() &&
        (!QStringList{"A", "B"}.contains(lab) ||
         !QStringList{"video", "voice", "ice", "reject", "demo", "cloud"}.contains(mode)))
        return 1;
    Config c;
    c.lab = lab == "A" || lab == "B";
#ifdef CAMPUS_STUDY
    if (!c.lab && QMessageBox::question(nullptr, "跨网信令抓包",
        "请先取得通话双方同意。进入跨网房间后，将在项目 captures 目录记录 SIP 和 SDP，含地址及临时 ICE 凭据。不会保存音视频内容。\n\n确认开始本次记录？",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return 0;
#endif
    QString home = QCoreApplication::applicationDirPath();
    QString base = home + (c.lab && !demo ? "/../tests/results/" : "/data/");
    QDir().mkpath(base);
    QString out = base + mode + "-" + lab;
    QSettings prefs(base + (c.lab ? "lab.ini" : "profile.ini"), QSettings::IniFormat);
    prefs.setIniCodec("UTF-8");
    if (c.lab) {
        if (!demo && mode != "cloud")
            labTrace(out + ".udp");
        c.ip = "127.0.0.1";
        c.user = lab == "A" ? "1001" : "1002";
        c.port = lab == "A" ? 15060 : 15062;
        c.rtp = lab == "A" ? 24000 : 25000;
        c.ice = mode == "ice";
        if (mode == "cloud") {
            c.room = {RoomConfig::endpoint(), qEnvironmentVariable("CAMPUS_TEST_ROOM"), lab == "A"};
            if (c.room.host.isEmpty() ||
                !QRegularExpression("^[0-9a-f]{32}$").match(c.room.code).hasMatch())
                return 4;
            c.ip = adapters().first();
        }
    } else {
        c = loadConfig(prefs);
    }
    for (;;) {
        Engine e(c);
        Window w(e, prefs, c);
#ifdef CAMPUS_STUDY
        w.setWindowTitle("CampusCall    跨网信令抓包    仅保存 SIP / SDP");
        StudyCapture capture;
#endif
        if ((c.lab && !demo) || args.contains("--preview") || args.contains("--check-restart"))
            w.setAttribute(Qt::WA_DontShowOnScreen);
        if (demo)
            w.demoMode(lab);
        w.show();
        if (c.lab && !demo) {
            e.logFile.setFileName(out + ".log");
            e.logFile.open(QFile::WriteOnly);
            if (mode != "cloud") {
                e.wire.setFileName(out + ".sip");
                e.wire.open(QFile::WriteOnly);
            }
        }
        if (c.room.active()) {
            if (c.lab) {
                QObject::connect(&e, &Engine::roomReady, &e, [&] { testPlan(e, &w, mode, out); });
                QTimer::singleShot(52000, &e, [&] { a.exit(5); });
            }
            e.connectRoom();
#ifdef CAMPUS_STUDY
            capture.attach(e, w);
#endif
        } else if (!e.start() && c.lab) {
            if (demo)
                QMessageBox::warning(&w, "演示启动失败", e.lastError);
            return 2;
        }
        if (c.lab && !demo && mode != "cloud")
            testPlan(e, &w, mode, out);
        if (args.contains("--check-restart")) {
            if (!e.ready)
                return 3;
            static int cycle = 0;
            QTimer::singleShot(450, &w, [&] { a.exit(++cycle == 2 ? 0 : 42); });
        }
        if (args.contains("--preview"))
            QTimer::singleShot(700, &w, [&] {
                w.grab().save(home + "/../tests/results/home.png");
                a.quit();
            });
        int rc = a.exec();
        e.stop();
        if (c.lab)
            labTrace({});
        if (rc != 42)
            return rc;
    }
}
