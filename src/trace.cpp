#include <QtCore>
#include <atomic>
// Only a synthetic, explicitly selected pair on 127.0.0.1 opts in.
// PJLIB calls this after a successful sendto. Save only the UDP payload
// plus endpoint metadata. No system-wide capture or microphone data.
static QMutex guard;
static QFile trace;
static std::atomic<bool> enabled{false};
void labTrace(QString path) {
    QMutexLocker lock(&guard);
    enabled = false;
    if (trace.isOpen())
        trace.close();
    if (path.isEmpty())
        return;
    trace.setFileName(path);
    enabled = trace.open(QFile::WriteOnly);
}
extern "C" void campus_datagram(unsigned src, unsigned dst, const void *data, int bytes) {
    if (!enabled || bytes <= 0 || bytes > 65507)
        return;
    auto allowed = [](unsigned n) {
        return n == 15060 || n == 15062 || (n >= 24000 && n <= 24016) || (n >= 25000 && n <= 25016);
    };
    if (!allowed(src) || !allowed(dst))
        return;
    QMutexLocker lock(&guard);
    if (!enabled)
        return;
    QDataStream s(&trace);
    s << QDateTime::currentMSecsSinceEpoch() << quint16(src) << quint16(dst) << quint16(bytes);
    s.writeRawData(static_cast<const char *>(data), bytes);
}
