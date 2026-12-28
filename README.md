# CampusCall 校园语音与视频通信实验

CampusCall 是一个基于 C++17、Qt 和 PJSIP 的 Windows 桌面客户端，支持 SIP 语音、H.264 视频、局域网直连和 ICE 连接检查。

## 队友快速启动（Windows x64）

首次在可写目录打开终端，运行以下命令。已克隆过仓库的同学只需关闭旧版客户端，在 CampusCall 目录执行 **git pull --ff-only**。

~~~powershell
git clone https://github.com/Mocic1ovo/CampusCall.git
cd CampusCall
~~~

1. 双击仓库根目录的 **启动客户端.cmd**。程序和 Qt 依赖已放在 windows-x64，无需安装编译环境。首次阅读许可后按 Y，由本机从 Cisco 下载并校验 OpenH264。需能访问 ciscobinary.openh264.org。
2. 点左下角「跨网通话」，选择联网网卡，粘贴房主私下发来的 CC- 邀请码，点「加入房间」。队友无需登录 Cloudflare。
3. 等「双方在线」后发起语音或视频呼叫。双方戴耳机，检查 Windows 对桌面应用的麦克风和摄像头权限。此部署使用 STUN 直连，严格 NAT 或限制 UDP 的网络可能无法传输媒体。

