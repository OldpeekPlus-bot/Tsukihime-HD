# 从 HD.9.2 源码构建 Android 版

运行环境为 Windows 及 PowerShell 7。使用 Python 3.12、JDK 17、Android SDK 36、Build Tools 36.0.0、NDK 28.2.13676358 和 SDK CMake 3.22.1。构建过程中保持三个并行任务上限。推荐把工程放在较短的英文路径下。

## 一、准备输入

下载 [签名的 HD.9.2 APK](https://github.com/OldpeekPlus-bot/Tsukihime-HD/releases/download/v1.0.10-HD.9.2/Tsukihime-HD.apk)。确认自己有权使用相应资源。在仓库根目录运行，按实际路径设置变量。

```powershell
$Sdk = 'D:\Android\Sdk'
$Jdk = 'D:\Java\jdk-17'
$Python = (Get-Command python.exe).Source
$Apk = 'D:\Downloads\Tsukihime-HD.apk'
& $Python -B tools/check.py $Apk
& $Python -B tools/prepare.py $Apk
```

第一个脚本核对发布快照、APK 和资源清单，建议在修改源码前运行。第二个脚本从指定版本提取高清归档，在 inputs 下生成 arc1.nsa 和 artwork.json。公开工程的 pack-hd.py 增加了从 签名发布包读取 14 份基础资源的入口。它会跳过已存在的高清归档条目，再写入校验过的同一份归档。原构建使用的 1.0.10 基础 APK 与独立审核归档输入仍可使用。

## 二、编译并打包

```powershell
& .\project\build-native.ps1 -Sdk $Sdk -Python $Python
& .\project\build.ps1 -Sdk $Sdk -Jdk $Jdk -Python $Python -BaseApk $Apk -ArtworkOverlay .\inputs\arc1.nsa -NativeDir .\build\native\libs
& "$Sdk\build-tools\36.0.0\apksigner.bat" verify --verbose --print-certs .\dist\Tsukihime-HD.apk
```

默认编译 arm64-v8a、armeabi-v7a 和 x86_64。只想检查模拟器原生代码时，可给第一条命令加 `-Abis @('x86_64')`。完整打包需要三种架构。输出在 dist，随包生成签名日志、应用信息、资源清单和 SHA-256 文件。

## 三、签名与数据

维护者可以通过 -SigningDir 指向已有签名目录。指定该参数时缺少密钥或密码将中止构建。首次独立构建会在 signing 目录生成自己的签名和配套密码。请私下备份。签名不同无法直接覆盖发布版，在独立模拟器上测试以保护已有进度。重新编译的 APK 摘要会变化。不要将签名、密码、存档、构建目录或原始游戏资源提交至仓库。

引擎基线为 [OnscripterYuri 08f744b](https://github.com/YuriSizuku/OnscripterYuri/tree/08f744b31cc1907b66a15f0402e62321a131ed81)，使用仓库中保留的 Android 移植源文件与第三方源码。构建脚本自动配置 CMake、整理 SDL Java 源、执行 AAPT2、D8、zipalign 和 apksigner。

## 四、存档回归

在独立的 Android 8.1 x86_64 模拟器上运行 `python tests/overwrite.py --sdk $Sdk --serial emulator-5554`，将设备编号替换为实际值。可追加 `--baseline` 指向 HD.9 标签的 ONScripter_file.cpp 以对照旧行为。脚本提取源码中的槽位读写函数，在独立临时目录中模拟禁用硬链接和写入失败。游戏内仍需按[验收记录](../release/ACCEPTANCE.md)复测。
