# Tsukihime HD 1.0.10-HD.9 验收记录

本次将 01–16 合为一次升级。包名 `local.tsukihime.android.hd`，版本代码 9。Android 5.1 起可安装（minSdk 22，targetSdk 36）。本轮实机未连接，未实测所有系统版本。旧存档使用 ONS 2.08，新存档有 HD08 标记及 CRC32。请覆盖安装，勿删除应用数据。旧版无法直接读取新写入的存档。首次写入空槽时没有前一版本可恢复。

**测试环境**　下表“模拟器”均指 TsukihimeHD3WideApi27，Android 8.1 API 27，x86_64，2656×1220，软件模拟。覆盖安装前和启动时检查飞行模式为 1、Wi-Fi 为 0、无默认网络。模拟器为既有安装，未清除应用数据。本轮没有全新安装测试。节选证据见 [测试目录](../tests/evidence/)。用序章原存档的副本调整脚本位置进入指定片段，未修改安装包或原剧本。独立模块测试调用同版 C++ 代码，和游戏内操作分开记录。

## 签名与资源

- [安装包](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases/download/v1.0.10-HD.9/Tsukihime-HD.apk)　1,812,159,943 字节。SHA-256 为 `9249f6a186121d3022623511ebf14d7743813cd6d6fc63228a7da387470ec25c`。
- [apksigner](Tsukihime-HD-signature.txt) 校验 v1、v2、v3。证书 SHA-256 与 HD.6 相同。保管工程 signing 目录的 tsukihime-release.p12 及配套密码文件，勿公开上传。
- [逐文件核对](../tests/evidence/hd9-audit.json) 除签名外仅 Manifest、classes.dex 和三种 ABI 的 libonsyuri.so 有变化。ZIP 16 KiB 对齐检查和原生库 PT_LOAD 对齐检查通过。未在 16 KiB 页设备运行。
- 237 张立绘、166 张事件 CG、5 张序章图，26 个 WAV 与原版一致。剧情与原版的 780 条 mp3loop、960 条 wave、6 条 waveloop 指令未改。本轮未完整试听逐场景音画，也没有增加网络依赖。
- [重建说明](../docs/BUILD.md) · [签名安装日志](../tests/evidence/deploy9.log) · [测试过程](../tests/evidence/retest9.log)

## 启动闪退回归

HD.8 是联调包。它在横屏启动时偶发两次创建游戏页，同一进程两次进入 SDL_main，导致 EGL 上下文冲突和 SIGSEGV。[系统事件](../tests/evidence/launch8-events.log) · [故障日志](../tests/evidence/failure-sprite-logcat.txt)

HD.9 调整准备页生命周期、配置变化和游戏页启动模式。与 HD.8 相比只有 AndroidManifest.xml 和 classes.dex 内容变化，三种 ABI 的引擎二进制逐字节相同。[变更核对](../tests/evidence/hd89-delta.json) · [源码摘要](source-hashes.json)

HD.9 通过覆盖安装、复现路径、重复启动及存档恢复测试。连续两次启动再点第三次时，进程 4602 仅记录一次 SDL_main。立绘进程 4445、震屏进程 4669、中庭进程 4867 各一次，抽查的进程日志未发现新的崩溃信号。[进程记录](../tests/evidence/diagnostics9.json) · [立绘](../tests/evidence/v9-sprite-after.png) · [序章](../tests/evidence/prologue-loaded.png)

stderr.txt 中的 EGL 报错是 HD.8 失败时写入的旧记录，文件时间 03:40，早于 HD.9 安装。本轮按 PID 筛查 SDL、ONS、AndroidRuntime 和 libc 日志，未覆盖系统全部日志。

本次真实覆盖路径为 HD.6 → HD.8 → HD.9。HD.6 与 HD.9 的包名、证书、版本号顺序符合直接升级条件，未单独实测跨版本直升。中庭开关和青子序章截图来自 HD.8，HD.9 实测项目单独注明。

## 逐项结果

