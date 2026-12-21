# Tsukihime HD · Android

**1.0.10-HD.9**　·　Android 5.1+　·　横屏 4:3　·　离线单包　·　简体中文

[**下载 HD.9 APK**](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases/download/v1.0.10-HD.9/Tsukihime-HD.apk)　·　[发行说明](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases/tag/v1.0.10-HD.9)　·　[验收记录](release/ACCEPTANCE.md)　·　[构建指南](docs/BUILD.md)　·　[反馈问题](https://github.com/OldpeekPlus-bot/Tsukihime-HD/issues/new/choose)

基于 OnscripterYuri 的《月姬》非官方 Android 移植。保留原剧本的 640×480 逻辑坐标和背景构图，按手机实际显示区域绘制高清立绘、事件 CG 和文字。可随时切回原版图像。原作含成人向内容，仅适合成年人。

| 走廊 · 高清立绘 | 中庭 · 事件 CG |
|:--:|:--:|
| [![走廊实测](tests/evidence/v9-sprite-after-small.png)](tests/evidence/v9-sprite-after.png) | [![中庭实测](tests/evidence/v9-cg-after-small.png)](tests/evidence/v9-cg-after.png) |

## 安装与游玩

1. 在 [Releases](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases) 下载 **Tsukihime-HD.apk**。只安装这一份文件。首次启动会在本地校验和解包，请预留超过 4 GB 可用空间。
2. 从桌面启动 **Tsukihime HD**。轻触推进剧情，向下滑动打开操作菜单，向上滑动查看文字历史。游戏画面没有常驻浮动按钮。
3. 在「设置 → 高清模式」切换画质。全新配置默认开启，包含 237 张立绘、166 张事件 CG 和 5 张青子序章图。
4. 使用早期同签名 HD 版时，建议覆盖安装并保留应用数据。HD.9 新存档带校验和，旧版可能读不出来。**已经安装 HD.10 的玩家请勿降级，也不要卸载清数据。**

包名为 `local.tsukihime.android.hd`，版本代码为 9。支持 arm64-v8a、armeabi-v7a 和 x86_64。安装包共 1,812,159,943 字节。[校验文件](release/Tsukihime-HD-SHA256.txt) · [签名验证](release/Tsukihime-HD-signature.txt)

```text
9249f6a186121d3022623511ebf14d7743813cd6d6fc63228a7da387470ec25c
```

## 这个版本验证了什么

HD.9 修复了横屏启动时重复创建 SDL 引擎的问题。Android 8.1 模拟器实测覆盖安装、飞行模式启动、重复启动和损坏存档恢复。存档按原引擎行为恢复到当前页开头。真机高刷新率、全路线、所有结局和长时间游玩仍待验证。

[16 项验收表与证据](release/ACCEPTANCE.md) 区分 HD.9 实测、早期版本对照和独立模块测试。欢迎提交可复现的问题或补充真机结果。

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
