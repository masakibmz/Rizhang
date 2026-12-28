# 日账 Android 空白通用版

安卓客户端使用 Kotlin、Jetpack Compose 和本机文件存储，最低版本为 Android 8.0（API 26）。应用标识为 `app.shizhang.pocketledger`。同一个 APK 打包 arm64-v8a、armeabi-v7a、x86 和 x86_64 的中文 OCR 运行库。安装时保留原签名和应用标识才可覆盖更新。

## 首次使用

全新安装仅创建一个空的默认账本。流水、账户、初始余额、目标、待报销和预算均为空。默认显示金额，关闭操作音效。首页与钱包的眼睛按钮会将选择保存到当前账本。安装包没有演示账本、个人初始化文件、密钥或外部导入文件。**覆盖更新会保留已经录入的账本**。想重新开始时，可以在「设置 → 切换账本」新建空账本，无需卸载。

- **账单和月历**。未建账户也能记支出或收入。左右滑动换日期或月份，上下拨动票据，点票据查看详情。点月历日期后可以查看当日记录。点右上角进入搜索或设置。
- **记一笔**。选择分类、金额、时间、账户或备注，点「完成」才保存。支持转账、还款、从原支出记录退款、标记待报销、照片、标签、手续费及优惠券。回收站保留 30 天。记账后可在短时间内撤销上次操作。
- **币种**。选择币种时只将币种对发送给 [Frankfurter](https://frankfurter.dev/) 获取最新参考汇率。无网络时可用缓存或手填。所有金额按百分之一单位输入，汇率以整数保存。原币金额和汇率随交易锁定，人民币整数分参与统计。卡面币种单独控制显示。
- **识别**。截图使用随包提供的 [ML Kit 中文识别模型](https://developers.google.com/ml-kit/vision/text-recognition/v2/android)，仅处理用户选取或明确粘贴的图片。语音优先使用系统提供的本机语音识别。缺少离线服务时可选择允许系统语音服务处理当次语音，或者改为输入文字。可说「咖啡十二点三八，备注给小李」。多个金额需要用「实付」或「改成」明确指定一笔，否则请修正文字。识别只生成可编辑的草稿。
- **启动和外币**。可在「设置 → 启动时打开记一笔」关闭默认弹出的记账页。每个账本记住上次新增普通收支的币种。使用外币时，点币种右侧的扫描或麦克风图标进行识别，点最右侧的汇率修改或刷新。保存前请核对币种和折合金额。
- **报表和钱包**。按月、按年查看分类、收支和结余，打开分类趋势查看一级和二级分类。钱包支持卡堆、网格、账户管理和自定义卡面，点净资产查看走势。目标留存与取回不计收支，自动计划在前台检查。信用账户可设置账单日及还款日，提醒需允许系统通知，实际送达时间由系统调度。
- **桌面小组件**。长按桌面，在启动器的小组件列表里选择「日账 · 随手记」。组件支持快速记账、截图和语音，拉大后可看最近流水。锁屏展示由系统和启动器决定。金额隐藏或锁屏模式下不显示流水及金额。深链仅接受 `shizhang://entry`、`shizhang://ocr` 和 `shizhang://voice`。

## 迁移和备份

账本默认位于应用私有的 noBackupFilesDir，每本账使用独立目录和两份轮换 JSON。先检查数据结构与金额，再写临时文件、刷盘、回读并原子替换对应槽位。启动时选择最新的有效版本，避免从坏文件静默重建。卸载会清除应用数据，本机自动备份不能替代外部备份。

1. iPhone 端按账本从「设置 → 导入与导出」导出完整 JSON，复制到自己的安卓手机。
2. 安卓端打开相同菜单，选择「恢复到空账本」，核对笔数、账户和照片后确认。恢复会重新分配本地照片编号。反向迁移也请使用完整 JSON。
3. 日常交换可在「设置 → 多设备同步」选全量或增量文件，默认账本对应默认账本，其他账本首次用空白的非默认账本配对。漏过增量时重新导出全量包。同步包传递流水、原币和删除标记，不包含余额初值、照片或预算。安卓不使用 CloudKit。
4. 从钱迹迁移时选择原始 XLSX 第一张表或 UTF-8 CSV，预览并确认后写入。模板 CSV 输出人民币汇总口径，跳过关联退款。换机请优先用完整备份。校验码用于发现文件损坏，请只接收可信的明文备份和同步包。

## 构建与验证

保留仓库中的 `banmei-web/dist`、`shizhang/native-ios` 和 iPhone 原图资源。需要 Node.js、JDK 21、Android SDK Platform 35、Build Tools 35.0.0，设置 JAVA_HOME、ANDROID_HOME。使用 Gradle Wrapper 8.11.1。在仓库根目录运行以下 PowerShell 命令。Windows 使用短英文输出路径可避免部分 Gradle 测试进程无法加载中文路径下的类。

```powershell
npm ci --prefix shizhang --no-audit --no-fund
Set-Location shizhang/native-android
$build = Join-Path $env:TEMP 'rizhang-android-out'
.\gradlew.bat "-PrzBuildDir=$build" app:testDebugUnitTest app:lintRelease app:assembleRelease
python tests/check_apk.py "$build\outputs\apk\release\app-release-unsigned.apk"
```

已配置 iPhone 项目的 Windows GNUstep 和 Zig 时，可在同一目录运行跨端测试。测试在临时目录生成合成样本，核对完整备份校验码、照片、汇率锁定和同步包。

```powershell
python tests/run_interop.py "-PrzBuildDir=$build"
```

用 PowerShell 7 运行 `.\package.ps1 -BuildDir $build` 可生成签名 APK。默认会重新运行测试和编译。已在相同源码上完成上述检查时可加 `-SkipBuild`。脚本只做本机打包，不连接手机。第一次签名会在当前用户的 `%LOCALAPPDATA%\Rizhang\android-signing` 创建专用更新密钥和受 Windows DPAPI 保护的密码。以后的版本继承该身份。请妥善保留签名材料及其 Windows 用户环境，勿上传仓库或分发给安装者。更换签名密钥将影响覆盖更新。

公共素材由 [prepare-assets.mjs](prepare-assets.mjs) 在构建目录重新生成。内置分类、图标、卡面和 WAV 来自现有日账工程，随包保留图标许可说明。构建脚本不需要从 iPhone 安装包读取任何数据。
