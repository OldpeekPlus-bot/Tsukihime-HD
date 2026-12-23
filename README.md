# Tsukihime HD · Android

**1.0.10-HD.9.2**　·　Android 5.1+　·　横屏 4:3　·　离线单包　·　简体中文

[**下载 HD.9.2 APK**](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases/download/v1.0.10-HD.9.2/Tsukihime-HD.apk)　·　[发行说明](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases/tag/v1.0.10-HD.9.2)　·　[验收记录](release/ACCEPTANCE.md)　·　[构建指南](docs/BUILD.md)　·　[反馈问题](https://github.com/OldpeekPlus-bot/Tsukihime-HD/issues/new/choose)

基于 OnscripterYuri 的《月姬》非官方 Android 移植。保留原剧本的 640×480 逻辑坐标和背景构图，按手机实际显示区域绘制高清立绘、事件 CG 和文字。可随时切回原版图像。原作含成人向内容，仅适合成年人。

| 走廊 · 高清立绘 | 中庭 · 事件 CG |
|:--:|:--:|
| [![走廊实测](tests/evidence/v9-sprite-after-small.png)](tests/evidence/v9-sprite-after.png) | [![中庭实测](tests/evidence/v9-cg-after-small.png)](tests/evidence/v9-cg-after.png) |

## HD.9.2 存档修复

修复了再次保存到已有槽位时提示“未能写入存档，请检查可用空间”的问题。普通存档和快存都保留上一份有效备份。

**已安装 HD.9 的玩家请直接覆盖安装，勿卸载或清除数据。** 如果旧版已提示写入失败，只能从最后一次成功存入的进度继续。原引擎按剧情页记录进度，读档时可能从当前页开头重读。

## 安装与游玩

1. 在 [Releases](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases) 下载 **Tsukihime-HD.apk**。只安装这一份文件。首次启动会在本地校验和解包，请预留超过 4 GB 可用空间。
2. 从桌面启动 **Tsukihime HD**。轻触推进剧情，向下滑动打开操作菜单，向上滑动查看文字历史。游戏画面没有常驻浮动按钮。
3. 在「设置 → 高清模式」切换画质。全新配置默认开启，包含 237 张立绘、166 张事件 CG 和 5 张青子序章图。
4. 使用早期同签名 HD 版时，建议覆盖安装并保留应用数据。HD.9 新存档带校验和，旧版可能读不出来。**已经安装 HD.10 的玩家请勿降级，也不要卸载清数据。**

包名为 `local.tsukihime.android.hd`，版本代码为 11。支持 arm64-v8a、armeabi-v7a 和 x86_64。安装包共 1,812,164,039 字节。[校验文件](release/Tsukihime-HD-SHA256.txt) · [签名验证](release/Tsukihime-HD-signature.txt)

```text
9cf20124f8c2fb72717c68cfdca9875b2dff4fd47275dda6f93c7783f995e17c
```

## 这个版本验证了什么

Android 8.1 模拟器在序章医院场景复现了旧版故障。升级后首次存档、跨页连续覆盖、快速存读档、强制结束后读档均通过。旧格式对照档逐字节保留。本次未在 Xiaomi 17 上实测，也未重跑全路线。

[存档专项验收与截图](release/ACCEPTANCE.md) · [HD.9 历史验收](https://github.com/OldpeekPlus-bot/Tsukihime-HD/blob/v1.0.10-HD.9/release/ACCEPTANCE.md) · [版本记录](CHANGELOG.md)

## 项目目录

| 路径 | 内容 |
|---|---|
| [project/app](project/app/) | Android 入口、手势、菜单、历史和资源准备 |
| [engine-source](engine-source/) | 移植引擎、高清渲染和构建所需第三方源码 |
| [project/tools](project/tools/) | 资源打包、清单和原生库核验 |
| [tools](tools/) | 快照检查与发布版资源准备 |
| [docs](docs/) | 构建方法、架构和依赖说明 |
| [tests/evidence](tests/evidence/) | 模拟器截图、片段、日志和模块用例 |
| [release](release/) | 验收表、包信息、签名记录和逐项摘要 |

## 参与开发

参阅 [贡献指南](CONTRIBUTING.md)、[架构与依赖](docs/ARCHITECTURE.md) 和 [版本记录](CHANGELOG.md)。提交前请保护私人存档和签名材料。

引擎沿用 [OnscripterYuri](https://github.com/YuriSizuku/OnscripterYuri) 的 [GPL v2 许可文本](LICENSE) 及各文件声明。第三方依赖保留各自许可。游戏剧本、美术、音乐、字体和汉化内容归各自权利人所有，代码许可不覆盖这些素材。
