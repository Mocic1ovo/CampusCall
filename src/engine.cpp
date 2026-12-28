#include "engine.h"
#include <pjmedia/transport_ice.h>
#include <QHostAddress>
#include <QNetworkInterface>

namespace {
Engine *app = nullptr;
pj_str_t pj(QByteArray &s) {
    return pj_str(s.data());
}
QString now() {
    return QTime::currentTime().toString("HH:mm:ss.zzz");
}
constexpr int W = 640, H = 480;
pj_status_t frameIn(pjmedia_port *port, pjmedia_frame *f) {
    if (!f || !f->buf || f->size < W * H * 4 || f->type != PJMEDIA_FRAME_TYPE_VIDEO)
        return PJ_SUCCESS;
    auto sink = static_cast<Sink *>(port->port_data.pdata);
    QMutexLocker l(&sink->mutex);
    sink->image = QImage(static_cast<const uchar *>(f->buf), W, H, QImage::Format_RGB32).copy();
    ++sink->frames;
    return PJ_SUCCESS;
}
} // namespace
bool Sink::init(pj_pool_t *pool) {
    pjmedia_format fmt;
    pjmedia_format_init_video(&fmt, PJMEDIA_FORMAT_BGRA, W, H, 20, 1);
    pj_str_t title = pj_str(const_cast<char *>("QtFrame"));
    pjmedia_port_info_init2(&port.info, &title, PJMEDIA_SIG_CLASS_PORT_VID('Q', 'T'),
                            PJMEDIA_DIR_ENCODING, &fmt);
    port.port_data.pdata = this;
    port.put_frame = frameIn;
    return pjsua_vid_conf_add_port(pool, &port, nullptr, &slot) == PJ_SUCCESS;
}
void Sink::link(int source) {
    if (source < 0 || source == input || slot < 0)
        return;
    if (pjsua_vid_conf_connect(source, slot, nullptr) == PJ_SUCCESS)
        input = source;
}
void Sink::reset() {
    QMutexLocker lock(&mutex);
    image = QImage();
    frames = 0;
    input = -1;
}
QImage Sink::latest() {
    QMutexLocker lock(&mutex);
    return image;
}
QString Engine::from(pj_str_t s) {
    return s.ptr ? QString::fromUtf8(s.ptr, int(s.slen)) : QString();
}
Engine::Engine(Config c) : cfg(c) {
    app = this;
    connect(&pump, &QTimer::timeout, this, [this] {
        if (ready)
            for (int i = 0; i < 16 && pjsua_handle_events(0) > 0; i++) {
            };
    });
}
Engine::~Engine() {
    stop();
    app = nullptr;
}
void Engine::note(QString text) {
    QString s = now() + "  " + text;
    if (logFile.isOpen()) {
        logFile.write(s.toUtf8() + "\n");
        logFile.flush();
    }
    emit eventLine(s);
}
bool Engine::check(pj_status_t st, QString title) {
    if (st == PJ_SUCCESS || st == PJ_EPENDING)
        return true;
    char buf[PJ_ERR_MSG_SIZE];
    pj_strerror(st, buf, sizeof(buf));
    lastError = title + " · " + QString::fromUtf8(buf) + QString(" (%1)").arg(st);
    note(lastError);
    emit changed(lastError);
    return false;
}
bool Engine::validUser(QString s) {
    return QRegularExpression("^[a-zA-Z0-9_.+-]{1,63}$").match(s).hasMatch();
}
bool Engine::validHost(QString s) {
    if (!QRegularExpression("^[a-zA-Z0-9][a-zA-Z0-9.-]{0,251}(:[0-9]{1,5})?$").match(s).hasMatch())
        return false;
    if (!s.contains(':'))
        return true;
    auto n = s.section(':', 1).toInt();
    return n > 0 && n <= 65535;
}
QString Engine::uri(QString input) const {
    if (cfg.room.active())
        return "sip:" + cfg.room.peer() + "@127.0.0.1:" + QString::number(cfg.room.bridge());
    QString s = input.trimmed();
    if (s.startsWith("sip:", Qt::CaseInsensitive))
        s.remove(0, 4);
    if (!s.contains('@')) {
        if (s.contains('.') || s.contains(':'))
            s = "peer@" + s;
        else if (!cfg.server.isEmpty())
            s += "@" + cfg.server;
    }
    if (s.count('@') != 1 || !validUser(s.section('@', 0, 0)) || !validHost(s.section('@', 1)))
        return {};
    if (cfg.lab && s.section('@', 1).section(':', 0, 0) != "127.0.0.1")
        return {};
    return "sip:" + s;
}
// Only summarize SIP start lines in the UI. Raw SIP is saved for loopback tests only.
void Engine::logger(int level, const char *data, int len) {
    if (!app || !data || level > 4)
        return;
    QByteArray msg(data, len);
    if (!msg.contains("--end msg--"))
        return;
    int first = msg.indexOf('\n') + 1;
    if (!first)
        return;
    QByteArray header = msg.left(first),
               packet = msg.mid(first, msg.lastIndexOf("\n--end msg--") - first);
    bool tx = header.contains("TX ");
    if (!tx && !header.contains("RX "))
        return;
    QString line = QString::fromUtf8(packet.left(packet.indexOf('\n'))).trimmed();
    if (line.isEmpty())
        return;
    qint64 stamp = QDateTime::currentMSecsSinceEpoch();
    QMetaObject::invokeMethod(
        app,
        [tx, line, stamp, packet] {
            if (!app)
                return;
            app->note((tx ? "TX  " : "RX  ") + line.left(160));
            if (app->cfg.room.active() && packet.contains("a=candidate:")) {
                // Retain only candidate types, never SDP passwords, addresses or the room invitation.
                int local = 0, mapped = 0, relay = 0;
                for (const auto &row : packet.split('\n')) {
                    if (!row.startsWith("a=candidate:"))
                        continue;
                    local += row.contains(" typ host");
                    mapped += row.contains(" typ srflx");
                    relay += row.contains(" typ relay");
                }
                app->note(QString("%1 SDP 候选  host=%2  srflx=%3  relay=%4")
                              .arg(tx ? "本地" : "对端")
                              .arg(local)
                              .arg(mapped)
                              .arg(relay));
            }
            if (app->cfg.lab && app->wire.isOpen()) {
                app->wire.write(QByteArray::number(stamp) + (tx ? " TX " : " RX ") + packet.toBase64() +
                                "\n");
                app->wire.flush();
            }
        },
        Qt::QueuedConnection);
}
void Engine::connectRoom() {
    const auto room = cfg.room;
    cfg.server.clear();
    cfg.password.clear();
    cfg.user = room.owner ? "1001" : "1002";
    cfg.ice = true;
    cfg.stun = "stun.cloudflare.com:3478";
    cfg.turn.clear();
    cfg.turnUser.clear();
    cfg.turnPassword.clear();
    cfg.port = room.owner ? 31571 : 31572;
    link = new RoomLink(room);
    auto update = [this](QString msg, bool connected) {
        paired = connected;
        roomStatus = msg;
        registration = paired ? "双方在线" : "跨网房间";
        if (!paired && call >= 0)
            end();
        note(msg);
        emit changed(msg);
        if (paired)
            emit roomReady();
    };
    connect(link, &RoomLink::status, this, update);
    connect(link, &RoomLink::setup, this, [this](QString user, QString pw, bool error) {
        if (!user.isEmpty() && !pw.isEmpty()) {
            cfg.turn = "turn.cloudflare.com:3478";
            cfg.turnUser = user;
            cfg.turnPassword = pw;
            note("已取得两小时 TURN 临时凭据，ICE 将优先尝试直连");
        } else
            note(error ? "TURN 凭据获取失败，仅尝试直连" : "仅使用 STUN 直连，未配置 TURN 中继");
        if (start())
            link->initialized(quint16(cfg.port));
        else {
            roomStatus = lastError;
            emit changed(lastError);
        }
    });
    update("正在连接 Cloudflare", false);
    link->open(room);
}
bool Engine::start() {
    if (!check(pjsua_create(), "初始化"))
        return false;
    started = true;
    if (cfg.room.active())
        pjsip_cfg()->endpt.disable_tcp_switch = PJ_TRUE;
    pjsua_config ua;
    pjsua_config_default(&ua);
    ua.thread_cnt = 0;
    ua.max_calls = 2;
    ua.cb.on_incoming_call = incoming;
    ua.cb.on_call_state = progress;
    ua.cb.on_call_media_state = media;
    ua.cb.on_reg_state = registrationChanged;
    QByteArray stun = cfg.stun.toLatin1(), turn = cfg.turn.toLatin1(), turnUser = cfg.turnUser.toUtf8(),
               turnPassword = cfg.turnPassword.toUtf8();
    if (!stun.isEmpty()) {
        ua.stun_srv_cnt = 1;
        ua.stun_srv[0] = pj(stun);
        ua.stun_ignore_failure = PJ_TRUE;
        if (cfg.room.active())
            ua.stun_map_use_stun2 = PJ_TRUE;
    }
    pjsua_logging_config log;
    pjsua_logging_config_default(&log);
    log.level = 4;
    log.console_level = 4;
    log.cb = logger;
    log.msg_logging = PJ_TRUE;
    pjsua_media_config mc;
    pjsua_media_config_default(&mc);
    mc.enable_ice = cfg.ice;
    mc.no_vad = PJ_TRUE;
    mc.vid_preview_enable_native = PJ_FALSE;
    if (!turn.isEmpty() && cfg.ice) {
        mc.enable_turn = PJ_TRUE;
        mc.turn_server = pj(turn);
        mc.turn_auth_cred.type = PJ_STUN_AUTH_CRED_STATIC;
        auto &cred = mc.turn_auth_cred.data.static_cred;
        cred.realm = pj_str(const_cast<char *>("*"));
        cred.username = pj(turnUser);
        cred.data_type = PJ_STUN_PASSWD_PLAIN;
        cred.data = pj(turnPassword);
    }
    if (!check(pjsua_init(&ua, &log, &mc), "加载协议栈"))
        return false;
    QByteArray bindIp = cfg.ip.toLatin1();
    pjsua_transport_config tc;
    pjsua_transport_config_default(&tc);
    tc.port = cfg.port;
    if (!bindIp.isEmpty())
        tc.bound_addr = pj(bindIp);
    if (cfg.lab && !cfg.room.active())
        tc.public_addr = pj(bindIp);
    QByteArray loopback("127.0.0.1");
    if (cfg.room.active()) {
        tc.bound_addr = pj(loopback);
        tc.public_addr = pj(loopback);
    }
    if (!check(pjsua_transport_create(PJSIP_TRANSPORT_UDP, &tc, nullptr), "SIP 端口不可用，请更换端口"))
        return false;
    if (!check(pjsua_start(), "启动媒体服务"))
        return false;
    pool = pjsua_pool_create("campus", 4096, 4096);
    if (!pool)
        return false;
    if (cfg.lab) {
        if (!check(pjsua_set_null_snd_dev(), "模拟声卡"))
            return false;
        if (!check(pjmedia_tonegen_create(pool, 16000, 1, 320, 16, 0, &tone), "测试音源"))
            return false;
        pjmedia_tone_desc d{};
        d.freq1 = cfg.port % 3 ? 440 : 660;
        d.on_msec = 900;
        d.off_msec = 100;
        d.volume = 5000;
        pjmedia_tonegen_play(tone, 1, &d, PJMEDIA_TONEGEN_LOOP);
        if (!check(pjsua_conf_add_port(pool, tone, &toneSlot), "音频桥"))
            return false;
    }
    if (!cfg.h264) {
        pj_str_t codec = pj_str(const_cast<char *>("H264"));
        pjsua_vid_codec_set_priority(&codec, 0);
    }
    for (unsigned i = 0; cfg.h264 && i < pjsua_vid_dev_count(); ++i) {
        pjmedia_vid_dev_info di{};
        if (pjsua_vid_dev_get_info(i, &di) != PJ_SUCCESS || !(di.dir & PJMEDIA_DIR_CAPTURE))
            continue;
        if (QString(di.driver).contains("Colorbar", Qt::CaseInsensitive) != cfg.lab)
            continue;
        camera = int(i);
        device = QString::fromLocal8Bit(di.name);
        break;
    }
    if (!local.init(pool) || !remote.init(pool)) {
        note("无法添加 Qt 视频端口");
        camera = -1;
    }
    pjsua_acc_config ac;
    pjsua_acc_config_default(&ac);
    QString domain = cfg.server.isEmpty() ? (cfg.ip.isEmpty() ? QString("localhost") : cfg.ip) + ":" +
                                                QString::number(cfg.port)
                                          : cfg.server;
    QByteArray user = cfg.user.toUtf8(), id = ("sip:" + cfg.user + "@" + domain).toUtf8(),
               reg = ("sip:" + cfg.server).toUtf8(), pw = cfg.password.toUtf8();
    ac.id = pj(id);
    ac.rtp_cfg.port = cfg.rtp;
    ac.rtp_cfg.port_range = 16;
    if (!bindIp.isEmpty())
        ac.rtp_cfg.bound_addr = pj(bindIp);
    if (cfg.lab && !cfg.room.active())
        ac.rtp_cfg.public_addr = pj(bindIp);
    // Each peer's in-dialog requests go through its own loopback bridge.
    QByteArray contact;
    if (cfg.room.active()) {
        ac.sip_stun_use = PJSUA_STUN_USE_DISABLED;
        ac.allow_contact_rewrite = PJ_FALSE;
        ac.allow_via_rewrite = PJ_FALSE;
        contact = ("<sip:" + cfg.user + "@127.0.0.1:" + QString::number(cfg.room.bridge(true)) + ">")
                      .toLatin1();
        ac.force_contact = pj(contact);
    }
    ac.vid_in_auto_show = PJ_FALSE;
    ac.vid_out_auto_transmit = PJ_TRUE;
    if (camera >= 0)
        ac.vid_cap_dev = camera;
    if (!cfg.server.isEmpty()) {
        ac.reg_uri = pj(reg);
        ac.cred_count = 1;
        auto &cr = ac.cred_info[0];
        cr.realm = pj_str(const_cast<char *>("*"));
        cr.scheme = pj_str(const_cast<char *>("digest"));
        cr.username = pj(user);
        cr.data_type = PJSIP_CRED_DATA_PLAIN_PASSWD;
        cr.data = pj(pw);
    }
    if (!check(pjsua_acc_add(&ac, PJ_TRUE, &account), "创建 SIP 账户"))
        return false;
    registration = cfg.room.active() ? "跨网房间" : cfg.server.isEmpty() ? "局域网直连" : "正在注册";
    ready = true;
    pump.start(8);
    note(QString("PJSIP %1   %2   UDP %3   RTP %4   ICE %5")
             .arg(pj_get_version())
             .arg(cfg.room.active() ? "WSS / 本机桥接" : cfg.ip)
             .arg(cfg.port)
             .arg(cfg.rtp)
             .arg(cfg.ice ? "ON" : "OFF"));
    note(!cfg.h264 ? "视频已禁用" : camera < 0 ? "未找到可用摄像头，仍可语音通话" : "视频源  " + device);
    emit changed(cfg.room.active() ? "正在配对" : "准备就绪");
    return true;
}
void Engine::stop() {
    if (link) {
        delete link;
        link = nullptr;
    }
    if (!started)
        return;
    ready = false;
    pump.stop();
    if (call >= 0)
        pjsua_call_hangup_all();
    if (preview >= 0)
        pjsua_vid_preview_stop(preview);
    if (toneSlot >= 0)
        pjsua_conf_remove_port(toneSlot);
    for (Sink *s : {&local, &remote})
        if (s->slot >= 0)
            pjsua_vid_conf_remove_port(s->slot);
    pjsua_destroy();
    started = false;
}
void Engine::registrationChanged(int id) {
    pjsua_acc_info info{};
    if (pjsua_acc_get_info(id, &info) != PJ_SUCCESS)
        return;
    int code = int(info.status);
    QMetaObject::invokeMethod(
        app,
        [code] {
            app->registration = code == 200 ? "已注册" : QString("注册状态 %1").arg(code);
            app->note(app->registration);
            emit app->changed(app->registration);
        },
        Qt::QueuedConnection);
}
void Engine::dial(QString dest, bool want) {
    if (cfg.room.active() && !paired)
        return;
    if (!ready || call >= 0)
        return;
    auto target = uri(dest);
    if (target.isEmpty()) {
        emit changed("请输入 分机@IP:端口 或 IP:端口");
        return;
    }
    if (want && camera < 0) {
        emit changed("未检测到摄像头，请连接后重新启动");
        return;
    }
    pjsua_call_setting opt;
    pjsua_call_setting_default(&opt);
    opt.aud_cnt = 1;
    opt.vid_cnt = want;
    opt.txt_cnt = 0;
    QByteArray a = target.toUtf8();
    pj_str_t addr = pj(a);
    inbound = false;
    peer = cfg.room.active() ? cfg.room.peer() : target.mid(4);
    video = want;
    duration.invalidate();
    if (!check(pjsua_call_make_call(account, &addr, &opt, nullptr, nullptr, &call), "呼叫失败")) {
        call = -1;
        video = false;
        return;
    }
    emit changed("正在呼叫");
}
void Engine::incoming(int, int id, pjsip_rx_data *) {
    pjsua_call_info ci{};
    if (pjsua_call_get_info(id, &ci) != PJ_SUCCESS)
        return;
    auto caller = app->cfg.server.isEmpty() && ci.remote_contact.slen ? from(ci.remote_contact)
                                                                      : from(ci.remote_info);
    bool hasVideo = ci.rem_vid_cnt > 0;
    QMetaObject::invokeMethod(
        app,
        [id, caller, hasVideo] {
            auto &e = *app;
            if (!e.ready || !pjsua_call_is_active(id))
                return;
            if (e.call >= 0 || (e.cfg.room.active() && !e.paired)) {
                pjsua_call_answer(id, 486, nullptr, nullptr);
                return;
            }
            e.duration.invalidate();
            e.call = id;
            e.inbound = true;
            e.video = hasVideo;
            e.peer = caller.section("sip:", -1).section('>', 0, 0).section(';', 0, 0);
            if (e.cfg.room.active())
                e.peer = e.cfg.room.peer();
            pjsua_call_answer(id, 180, nullptr, nullptr);
            emit e.changed(hasVideo ? "视频来电" : "语音来电");
            emit e.ringing();
        },
        Qt::QueuedConnection);
}
void Engine::progress(int id, pjsip_event *) {
    pjsua_call_info ci{};
    if (pjsua_call_get_info(id, &ci) != PJ_SUCCESS)
        return;
    int code = ci.state, status = ci.last_status;
    QString reason = from(ci.last_status_text);
    QMetaObject::invokeMethod(
        app, [id, code, status, reason] { app->state(id, code, status, reason); }, Qt::QueuedConnection);
}
void Engine::state(int id, int code, int status, QString reason) {
    if (id != call || !ready)
        return;
    if (code == PJSIP_INV_STATE_DISCONNECTED) {
        int elapsed = duration.isValid() ? int(duration.elapsed() / 1000) : -1;
        call = -1;
        online = false;
        muted = false;
        sending = false;
        pausedByUser = false;
        audioSlot = -1;
        emit finished(peer, inbound, elapsed, video);
        if (preview >= 0) {
            pjsua_vid_preview_stop(preview);
            preview = -1;
        }
        note(QString("结束  %1  %2").arg(status).arg(reason));
        local.reset();
        remote.reset();
        audio = {};
        picture = {};
        video = false;
        duration.invalidate();
        emit changed(cfg.room.active() && !paired ? roomStatus
                     : status >= 300 ? QString("呼叫结束 · %1 %2").arg(status).arg(reason)
                                     : "通话结束");
    } else if (code == PJSIP_INV_STATE_CONFIRMED) {
        online = true;
        if (!duration.isValid())
            duration.start();
        updateMedia();
        emit changed("通话中");
    } else if (code == PJSIP_INV_STATE_EARLY && !inbound) {
        emit changed("等待对方接听");
    }
}
void Engine::media(int id) {
    QMetaObject::invokeMethod(
        app,
        [id] {
            if (app->ready && id == app->call)
                app->updateMedia();
        },
        Qt::QueuedConnection);
}
void Engine::updateMedia() {
    pjsua_call_info ci{};
    if (call < 0 || pjsua_call_get_info(call, &ci) != PJ_SUCCESS)
        return;
    bool activeVideo = false;
    for (unsigned i = 0; i < ci.media_cnt; ++i) {
        auto &m = ci.media[i];
        if (m.status != PJSUA_CALL_MEDIA_ACTIVE)
            continue;
        if (m.type == PJMEDIA_TYPE_AUDIO && audioSlot != m.stream.aud.conf_slot) {
            audioSlot = m.stream.aud.conf_slot;
            check(pjsua_conf_connect(audioSlot, 0), "扬声器连接");
            if (!muted)
                check(pjsua_conf_connect(cfg.lab ? toneSlot : 0, audioSlot), "麦克风连接");
        }
        if (m.type == PJMEDIA_TYPE_VIDEO) {
            activeVideo = true;
            remote.link(pjsua_call_get_vid_conf_port(call, PJMEDIA_DIR_DECODING));
            if (preview < 0 && m.stream.vid.cap_dev >= 0) {
                pjsua_vid_preview_param vp;
                pjsua_vid_preview_param_default(&vp);
                vp.show = PJ_FALSE;
                if (check(pjsua_vid_preview_start(m.stream.vid.cap_dev, &vp), "预览启动"))
                    preview = m.stream.vid.cap_dev;
            }
            if (preview >= 0)
                local.link(pjsua_vid_preview_get_vid_conf_port(preview));
            if (!pausedByUser)
                sending = (m.dir & PJMEDIA_DIR_ENCODING) != 0;
        }
    }
    if (online)
        video = activeVideo;
}
void Engine::answer(bool want) {
    if (call < 0 || !inbound || online)
        return;
    pjsua_call_setting opt;
    pjsua_call_setting_default(&opt);
    opt.aud_cnt = 1;
    opt.vid_cnt = want && video && camera >= 0;
    opt.txt_cnt = 0;
    check(pjsua_call_answer2(call, &opt, 200, nullptr, nullptr), "接听失败");
}
void Engine::end() {
    if (call >= 0)
        check(pjsua_call_hangup(call, inbound && !online ? 486 : 0, nullptr, nullptr), "挂断失败");
}
void Engine::mute() {
    if (audioSlot < 0)
        return;
    int src = cfg.lab ? toneSlot : 0;
    if (check(muted ? pjsua_conf_connect(src, audioSlot) : pjsua_conf_disconnect(src, audioSlot),
              "切换静音")) {
        muted = !muted;
        note(muted ? "麦克风已静音" : "麦克风已恢复");
        emit changed("通话中");
    }
}
void Engine::cameraToggle() {
    if (!online || !video)
        return;
    auto op = sending ? PJSUA_CALL_VID_STRM_STOP_TRANSMIT : PJSUA_CALL_VID_STRM_START_TRANSMIT;
    if (check(pjsua_call_set_vid_strm(call, op, nullptr), "切换视频发送")) {
        sending = !sending;
        pausedByUser = !sending;
        note(sending ? "视频发送已恢复" : "视频发送已暂停");
        emit changed("通话中");
    }
}
void Engine::stats() {
    if (call < 0 || !online)
        return;
    pjsua_call_info ci{};
    if (pjsua_call_get_info(call, &ci) != PJ_SUCCESS)
        return;
    for (unsigned i = 0; i < ci.media_cnt; i++) {
        if (ci.media[i].status != PJSUA_CALL_MEDIA_ACTIVE)
            continue;
        bool v = ci.media[i].type == PJMEDIA_TYPE_VIDEO;
        pjsua_stream_stat stat{};
        pjsua_stream_info si{};
        if (pjsua_call_get_stream_stat(call, i, &stat) || pjsua_call_get_stream_info(call, i, &si))
            continue;
        auto &s = v ? picture : audio;
        if (cfg.ice && s.route.isEmpty()) {
            pjmedia_transport_info info;
            pjmedia_transport_info_init(&info);
            if (pjsua_call_get_med_transport_info(call, i, &info) == PJ_SUCCESS) {
                auto ice = static_cast<pjmedia_ice_transport_info *>(
                    pjmedia_transport_info_get_spc_info(&info, PJMEDIA_TRANSPORT_TYPE_ICE));
                if (ice && ice->active && ice->comp_cnt &&
                    ice->sess_state == PJ_ICE_STRANS_STATE_RUNNING) {
                    s.route = QString("%1 → %2")
                                  .arg(pj_ice_get_cand_type_name(ice->comp[0].lcand_type))
                                  .arg(pj_ice_get_cand_type_name(ice->comp[0].rcand_type));
                    note((v ? "视频 ICE  " : "音频 ICE  ") + s.route);
                }
            }
        }
        s.codec = from(v ? si.info.vid.codec_info.encoding_name : si.info.aud.fmt.encoding_name);
        s.tx = stat.rtcp.tx.pkt;
        s.rx = stat.rtcp.rx.pkt;
        s.loss = stat.rtcp.rx.loss;
        s.jitter = stat.rtcp.rx.jitter.mean / 1000.;
    }
    if (video && (local.input < 0 || remote.input < 0))
        updateMedia();
}
