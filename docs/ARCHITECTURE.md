# 架构与依赖

## 从点击图标到首帧

1. PrepareActivity 在后台调用 GameContent。清单位于 assets/game-files.tsv，首次准备写入私有目录，逐文件核对大小与摘要后才启用。
2. ONScripter 通过 SDL 启动原生引擎，分别传入游戏资源和存档路径。GameSwipeSurface 区分点击和滑动，GamePanels 承担操作菜单与历史界面。
3. 原剧本使用 arc.nsa，高清覆盖使用 arc1.nsa。ONScripter_standing_hd.cpp 按剧本文件名寻找相应图像，HdPreload.inc 负责单线程预取，HdText.inc 负责文字，HdEffects.inc 处理演出。
4. 存档位于 files/saves。普通和快速存档采用 HD08 标志与 CRC32，遇到不可用主文件时尝试上一份备份。首次写入没有旧备份。HD.9.2 直接打开应用私有目录文件，避免资源回退路径改变错误码。新档和备份均先写入独立临时文件，刷盘并回读验证。先发布备份，最后重命名替换主档。

## 依赖来源

原生部分基于 [OnscripterYuri](https://github.com/YuriSizuku/OnscripterYuri/tree/08f744b31cc1907b66a15f0402e62321a131ed81)。[Android 构建脚本](../project/build-native.ps1) 固定使用 SDL 2.26.3、SDL_image 2.6.3、SDL_ttf 2.20.2、SDL_mixer 2.6.3、Lua 5.4.4、bzip2 1.0.8 以及内嵌 JPEG 和 FreeType 源码。对应许可及版权声明随源码保留。

[应用构建脚本](../project/build.ps1) 生成独立 APK。安装时会解包两份归档，安装文件加解包资源约 3.65 GB，不含系统开销。运行不依赖服务器。
