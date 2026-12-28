#pragma once
#include "engine.h"
#include <QtWidgets>
#include <QtNetwork>
#include <cmath>

inline QString clockText(int sec) {
    return QString("%1:%2").arg(sec / 60, 2, 10, QChar('0')).arg(sec % 60, 2, 10, QChar('0'));
}
inline QIcon mark(QString name, QString color = "#ffffff") {
    QPixmap p(84, 84);
    p.fill(Qt::transparent);
    QPainter g(&p);
    g.setRenderHint(QPainter::Antialiasing);
    g.scale(3.5, 3.5);
    g.setPen(QPen(QColor(color), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (name == "video") {
        g.drawRoundedRect(QRectF(2, 5, 13, 14), 3, 3);
        g.drawPolyline(QPolygonF() << QPointF(15, 10) << QPointF(22, 6) << QPointF(22, 18)
                                   << QPointF(15, 14));
    }
    if (name == "phone") {
        QPainterPath a;
        a.moveTo(5, 3);
        a.lineTo(8, 3);
        a.lineTo(10, 8);
        a.lineTo(8, 10);
        a.quadTo(10, 14, 14, 16);
        a.lineTo(16, 14);
        a.lineTo(21, 16);
        a.lineTo(21, 19);
        a.quadTo(21, 23, 14, 20);
        a.quadTo(4, 16, 3, 6);
        a.quadTo(3, 3, 5, 3);
        g.drawPath(a);
    }
    if (name == "brand") {
        g.setPen(Qt::NoPen);
        g.setBrush(QColor("#3665ef"));
        g.drawRoundedRect(QRectF(0, 0, 24, 24), 7, 7);
        g.setPen(QPen(Qt::white, 2, Qt::SolidLine, Qt::RoundCap));
        int h[] = {2, 5, 7, 4, 2};
        for (int i = 0; i < 5; i++)
            g.drawLine(5 + i * 3.5, 12 - h[i], 5 + i * 3.5, 12 + h[i]);
    }
    if (name == "copy") {
        g.drawRoundedRect(QRectF(8, 8, 12, 13), 2, 2);
        g.drawPolyline(QPolygonF() << QPointF(5, 16) << QPointF(3, 16) << QPointF(3, 3) << QPointF(15, 3)
                                   << QPointF(15, 5));
    }
    if (name == "mic") {
        g.drawRoundedRect(QRectF(9, 2, 6, 13), 3, 3);
        g.drawArc(QRectF(5, 5, 14, 14), 180 * 16, 180 * 16);
        g.drawLine(12, 19, 12, 22);
    }
    if (name == "setting") {
        for (int i = 0; i < 3; i++) {
            int y = 5 + 7 * i, x = i == 1 ? 15 : 8;
            g.drawLine(3, y, x - 3, y);
            g.drawLine(x + 3, y, 21, y);
            g.drawEllipse(QPointF(x, y), 2.4, 2.4);
        }
    }
    return QIcon(p);
}
inline QLabel *label(QString text, int px, QString color = "#162238", bool bold = false) {
    auto l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setStyleSheet(QString("color:%1;font-size:%2px;font-weight:%3;background:transparent;")
                         .arg(color)
                         .arg(px)
                         .arg(bold ? 600 : 400));
    return l;
}
inline QPushButton *button(QString text, QString style = "plain", QString icon = "") {
    auto b = new QPushButton(text);
    b->setObjectName(style);
    b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(37);
    if (!icon.isEmpty()) {
        b->setIcon(mark(icon, style == "plain" ? "#3d5577" : "#ffffff"));
        b->setIconSize({18, 18});
    }
    return b;
}
inline QStringList adapters() {
    QStringList ips;
    for (auto i : QNetworkInterface::allInterfaces()) {
        if (!(i.flags() & QNetworkInterface::IsUp) || !(i.flags() & QNetworkInterface::IsRunning) ||
            i.flags() & QNetworkInterface::IsLoopBack)
            continue;
        for (auto a : i.addressEntries()) {
            auto ip = a.ip();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.isLinkLocal())
                continue;
            if (i.type() == QNetworkInterface::Wifi ||
                (i.type() == QNetworkInterface::Ethernet &&
                 !i.humanReadableName().contains("Virtual", Qt::CaseInsensitive)))
                ips.prepend(ip.toString());
            else
                ips.append(ip.toString());
        }
    }
    ips.removeDuplicates();
    ips.append("127.0.0.1");
    return ips;
}
inline Config loadConfig(QSettings &s) {
    Config c;
    auto ips = adapters();
    c.ip = s.value("ip").toString();
    if (!ips.contains(c.ip))
        c.ip = ips.first();
    c.port = s.value("port", 5060).toInt();
    c.rtp = s.value("rtp", 4000).toInt();
    c.user = s.value("user", "1001").toString();
    c.server = s.value("server").toString();
    c.stun = s.value("stun").toString();
    c.turn = s.value("turn").toString();
    c.turnUser = s.value("turnUser").toString();
    c.ice = s.value("ice").toBool();
    c.h264 = s.value("h264", true).toBool();
    return c;
}
inline bool configure(QWidget *owner, Config &c, QSettings &s) {
    QDialog d(owner);
    d.setWindowTitle("账户与网络");
    d.setMinimumWidth(460);
    QFormLayout f(&d);
    f.setContentsMargins(28, 20, 28, 22);
    f.setSpacing(6);
    d.setStyleSheet("QLineEdit,QComboBox{padding:4px 8px;}");
    f.addRow(label("本机与 SIP 账户", 17, "#162238", true));
    auto edit = [&](QString caption, QString val, QString hint = "") {
        auto e = new QLineEdit(val);
        e->setPlaceholderText(hint);
        f.addRow(caption, e);
        return e;
    };
    auto user = edit("分机号", c.user);
    auto ip = new QComboBox;
    ip->addItems(adapters());
    ip->setCurrentText(c.ip);
    f.addRow("本机 IPv4", ip);
    auto port = edit("SIP 端口", QString::number(c.port)),
         rtp = edit("RTP 起始端口", QString::number(c.rtp));
    auto server = edit("注册服务器", c.server, "局域网直连时留空");
    auto pw = edit("SIP 密码", c.password, "仅保留在本次会话");
    pw->setEchoMode(QLineEdit::Password);
    auto ice = new QCheckBox("启用 ICE 连接检查");
    ice->setChecked(c.ice);
    f.addRow(ice);
    auto enableVideo = new QCheckBox("启用 H.264 视频通话");
    enableVideo->setChecked(c.h264);
    f.addRow(enableVideo);
    f.addRow(label("OpenH264 Video Codec provided by Cisco Systems, Inc.", 12, "#506687"));
    auto stun = edit("STUN", c.stun, "可选，主机名:端口"),
         turn = edit("TURN", c.turn, "可选，主机名:端口");
    auto tu = edit("TURN 用户", c.turnUser), tp = edit("TURN 密码", c.turnPassword, "仅保留在本次会话");
    tp->setEchoMode(QLineEdit::Password);
    auto msg = label("使用 UDP 传输。请在可信网络中使用教学账号。", 12, "#627590");
    f.addRow(msg);
    auto save = button("应用并重新连接", "primary");
    f.addRow(save);
    QObject::connect(save, &QPushButton::clicked, &d, [&] {
        int a = port->text().toInt(), b = rtp->text().toInt();
        if (!Engine::validUser(user->text()) || a < 1024 || a > 65535 || b < 1024 || b > 65518 ||
            b % 2 || (a >= b && a <= b + 16)) {
            msg->setText("请检查分机和端口。RTP 用偶数，预留连续 17 个端口。");
            return;
        }
        for (auto ed : {server, stun, turn})
            if (!ed->text().isEmpty() && !Engine::validHost(ed->text())) {
                msg->setText("服务器请填主机名或 IPv4，可带端口。");
                return;
            }
        if (!turn->text().isEmpty() &&
            (!ice->isChecked() || tu->text().isEmpty() || tp->text().isEmpty())) {
            msg->setText("使用 TURN 需启用 ICE 并填写 TURN 账号和密码。");
            return;
        }
        c.user = user->text();
        c.ip = ip->currentText();
        c.port = a;
        c.rtp = b;
        c.server = server->text();
        c.password = pw->text();
        c.ice = ice->isChecked();
        c.h264 = enableVideo->isChecked();
        s.setValue("h264", c.h264);
        c.stun = stun->text();
        c.turn = turn->text();
        c.turnUser = tu->text();
        c.turnPassword = tp->text();
        s.setValue("ip", c.ip);
        s.setValue("user", c.user);
        s.setValue("server", c.server);
        s.setValue("port", a);
        s.setValue("rtp", b);
        s.setValue("stun", c.stun);
        s.setValue("ice", c.ice);
        s.setValue("turn", c.turn);
        s.setValue("turnUser", c.turnUser);
        s.sync();
        d.accept();
    });
    return d.exec() == QDialog::Accepted;
}

class Stage : public QWidget {
    Engine &e;

  public:
    QString status = "正在启动";
    Stage(Engine &e) : e(e) {
        setMinimumSize(430, 245);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(rect(), 18, 18);
        p.setClipPath(clip);
        QLinearGradient bg(0, 0, width(), height());
        bg.setColorAt(0, QColor("#102342"));
        bg.setColorAt(1, QColor("#182e61"));
        p.fillRect(rect(), bg);
        auto text = [&](QRect r, QString s, int size, QString color, int flags = Qt::AlignCenter) {
            QFont f = font();
            f.setPixelSize(size);
            f.setBold(size >= 18);
            p.setFont(f);
            p.setPen(QColor(color));
            p.drawText(r, flags, p.fontMetrics().elidedText(s, Qt::ElideMiddle, r.width()));
        };
        int w = width(), h = height(), x = w / 2, y = h / 2;
        QImage main = e.remote.latest(), self = e.local.latest();
        if (e.video && e.online && !main.isNull()) {
            QSize sz = main.size().scaled(size(), Qt::KeepAspectRatio);
            p.drawImage(QRect((w - sz.width()) / 2, (h - sz.height()) / 2, sz.width(), sz.height()),
                        main);
            if (!self.isNull() && e.sending) {
                int k = qBound(100, w / 5, 160);
                QRect r(w - k - 16, h - k * 3 / 4 - 16, k, k * 3 / 4);
                p.fillRect(r.adjusted(-2, -2, 2, 2), Qt::white);
                p.drawImage(r, self.mirrored(true, false));
            }
        } else {
            for (int i = 0; i < 30; i++) {
                QPainterPath a;
                a.moveTo(-4, h * .67 + i * 4);
                a.cubicTo(w * .28, h * .19 + i * 5, w * .60, h * 1.40 - i * 4, w + 5, h * .42 + i * 4);
                p.setPen(QPen(QColor(98, 158, 255, 46 - i), 1));
                p.drawPath(a);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(85, 147, 255, 32));
            p.drawEllipse(QPoint(x, y - 32), 49, 49);
            p.setBrush(QColor("#3463db"));
            p.drawEllipse(QPoint(x, y - 32), 39, 39);
            if (e.call < 0) {
                p.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap));
                int bars[] = {4, 10, 16, 8, 12, 6, 3};
                for (int i = 0; i < 7; i++)
                    p.drawLine(x - 18 + i * 6, y - 32 - bars[i], x - 18 + i * 6, y - 32 + bars[i]);
            } else
                text({x - 34, y - 56, 68, 48}, e.peer.section('@', 0, 0).left(4), 20, "#ffffff");
            text({16, y + 26, w - 32, 32},
                 e.call < 0 ? (e.cfg.room.active() ? (e.paired ? "双方在线" : "跨网房间")
                               : e.ready           ? "准备通话"
                                                   : "连接未就绪")
                            : e.peer,
                 21, "#ffffff");
            text({12, y + 62, w - 24, 24},
                 e.call < 0 && e.ready && status == "准备就绪" ? "选择联系人，或输入对方的 SIP 地址"
                                                               : status,
                 14, "#b4c9ed");
        }
        auto pill = [&](int left, int width, QString s) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(10, 22, 46, 195));
            p.drawRoundedRect(QRect(left, 15, width, 29), 14, 14);
            text({left, 15, width, 29}, s, 12, "#e3efff");
        };
        pill(15, 115,
             e.cfg.room.active() ? "WSS / ICE"
             : e.cfg.lab         ? "本机测试源"
                                 : (e.call < 0 ? (e.cfg.ice ? "ICE 已启用" : "SIP / UDP")
                                               : (e.video ? "视频通话" : "语音通话")));
        if (e.online)
            pill(w - 96, 80, clockText(int(e.duration.elapsed() / 1000)));
    }
};
