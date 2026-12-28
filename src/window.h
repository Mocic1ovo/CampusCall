#pragma once
#include "view.h"
class Window : public QWidget {
    Engine &e;
    QSettings &s;
    Config &next;
    Stage *stage;
    QListWidget *people, *history;
    QLineEdit *target;
    QPushButton *voice, *video, *hang, *mute, *camera, *settings, *keypad;
    QLabel *title, *state, *meter, *devices, *emptyBook, *emptyLog;
    QPlainTextEdit *events;
    QWidget *keys;
    QString address;
    QTimer refresh;
    QStringList book, recent;
    QPushButton *rooms;
    void changeRoom() {
        if (e.call >= 0 || e.cfg.lab)
            return;
        if (e.cfg.room.active()) {
            next.room = {};
            QCoreApplication::exit(42);
            return;
        }
        QString host = RoomConfig::endpoint();
        if (host.isEmpty()) {
            QMessageBox::information(this, "跨网通话",
                                     "请将 signal.txt 与 CampusCall.exe 放到同一个文件夹。");
            return;
        }
        QDialog dialog(this);
        dialog.setWindowTitle("跨网通话");
        dialog.setMinimumWidth(454);
        auto layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(24, 22, 24, 24);
        layout->setSpacing(12);
        layout->addWidget(label("两人通话房间", 20, "#112142", true));
        layout->addWidget(
            label("双方可在不同网络。信令经过 "
                  "Cloudflare，音视频优先直连。\n仅与可信同学分享邀请码，媒体未启用端到端加密。",
                  13, "#516885"));
        auto ip = new QComboBox;
        ip->addItems(adapters());
        ip->removeItem(ip->findText("127.0.0.1"));
        if (ip->findText(next.ip) >= 0)
            ip->setCurrentText(next.ip);
        layout->addWidget(label("本机联网地址", 13, "#536480", true));
        layout->addWidget(ip);
        bool canHost = !RoomConfig::ownerKey(host).isEmpty();
        auto create = canHost ? button("创建房间  ·  分机 1001", "blue") : nullptr;
        if (create)
            layout->addWidget(create);
        auto code = new QLineEdit;
        code->setPlaceholderText("粘贴房主发来的邀请码");
        code->setMinimumHeight(34);
        code->setMaxLength(100);
        layout->addWidget(code);
        auto join = button("加入房间  ·  分机 1002", "green");
        layout->addWidget(join);
        join->setDefault(true);
        code->setFocus();
        auto status = label("服务地址  " + host, 12, "#627590");
        layout->addWidget(status);
        auto enter = [&](bool owner) {
            if (ip->currentText().isEmpty()) {
                status->setText("请检查网络连接");
                return;
            }
            QString token =
                owner ? QUuid::createUuid().toString(QUuid::Id128) : code->text().trimmed().toLower();
            if (token.startsWith("cc-"))
                token.remove(0, 3);
            if (!QRegularExpression("^[0-9a-f]{32}$").match(token).hasMatch()) {
                status->setText("请复制包含 CC- 前缀的完整邀请码");
                return;
            }
            if (e.call >= 0) {
                dialog.reject();
                return;
            }
            next.ip = ip->currentText();
            next.room = {host, token, owner};
            dialog.accept();
        };
        if (create)
            connect(create, &QPushButton::clicked, &dialog, [&] { enter(true); });
        connect(join, &QPushButton::clicked, &dialog, [&] { enter(false); });
        if (dialog.exec() == QDialog::Accepted)
            QCoreApplication::exit(42);
    }
    void showList(QListWidget *list, const QStringList &rows, QLabel *empty) {
        list->clear();
        empty->setVisible(rows.isEmpty());
        list->setVisible(!rows.isEmpty());
        for (auto row : rows) {
            auto v = row.split('|');
            if (v.size() != 2)
                continue;
            auto item = new QListWidgetItem(v[0] + "\n" + v[1], list);
            item->setData(Qt::UserRole, v[1]);
            item->setToolTip(v[1]);
            item->setSizeHint({0, 52});
        }
    }
    void addContact() {
        bool ok = false;
        auto addr = QInputDialog::getText(this, "添加联系人", "对方的 SIP 地址或 IP:端口",
                                          QLineEdit::Normal, target->text(), &ok);
        if (!ok)
            return;
        QString dest = e.uri(addr).mid(4);
        if (dest.isEmpty()) {
            info("地址格式应为 1002@192.168.1.8:5060");
            return;
        }
        QString name = QInputDialog::getText(this, "添加联系人", "备注名", QLineEdit::Normal,
                                             dest.section('@', 0, 0), &ok)
                           .trimmed();
        if (!ok || name.isEmpty())
            return;
        name.replace('|', ' ');
        book.removeAll(name + "|" + dest);
        book.prepend(name.left(24) + "|" + dest);
        s.setValue("contacts", book);
        showList(people, book, emptyBook);
        target->setText(dest);
    }
    void info(QString text) {
        state->setText(text);
        state->setToolTip(text);
    }
    void updateState(QString status) {
        stage->status = status;
        info(status);
        bool idle = e.call < 0, inc = e.inbound && !e.online && !idle;
        title->setText(idle ? "发起通话" : inc ? "收到来电" : e.online ? "正在通话" : "呼叫中");
        target->setEnabled(idle && !e.cfg.room.active());
        if (!idle)
            target->setText(e.peer);
        settings->setEnabled(idle && !e.cfg.lab && !e.cfg.room.active());
        rooms->setEnabled(idle && !e.cfg.lab);
        keypad->setEnabled(idle);
        if (!idle)
            keys->hide();
        voice->setVisible(idle || inc);
        video->setVisible(idle || (inc && e.video));
        voice->setText(inc ? " 语音接听" : " 语音呼叫");
        video->setText(inc ? " 视频接听" : " 视频呼叫");
        bool callable = e.ready && (!e.cfg.room.active() || e.paired);
        voice->setEnabled(callable);
        video->setEnabled(callable && e.camera >= 0);
        video->setToolTip(e.camera < 0 ? "未检测到摄像头，连接后请重新启动" : "使用摄像头和麦克风");
        hang->setVisible(!idle);
        hang->setText(inc ? "拒接" : e.online ? "挂断" : "取消呼叫");
        mute->setVisible(e.online);
        mute->setText(e.muted ? " 恢复声音" : " 麦克风静音");
        camera->setVisible(e.online && e.video);
        camera->setText(e.sending ? " 暂停视频" : " 恢复视频");
        devices->setText((e.ready ? e.registration : "未连接") + "  ·  " +
                         (!e.cfg.h264     ? "视频已禁用"
                          : e.camera >= 0 ? e.device
                                          : "无摄像头"));
        if (idle)
            meter->setText("UDP  " + QString::number(e.cfg.port) + "      RTP  " +
                           QString::number(e.cfg.rtp) + " 起");
        if (idle && e.cfg.room.active()) {
            meter->setText(e.cfg.turn.isEmpty() ? "Cloudflare  ·  ICE / STUN  ·  仅尝试直连"
                                                : "Cloudflare  ·  ICE / STUN  ·  已获取 TURN 凭据");
            target->setText(e.cfg.room.peer());
        }
        stage->update();
    }
    void poll() {
        if (!e.online)
            return;
        e.stats();
        auto a = e.audio, v = e.picture;
        QString text = QString("%1   ↑ %2   ↓ %3     丢包 %4     抖动 %5 ms")
                           .arg(a.codec)
                           .arg(a.tx)
                           .arg(a.rx)
                           .arg(a.loss)
                           .arg(a.jitter, 0, 'f', 1);
        if (e.video)
            text +=
                QString("      %1   ↑ %2   ↓ %3   丢包 %4").arg(v.codec).arg(v.tx).arg(v.rx).arg(v.loss);
        meter->setText(text);
        if (e.cfg.room.active() && e.duration.elapsed() > 9000 &&
            (a.rx == 0 || (e.video && v.rx == 0))) {
            info(a.rx == 0 ? "未收到音频，检查 UDP 或更换网络" : "未收到视频，请检查网络和摄像头");
        } else if (e.cfg.room.active() && a.rx > 0 && (!e.video || v.rx > 0))
            info("通话中");
        if (!a.route.isEmpty()) {
            auto route = [](QString value) {
                return value.isEmpty()           ? QString("检查中")
                       : value.contains("relay") ? QString("TURN 中继")
                                                 : QString("直连");
            };
            devices->setText("音频 · " + route(a.route) +
                             (e.video ? "    视频 · " + route(v.route) : QString()));
            devices->setToolTip("音频 ICE  " + a.route + "\n视频 ICE  " + v.route);
        }
        meter->setToolTip(text);
    }

