# 在 Xcode 构建日账与小组件

`App.xcodeproj` 保留原有的 Capacitor `App`。运行这版日账时请选 **RizhangNative** 共享方案。它用同一份 [Main.m](../../native-ios/Main.m) 编译原生账本，并在 `PlugIns/RizhangWidget.appex` 嵌入独立的 SwiftUI 扩展。宿主额外编译 [WidgetBridge.swift](NativeHost/WidgetBridge.swift)，在成功发布共享快照后调用 [WidgetCenter](https://developer.apple.com/documentation/widgetkit/widgetcenter) 请求刷新。

## 通过 GitHub Actions 构建可重新签名的小组件包

[Build iOS app and widget](../../../.github/workflows/ios-widget.yml) 只接受手动触发，使用 GitHub 托管的标准 Mac 和只读仓库权限。Xcode 使用 iPhoneOS SDK 同时编译宿主、刷新桥和扩展，不使用开发者证书。构建产物仅包含两份可执行文件、扩展 Info.plist 和构建清单。个人配置、账单、签名文件均不需要上传。

1. 在 GitHub → Actions → Build iOS app and widget → Run workflow 选择要构建的分支和可用 Mac。等待成功后下载 `Rizhang-WidgetKit-<提交号>` 的 ZIP。只使用本仓库可信提交生成的产物，核对运行中的提交号。
2. 保持 ZIP 原样，在同一版本源码的仓库根目录运行以下命令。把路径替换为刚下载的文件。

   ```powershell
   python shizhang/native-ios/build.py --release --widget-kit "C:\Downloads\Rizhang-WidgetKit-提交号.zip"
   ```

3. 也可在本机把 ZIP 保存为 `shizhang/reports/widget-kit/Rizhang-WidgetKit-<版本>-b<构建号>.zip`，例如 `Rizhang-WidgetKit-0.5.33-b50.zip`。脚本会验证源码摘要、两个 ARM64 可执行文件、扩展类型、版本和应用标识。只有原生输入匹配才会组装，源文件变动后请重新编译。单独传 `--app-only` 会生成文件名带 AppOnly 的调试版本。
4. 带组件的 IPA 保留 `Payload/Shizhang.app/Shizhang`、原 bundle ID 和本机资源，在 `PlugIns/RizhangWidget.appex` 放入扩展。使用 [Sideloadly](https://sideloadly.io/) 重新签名时保留扩展，不要启用 Remove Extensions 移除该插件。主程序和扩展都需重新签名。覆盖前备份账本，保持相同签名身份和应用标识。
5. 安装后先打开日账。进入「设置 → 小组件」查看宿主检测结果。主程序和扩展都能访问同一 App Group 时，组件才会读到真实快照。没有共享权限时，已保留的组件显示日期和记账快捷入口，不会显示虚构的账本金额。此路径使用文件同步，CloudKit 私有数据库需按下文配置。

## 构建与签名

1. 在 macOS 安装含 iOS 17 或更新 SDK 的 Xcode、Python 3、Node.js 和 npm。部署目标为 iOS 16。仓库根目录执行以下命令，确保构建阶段能找到 Node 和 Python。使用 nvm 时请让 Xcode 的构建环境也能访问 Node。

   ```sh
   npm ci --prefix shizhang --no-audit --no-fund
   open shizhang/ios/App/App.xcodeproj
   ```

2. 在 [Rizhang.xcconfig](Rizhang.xcconfig) 核对 `RZ_BUNDLE_ID`、`RZ_APP_GROUP`、`RZ_CLOUD_CONTAINER`。默认标识为 `app.shizhang.pocketledger`，扩展追加 `.widget`。首次部署需使用当前团队可注册的标识，已有安装请先导出完整备份并核对应用标识和团队，变更签名身份可能无法访问原沙盒。
3. 分别打开 **RizhangNative** 与 **RizhangWidget** 的 **Signing & Capabilities**，选择同一开发团队。两个 Target 分别需要有效的 App ID 和对应描述文件。自动签名时检查 Xcode 已为两者生成配置。扩展版本号和构建号继承同一份 xcconfig。
4. 按 [Apple 的 App Groups 配置说明](https://developer.apple.com/documentation/xcode/configuring-app-groups) 注册并在两边勾选同一个组，默认是 `group.app.shizhang.pocketledger`。核对两份 entitlements 的 `com.apple.security.application-groups` 与两份 Info.plist 的 `RZAppGroup` 解析为同一标识。快照名为 `widget-snapshot.json`，组不可用时宿主跳过写入。
5. 仅在宿主开启 [iCloud 服务](https://developer.apple.com/documentation/xcode/configuring-icloud-services) 中的 **CloudKit**，选择专用容器，默认是 `iCloud.app.shizhang.pocketledger`。核对 `RZCloudContainerIdentifier` 与 `com.apple.developer.icloud-container-identifiers`。如果只需要小组件，请从宿主移除 iCloud 能力、两条 iCloud entitlement 及 `RZCloudContainerIdentifier` 键，保留两边的 App Groups。不要在未具备权限的包中仅添加容器名。
6. 确认宿主的 **Target Dependencies** 包含 `RizhangWidget`，**Embed App Extensions** 的目标为 PlugIns。**Native assets** 会运行 [native_resources.py](../../native-ios/native_resources.py)，从仓库中的网页资源、卡面与音效生成公开资源。它不会从本机个人 IPA 读取初始配置。
7. 选 **RizhangNative**，在开发设备运行或选择 **Product → Archive**。先用开发容器和测试账本验证。正式使用 CloudKit 生产环境前，在 CloudKit Console 核对并部署记录类型 `RZTransaction` 及其 `payload` 字段（Bytes）。应用仅在用户主动开启后访问当前 iCloud 账户私有数据库的 `Rizhang_<账本标识>` 自定义区域。无需为组件启用 iCloud。

仅核验编译和嵌入关系时，可在仓库根目录使用未签名的模拟器构建。真机权限和 iCloud 状态需另行测试。

```sh
xcodebuild -project shizhang/ios/App/App.xcodeproj -scheme RizhangNative \
  -configuration Debug -destination 'generic/platform=iOS Simulator' \
  CODE_SIGNING_ALLOWED=NO build
```

## 真机核对

- 首次运行宿主并保存一条测试账单，分别添加桌面小号、中号和锁屏圆形、矩形组件。中号的“截图”和“语音”分别打开选图与按住说话页面。点击底板或圆形打开记账，矩形打开语音。分别验证冷启动和前台跳转。只有完整的三个记账 URL 和可选的结尾斜杠会被接受。
- 修改预算、跨天和切换账本后查看组件。隐藏金额时快照只保留日期、版本、币种和隐藏状态等信息。过期快照提示打开应用更新。系统控制 [组件刷新时机](https://developer.apple.com/documentation/widgetkit/keeping-a-widget-up-to-date/)，宿主只能发出刷新请求。
- 截图识别选取单张支付截图，复查商户、实付、时间和账户，取消确认页后检查账本没有新增。语音授权分别测试同意、拒绝、通话中断、切后台、滑出取消和离线输入。录音停止后再试听原有操作音效。
- 同一 Apple 账户的两台设备先准备测试账本，默认账本直接对应，其他账本先通过全量文件包配对。在两端开启同步并分别新增、编辑、删除、恢复，检查账本 ID 隔离。离线修改后重新联网，返回前台或点「立即同步」。关闭自动同步不会清空本机和云端记录。

## 同步范围

应用使用 [分区变更拉取](https://developer.apple.com/documentation/cloudkit/ckfetchrecordzonechangesoperation) 和服务器变更令牌。保留 [记录系统字段](https://developer.apple.com/documentation/cloudkit/ckrecord/encodesystemfields%28with%3A%29) 以便按服务器版本有条件地分批保存。只有拉取结果写入本机、各批上传全部成功后才推进游标。失败时下次重放，已有流水按 ID 合并。切换 Apple 账户时暂停同步，核对后需重新开启。

记录名沿用流水 ID。若旧表编号不符合 [CloudKit 的记录名约束](https://developer.apple.com/documentation/cloudkit/ckrecord/id/init%28recordname%3Azoneid%3A%29)，或单条同步数据超过本应用 900,000 字节的限制，请使用文件同步。同步只处理流水及其删除状态，换机时请另做每本账的完整备份。