| 编号 | 原版预期或优化目标 | 设备与方式 | 实际结果 | 证据 | 判定 |
|---|---|---|---|---|---|
|01|震屏保留高清画面和黑边|模拟器离屏，游戏录屏|256、257、258 均按位移清空空边并保留有效图层。HD.9 从第 35654 行走到 35668 行，越过 50 ms 震屏。录屏不能逐帧验证全部 50 ms。|[像素](../tests/evidence/render.txt) · [震屏](../tests/evidence/v9-quake.webm)|离屏通过，未遍历全剧情|
|02|特殊转场保留视口分辨率|模拟器离屏|10 交叉淡化、15/18 双区遮罩、16/17 马赛克源帧与目标帧取样符合预期。18 在 1/255 混合边界按软件取整允许 2 个色阶误差|[离屏试验](../tests/evidence/render.cpp) · [结果](../tests/evidence/render.txt)|样例通过，未逐场景验证|
|03|普通与快速存档失败时保留原进度|模拟器独立模块与游戏|槽 1 和 1000 读取旧存档、写入、保留上一版、强制临时路径写入失败，主文件未变。HD.8 实际快存后快读回到当页第一句，保留原引擎页首位置，未实现逐句恢复。|[故障测试](../tests/evidence/slotcheck.txt) · [快存](../tests/evidence/lines.json)|模块通过|
|04|检测损坏并从可用备份恢复|模拟器独立模块|截断和单字节破坏均被拒绝，读取备份可还原原始数据。HD.9 读入刻意破坏一位的槽 9，恢复后与 HD.8 快存备份字节一致，原有槽 3 保持不变。旧格式只能做基础筛查|[测试代码](../tests/evidence/slots.cpp) · [结果](../tests/evidence/slotcheck.txt)|恢复通过，提示文案未核实|
|05|播放和淡变使用同一音量刻度|源码、资源审核|开始播放统一按 0–100 映射到 0–128，原脚本音频引用已核对。同设定下新版部分音乐可能更响|[资源](../tests/evidence/hd8-audit.json)|静态检查，实际听感待测|
|06|同名图片失败后可重试|模拟器独立模块|模拟首次读取失败，限时内不重读，等待 800 毫秒后成功加载同名图|[记录](../tests/evidence/cache.txt)|通过|
|07|系统返回逐级关闭面板|模拟器、源码|HD.8 用返回键退出历史和设置，正文恢复。 API 33 起使用系统返回回调|[过程](../tests/evidence/play.log)|新版安卓手势待测|
|08|不再误报光标和可选脚本缺失|模拟器|HD.8 启动及 HD.9 抽查日志未新增 system.lua、cursor0.bmp 或 cursor1.bmp 报错|[启动](../tests/evidence/cg.log) · [原日志](../tests/evidence/legacy-stderr.txt)|样例通过|
|09|在等待操作时提前解码|模拟器|独立读取真实归档的立绘、事件、序章 PNG。HD.9 走廊更换表情时记录 HD preload hit，cel_t09.png 实测命中，分辨率 1520×1920。|[解码](../tests/evidence/render.txt) · [命中日志](../tests/evidence/expression.log)|该场景通过|
|10|重复出现的立绘复用缩放结果|模拟器独立模块|A→B→A 命中原图缓存并更新摆放位置，未再次解码 A，缓存不超过 8 项|[结果](../tests/evidence/cache.txt)|通过|
|11|复用转场纹理，减少重复合成|模拟器离屏与游戏|八种模式复用同一目标纹理。中庭 5 次点击，12 fps 下 HD.8 共 612 帧，HD.9 共 599 帧，排除开头 4 帧后检测区没有低于基准 88% 的帧|[数据](../tests/evidence/v9-cg-edges.csv) · [录屏](../tests/evidence/v9-cg.webm)|中庭样例通过，12 fps 不能排除所有短闪|
|12|缩短解码带来的额外黑屏|源码、模拟器|遇到预取命中时直接使用解码结果，剧本的黑场与音乐停顿保留|[剧本核对](../tests/evidence/hd8-audit.json)|未做真机前后计时，不判定改善幅度|
|13|90/120 Hz 屏幕适配|源码|转场按当前刷新率分配帧间隔，跟随系统，无法获取时用 60 Hz|[引擎](../engine-source/OnscripterYuri-08f744b31cc1907b66a15f0402e62321a131ed81/src/onsyuri/ONScripter_effect.cpp)|高刷实机待测|
|14|响应内存压力|模拟器独立模块|触发清理函数后闲置缓存归零，使用中的图片保留，紧张期间不再缓存|[测试](../tests/evidence/cache.cpp)|模块通过，真实系统低内存事件待测|
|15|静态阅读减少刷新工作|源码、模拟器|保持事件等待，光标小区域更新复用缓存，未开启持续刷新。模拟器无可用电池功耗对照|[代码](../engine-source/OnscripterYuri-08f744b31cc1907b66a15f0402e62321a131ed81/src/onsyuri/ONScripter_standing_hd.cpp)|真机耗电待测|
|16|正文按视口重绘，原行距和选择位置不变|模拟器|1627×1220 视口正文 64 px，开关两种模式中庭同页均 6 行，含 1 行省略号。自动检测只识别出 5 个高字形区域，字形轮廓有少量位置差。HD.9 中庭与 HD.8 同页对比仅提示光标有差别。|[高清](../tests/evidence/v9-cg-after.png) · [原版](../tests/evidence/hd-off.png) · [行位](../tests/evidence/lines.json)|样例通过，其他字体、分支待测|

## 尚未覆盖

没有对 Xiaomi 17 做 90/120 Hz、系统手势、16 KiB 页、功耗或音频听感测试，也没有在 HD.9 上重新跑全路线、全结局、全分支、全部震屏、锁屏和连续 30 分钟手动游玩。高清资源提前加载依赖接下来的脚本路径，未命中时仍会同步读取。请以 HD.9 作为测试版本，勿安装 HD.8。