  public:
    void demoMode(QString side) {
        setWindowTitle("CampusCall  ·  演示端 " + side + "  ·  分机 " + e.cfg.user);
        target->setText(side == "A" ? "1002@127.0.0.1:15062" : "1001@127.0.0.1:15060");
        auto screen = QGuiApplication::primaryScreen()->availableGeometry();
        resize(qBound(860, screen.width() / 2 - 20, 1060), qBound(650, screen.height() - 85, 760));
        move(side == "A" ? screen.left() + 4 : screen.right() - width() - 10, screen.top() + 40);
    }
    Window(Engine &engine, QSettings &settingsStore, Config &config)
        : e(engine), s(settingsStore), next(config) {
        setWindowTitle("CampusCall  ·  校园通话");
        setWindowIcon(mark("brand"));
        resize(1060, 738);
        setMinimumSize(860, 636);
        setStyleSheet(R"(
        QWidget {color:#182841;font:14px 'Microsoft YaHei UI';}
        Window,QDialog,QMessageBox {background:white;}
        QFrame#sidebar {background:#f3f6fc;border-right:1px solid #e5ebf5;}
        QFrame#main {background:#ffffff;}
        QPushButton {border:1px solid #dce5f2;border-radius:9px;padding:0 14px;background:white;font-weight:500;}
        QPushButton:hover {background:#edf3ff;border-color:#bed1f9;}
        QPushButton:pressed {background:#dce9ff;}
        QPushButton#primary,QPushButton#blue {background:#3261e6;color:white;border:0;}
        QPushButton#primary:hover,QPushButton#blue:hover {background:#244ecd;}
        QPushButton#green {background:#087e71;color:white;border:0;}
        QPushButton#green:hover {background:#056759;}
        QPushButton#stop {background:#ce384d;color:white;border:0;}
        QPushButton#stop:hover {background:#af2137;}
        QPushButton#text {border:none;color:#315ed6;background:transparent;padding:0 3px;font-size:13px;}
        QPushButton#text:hover {color:#102e80;}
        QPushButton:disabled,QPushButton#green:disabled,QPushButton#blue:disabled {color:#8494a8;background:#edf1f8;}
        QLineEdit,QComboBox,QPlainTextEdit {background:white;border:1px solid #d9e1ee;border-radius:9px;padding:7px 11px;selection-background-color:#4267de;}
        QLineEdit:focus {border-color:#497af6;}
        QLineEdit#target {font:16px 'Segoe UI';padding-left:16px;}
        QLineEdit:disabled {background:#f6f8fb;color:#587194;}
        QListWidget {background:transparent;outline:0;border:0;font-size:13px;}
        QListWidget::item {padding-left:9px;border-radius:8px;}
        QListWidget::item:hover {background:#e9effa;}
        QListWidget::item:selected {background:#dce8ff;color:#1b4bbb;}
        QPlainTextEdit {font:13px 'Consolas','Microsoft YaHei UI';background:#f7f9fd;color:#334d71;}
        )");
        auto layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        auto side = new QFrame;
        side->setObjectName("sidebar");
        side->setFixedWidth(264);
        layout->addWidget(side);
        auto left = new QVBoxLayout(side);
        left->setContentsMargins(21, 25, 21, 22);
        left->setSpacing(10);
        auto brand = new QHBoxLayout;
        auto logo = new QLabel;
        logo->setPixmap(mark("brand").pixmap(37, 37));
        brand->addWidget(logo);
        brand->addSpacing(4);
        brand->addWidget(label("CampusCall", 21, "#15284c", true));
        brand->addStretch();
        left->addLayout(brand);
        left->addSpacing(13);
        const bool inRoom = e.cfg.room.active();
        left->addWidget(label(inRoom ? "跨网房间" : "我的 SIP 地址", 13, "#657995"));
        address = e.cfg.user + "@" +
                  (e.cfg.server.isEmpty() ? e.cfg.ip + ":" + QString::number(e.cfg.port) : e.cfg.server);
        if (inRoom)
            address = e.cfg.room.owner ? "房主  ·  分机 1001" : "成员  ·  分机 1002";
        auto addr = label(address, 14, "#18365b", true);
        addr->setTextInteractionFlags(Qt::TextSelectableByMouse);
        addr->setToolTip(address);
        addr->setWordWrap(true);
        addr->setMinimumWidth(0);
        addr->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        left->addWidget(addr);
        auto copy = button(" 复制地址", "plain", "copy");
        left->addWidget(copy);
        if (inRoom) {
            copy->setText(" 复制邀请码");
            copy->setVisible(e.cfg.room.owner);
        }
        connect(copy, &QPushButton::clicked, this, [this] {
            if (e.cfg.room.active()) {
                QApplication::clipboard()->setText("CC-" + e.cfg.room.code);
                info("已复制邀请码，仅发给本次通话的同学");
                return;
            }
            QApplication::clipboard()->setText("sip:" + address);
            info("已复制本机 SIP 地址");
        });
        left->addSpacing(8);
        auto list = [&](QString name, QString act, QString prompt, QListWidget *&list, QLabel *&empty) {
            auto row = new QHBoxLayout;
            row->addWidget(label(name, 15, "#192f50", true));
            row->addStretch();
            auto btn = button(act, "text");
            row->addWidget(btn);
            left->addLayout(row);
            empty = label(prompt, 13, "#697f9a");
            empty->setWordWrap(true);
            empty->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            left->addWidget(empty, 1);
            list = new QListWidget;
            list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            list->setMinimumHeight(57);
            left->addWidget(list, 2);
            connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
                if (e.call < 0)
                    target->setText(item->data(Qt::UserRole).toString());
            });
            return btn;
        };
        auto add = list("联系人", "＋ 添加", "添加同学的分机和地址，下次直接点选。", people, emptyBook);
        auto clear = list("最近通话", "清空", "还没有通话记录", history, emptyLog);
        connect(add, &QPushButton::clicked, this, [this] {
            if (e.call < 0)
                addContact();
        });
        people->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(people, &QListWidget::customContextMenuRequested, this, [this](QPoint pt) {
            auto item = people->itemAt(pt);
            if (!item)
                return;
            int i = people->row(item);
            QMenu menu;
            menu.addAction("删除联系人");
            if (menu.exec(people->mapToGlobal(pt))) {
                book.removeAt(i);
                s.setValue("contacts", book);
                showList(people, book, emptyBook);
            }
        });
        connect(clear, &QPushButton::clicked, this, [this] {
            recent.clear();
            s.remove("recent");
            showList(history, recent, emptyLog);
        });
        book = s.value("contacts").toStringList();
        recent = s.value("recent").toStringList();
        showList(people, book, emptyBook);
        showList(history, recent, emptyLog);
        settings = button(" 账户与网络", "plain", "setting");
        rooms = button(inRoom ? "退出房间" : "跨网通话", inRoom ? "plain" : "blue");
        left->addWidget(rooms);
        rooms->setVisible(!e.cfg.lab);
        connect(rooms, &QPushButton::clicked, this, [this] { changeRoom(); });
        left->addWidget(settings);
        if (inRoom) {
            add->setEnabled(false);
            clear->setEnabled(false);
            people->setEnabled(false);
            history->setEnabled(false);
            settings->hide();
        }
        connect(settings, &QPushButton::clicked, this, [this] {
            if (e.call < 0 && configure(this, next, s) && e.call < 0)
                QCoreApplication::exit(42);
        });
        auto right = new QFrame;
        right->setObjectName("main");
        layout->addWidget(right, 1);
        auto panel = new QVBoxLayout(right);
        panel->setContentsMargins(28, 24, 28, 22);
        panel->setSpacing(13);
        auto top = new QHBoxLayout;
        title = label("发起通话", 24, "#152542", true);
        top->addWidget(title);
        top->addStretch();
        devices = label("", 12, "#50728c");
        devices->setMaximumWidth(365);
        top->addWidget(devices);
        panel->addLayout(top);
        auto entry = new QHBoxLayout;
        target = new QLineEdit;
        target->setMinimumHeight(30);
        target->setObjectName("target");
        target->setClearButtonEnabled(true);
        target->setPlaceholderText("输入分机@IP:端口，例如 1002@192.168.1.8:5060");
        entry->addWidget(target);
        keypad = button("拨号盘");
        keypad->setVisible(!inRoom);
        keypad->setMinimumHeight(46);
        entry->addWidget(keypad);
        panel->addLayout(entry);
        keys = new QWidget;
        auto grid = new QGridLayout(keys);
        grid->setContentsMargins(0, 0, 0, 0);
        QStringList digits = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", ".", "@", ":", "退格"};
        for (int i = 0; i < digits.size(); i++) {
            auto v = digits[i];
            auto b = button(v);
            b->setMinimumHeight(30);
            grid->addWidget(b, i / 7, i % 7);
            connect(b, &QPushButton::clicked, target, [this, v] {
                if (v == "退格")
                    target->backspace();
                else
                    target->insert(v);
                target->setFocus();
            });
        }
        keys->hide();
        panel->addWidget(keys);
        connect(keypad, &QPushButton::clicked, this, [this] { keys->setVisible(!keys->isVisible()); });
        stage = new Stage(e);
        panel->addWidget(stage, 1);
        auto controls = new QHBoxLayout;
        controls->setSpacing(12);
        voice = button("语音呼叫", "green", "phone");
        video = button("视频呼叫", "blue", "video");
        hang = button("挂断", "stop");
        mute = button("静音", "plain", "mic");
        camera = button("暂停视频", "plain", "video");
        for (auto b : {voice, video, mute, camera, hang}) {
            b->setMinimumHeight(46);
            controls->addWidget(b, 1);
        }
        panel->addLayout(controls);
        connect(voice, &QPushButton::clicked, this, [this] {
            if (e.call < 0)
                e.dial(target->text(), false);
            else
                e.answer(false);
        });
        connect(video, &QPushButton::clicked, this, [this] {
            if (e.call < 0)
                e.dial(target->text(), true);
            else
                e.answer(true);
        });
        connect(target, &QLineEdit::returnPressed, this, [this] {
            if (e.call < 0)
                e.dial(target->text(), false);
        });
        connect(hang, &QPushButton::clicked, &e, &Engine::end);
        connect(mute, &QPushButton::clicked, &e, &Engine::mute);
        connect(camera, &QPushButton::clicked, &e, &Engine::cameraToggle);
        auto bottom = new QHBoxLayout;
        state = label("", 13, "#137166", true);
        state->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        bottom->addWidget(state, 1);
        auto toggle = button("信令日志", "text");
        auto exportLog = button("导出", "text");
        bottom->addWidget(toggle);
        bottom->addWidget(exportLog);
        panel->addLayout(bottom);
        meter = label("", 12, "#596e8d");
        meter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        panel->addWidget(meter);
        events = new QPlainTextEdit;
        events->setFixedHeight(110);
        events->setReadOnly(true);
        events->setMaximumBlockCount(300);
        events->setVisible(e.cfg.lab || inRoom);
        panel->addWidget(events);
        connect(toggle, &QPushButton::clicked, this,
                [this] { events->setVisible(!events->isVisible()); });
        connect(exportLog, &QPushButton::clicked, this, [this] {
            auto path = QFileDialog::getSaveFileName(
                this, "保存通话事件", QCoreApplication::applicationDirPath() + "/events.txt",
                "Text (*.txt)");
            if (path.isEmpty())
                return;
            QSaveFile f(path);
            if (f.open(QFile::WriteOnly) && f.write(events->toPlainText().toUtf8()) >= 0 && f.commit())
                info("已保存事件日志");
            else
                info("保存失败，请检查目录权限");
        });
        connect(&e, &Engine::eventLine, events, &QPlainTextEdit::appendPlainText);
        connect(&e, &Engine::changed, this, [this](QString status) { updateState(status); });
        connect(&e, &Engine::ringing, this, [this] {
            if (!e.cfg.lab) {
                QApplication::alert(this, 9000);
                QApplication::beep();
                if (isMinimized())
                    showNormal();
            }
        });
        connect(
            &e, &Engine::finished, this, [this](QString peer, bool inbound, int secs, bool videoCall) {
                auto row = (inbound ? QString("呼入") : QString("呼出")) +
                           (videoCall ? "视频  " : "语音  ") + QTime::currentTime().toString("HH:mm") +
                           "  " + (secs < 0 ? QString("未接通") : clockText(secs)) + "|" + peer;
                recent.prepend(row);
                while (recent.size() > 30)
                    recent.removeLast();
                if (!e.cfg.lab && !e.cfg.room.active())
                    s.setValue("recent", recent);
                showList(history, recent, emptyLog);
            });
        connect(&refresh, &QTimer::timeout, this, [this] {
            if (e.online)
                stage->update();
        });
        refresh.start(50);
        auto stats = new QTimer(this);
        connect(stats, &QTimer::timeout, this, [this] { poll(); });
        stats->start(700);
        updateState("正在连接");
    }
};
