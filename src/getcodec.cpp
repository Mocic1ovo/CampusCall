// Download Cisco's unmodified binary separately to the end user's machine.
#include <QtCore>
#include <bzlib.h>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    const auto directory = app.applicationDirPath();
    const auto target = directory + "/openh264.dll";
    auto sha = [](const QByteArray &bytes) {
        return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
    };
    const QByteArray expected = "2076cb5675ec6c1a4c70e7a2a322552f547b6eeed649d6dfcd9e02a543b24691";
    QFile existing(target);
    if (existing.open(QFile::ReadOnly)) {
        if (sha(existing.readAll()) == expected)
            return 0;
        qWarning("Unexpected DLL. Existing file kept.");
        return 1;
    }
    if (!app.arguments().contains("--download")) {
        qWarning("Use the included setup script to install the video component.");
        return 2;
    }
    QProcess curl;
    curl.start(qEnvironmentVariable("SystemRoot") + "/System32/curl.exe",
               QStringList{"-q", "-fsS", "--max-time", "60", "--retry", "1",
                           "https://ciscobinary.openh264.org/openh264-2.6.0-win64.dll.bz2"});
    if (!curl.waitForFinished(130000) || curl.exitCode() != 0)
        return 3;
    QByteArray compressed = curl.readAllStandardOutput();
    if (sha(compressed) != "dab5f2a872777f9a58b69bfa9fbcf20d9f82f2d6ec91383fd70bff49bd34ac9f")
        return 4;
    unsigned len = 978520;
    QByteArray dll(int(len), 0);
    if (BZ2_bzBuffToBuffDecompress(dll.data(), &len, compressed.data(), compressed.size(), 0, 0) !=
            BZ_OK ||
        len != 978520 || sha(dll) != expected)
        return 5;
    QSaveFile out(target);
    if (!out.open(QFile::WriteOnly) || out.write(dll) != dll.size() || !out.commit())
        return 6;
    qInfo("OpenH264 ready.");
    return 0;
}