原电脑保留 dist/data/host.bin，根目录脚本会启动本机房主版。请勿分享 data 目录。开发者可按[从源码构建](#从源码构建)编译后直接运行 dist/Start.cmd。

## 跨网通话

房主在原电脑点击「跨网通话」→「创建房间」→「复制邀请码」。房主退出房间后邀请失效。仓库中的队友版预设了本项目的信令服务地址，只允许凭邀请加入。独立部署自己的房间服务及实测方法见[跨网通话指南](docs/跨网通话指南.md)。

## 先试一次

在已编译的项目目录双击 **本机双端演示.cmd**。两个窗口的标题分别写着 A 和 B，拨号框已经填好对方的地址。窗口重叠时用 Alt + Tab 切换。

1. A 点「视频呼叫」，B 点「视频接听」。大画面显示对端解码的彩条，右下角是本地预览。观察下方 H264 的 ↑ 和 ↓ 数值。
2. A 点「暂停视频」，等两秒再点「恢复视频」。暂停期间 A 的视频发送计数应停止增长，接收仍可继续。点「挂断」。
3. B 点「语音呼叫」，A 点「语音接听」。这次只有音频统计。可切换麦克风静音，点「信令日志」查看消息，挂断后查看最近通话。
4. 再拨一次让对方点「拒接」，观察 486 Busy Here。演示完关闭两个窗口。

**演示使用测试音和彩条，扬声器不会发声。** 只在 127.0.0.1 上通信。请用下方的普通模式验证真实麦克风、扬声器和摄像头。

## 两台 Windows 电脑互拨

1. 两台电脑均按上文启动客户端，各自只开一个普通窗口。局域网直拨时无需加入房间。
2. 连接允许设备互访的同一个局域网或热点。双方戴耳机，检查 Windows 的默认输入输出设备、桌面应用麦克风和摄像头权限。若弹出防火墙提示，只在可信网络为本应用放行。
3. 双方点「账户与网络」，分别把分机设为 1001、1002。「本机 IPv4」选当前接入这个网络的网卡地址，避开 127.0.0.1、虚拟机和无关 VPN 的地址。两台可都用 SIP 5060，RTP 起始 4000，预留 UDP 4000–4016。注册服务器、STUN、TURN 留空，先关闭 ICE，勾选 H.264，点「应用并重新连接」。
4. B 点「复制地址」，把完整地址给 A。A 在顶部粘贴，例如 sip:1002@192.168.1.8:5060，实际以 B 的地址为准。A 呼叫，B 接听。双方各说一个数字让对面复述，再交换呼叫方向做视频，分别在镜头前比手势。对方能复述并辨认动作才算双向通过。
5. 截图、导出日志，填入「docs/双机联调记录.md」。普通模式使用 SIP/UDP 和 RTP，未启用端到端加密，仅在可信教学网络使用。配置、联系人和历史保存在程序旁的 data 目录。SIP 与 TURN 密码只在本次进程保存。分享材料前检查隐私。

### 常见问题

| 现象 | 检查方法 |
| --- | --- |
| 启动时找不到 DLL | 完整解压，保留 platforms 文件夹，运行 Start.cmd。首次必须能访问 ciscobinary.openh264.org，Windows 需自带 curl.exe。 |
| SIP 端口不可用 | 关闭本机多开的普通模式，或在设置里改用其他未占用端口，重新复制地址。 |
| 对方完全不响铃 | 核对 Wi-Fi 网卡和端口。校园 Wi-Fi 可能隔离客户端，换可互访的可信热点复试。不要关闭整个防火墙。 |
| 接通但单向无声 | 首先核对本地是否静音和对方输出设备。若本端 ↓ 不增长，检查对端 ↑、SDP 里的地址、媒体端口和防火墙。 |
| 视频键不可用 | 检查 H.264 开关、摄像头权限和占用情况，连接设备后重启。两端都应选择视频。 |
| 跨网呼叫 | 需双方可达且获授权的 SIP 注册服务和两个分机，先确认「已注册」，再启用 ICE，按服务配置 STUN 及可选 TURN 账号。重启后重新填写密码。看到 host → host 只证明选中了主机地址。 |

## 如何查看通信记录

- 运行下方的自动测试后，用 Wireshark 打开 tests/results/video.pcap，过滤 sip，展开 INVITE 和对应的 200 OK 查看 SDP。用同目录的日志和截图交叉核对。
- 回环测试将两端成功发送的 UDP 载荷封装为 Wireshark Upper PDU。记录没有以太网头和实际 IP 头，不能用来证明网卡收发或测量真实链路时延。双机实际抓包步骤见[双机联调记录](docs/双机联调记录.md)。
- 在保留实验材料的原工作目录，可双击「查看通话抓包.cmd」打开 docs/evidence/video.pcap，配合 docs 下的现场验收讲稿复核报告。

## 从源码构建

本机复用 D:\Tools\Qt\5.12.12\msvc2017_64 和 D:\Tools\VS2017BuildTools，使用 MSVC 14.16 x64、Windows SDK 10.0.19041.0、Python 3.8+ 与 pip、PowerShell 7、Windows curl.exe 和 tar.exe。不同安装位置请先在当前命令行指定 QT_ROOT、VCVARS、VC_REDIST_DIR，分别指向 Qt 根目录、vcvars64.bat 和 x64 的 Microsoft.VC141.CRT 目录。

在源码根目录执行 scripts\rebuild.cmd。首次构建需要联网下载 CMake 3.31.6、Ninja 和 Cisco 二进制组件。脚本在 .work 内校验、展开依赖，仅在编译期间用空闲盘符 V 映射工程路径。产物在 dist，构建日志在 .work/build.log。安装路径有中文或空格时保留此映射步骤。构建前关闭运行中的客户端。

用 PowerShell 7 在根目录运行以下命令复测。先关闭双端演示以释放端口。结果覆盖 tests/results 下的同名文件，保留 docs/evidence 不变。

~~~powershell
foreach ($mode in 'voice','video','reject','ice') {
    & .\tests\run.ps1 -Mode $mode
}
python -X utf8 tests/verify.py
~~~

## 代码与依赖

- src/main.cpp 选择普通、演示或自动测试模式。src/window.h、view.h 负责界面，engine.cpp 负责 SIP、媒体和 ICE。runner.h 驱动自动测试，trace.cpp 仅在本机自动测试时保存限定端口的回环发送载荷。
- scripts/prepare.ps1 列出下载地址、版本与 SHA-256。scripts/loopback.py 在 PJSIP 2.18 源码中增加显式绑定回环地址时的 ICE 候选支持及回环发送记录回调。tests/packets.py 将测试载荷合并成 pcap。
- [PJSIP](https://github.com/pjsip/pjproject/tree/2.18)、[Qt](https://download.qt.io/archive/qt/5.12/5.12.12/)、[SDL2](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10)、[OpenH264](https://github.com/cisco/openh264/releases/tag/v2.6.0)、[bzip2](https://sourceware.org/bzip2/) 使用各自许可，参见运行目录 licenses。OpenH264 Video Codec provided by Cisco Systems, Inc. 运行包不含 Cisco 的预编译 DLL，由终端用户单独获取。涉及对外分发时应同时核对 PJSIP 的 GPL 条款及其他组件的许可。
