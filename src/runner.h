#pragma once
#include "engine.h"
#include <QApplication>
#include <QWidget>

// All tests use synthetic sources. Only the explicit cloud test uses a live network.
inline void testPlan(Engine &e, QWidget *window, QString mode, QString out) {
    bool callee = e.cfg.room.active() ? !e.cfg.room.owner : e.cfg.port == 15062;
    bool video = mode != "voice";
    QObject::connect(&e, &Engine::ringing, &e, [&e, mode, video, window, out] {
        if (window)
            window->grab().save(out + "-incoming.png");
        QTimer::singleShot(450, &e, [&e, mode, video] {
            if (mode == "reject")
                e.end();
            else
                e.answer(video);
        });
    });
    QObject::connect(&e, &Engine::finished, &e, [&e](QString, bool, int, bool) {
        QTimer::singleShot(600, qApp, &QCoreApplication::quit);
    });
    if (!callee)
        QTimer::singleShot(600, &e, [&e, video] { e.dial("1002@127.0.0.1:15062", video); });
    auto t = new QTimer(&e);
    QObject::connect(t, &QTimer::timeout, &e, [&e, window, callee, mode, out, t, steps = 0]() mutable {
        if (!e.online)
            return;
        ++steps;
        e.stats();
        e.note(QString("MEDIA %1 tx=%2 rx=%3 loss=%4 jitter_ms=%5 %6 tx=%7 rx=%8 loss=%9")
                   .arg(e.audio.codec)
                   .arg(e.audio.tx)
                   .arg(e.audio.rx)
                   .arg(e.audio.loss)
                   .arg(e.audio.jitter)
                   .arg(e.picture.codec)
                   .arg(e.picture.tx)
                   .arg(e.picture.rx)
                   .arg(e.picture.loss));
        e.note(
            QString("FRAMES local=%1 remote=%2").arg(e.local.frames.load()).arg(e.remote.frames.load()));
        if (!callee && steps == 3) {
            e.mute();
            if (e.video)
                e.cameraToggle();
        }
        if (!callee && steps == 4) {
            e.mute();
            if (e.video)
                e.cameraToggle();
        }
        if (steps == 6 && window)
            window->grab().save(out + ".png");
        if (steps == 8 && !callee) {
            t->stop();
            e.end();
        }
    });
    t->start(1000);
    QTimer::singleShot(24000, qApp, &QCoreApplication::quit);
}
