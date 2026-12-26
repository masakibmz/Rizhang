# 日账 · Rizhang

日账是一款本地记账的 iPhone 应用，使用 Objective-C 和 UIKit 编写。支持支出、收入、转账、还款、关联退款、月历、分类报告、钱包和钱迹账单导入。

当前原生版本为 **0.5.8（build 24）**，最低系统版本为 iOS 16，目标架构为 ARM64。

钱包将普通账户的余额和信用卡、信用支付账户的可用信用额度分开汇总。两栏只计算已填写的账户，未填写的数量在对应栏内提示。可用信用额度表示还能使用的金额，不代表欠款。

## 常用操作

- **记还款**。实际还款后，点「钱包 → 还款」或「＋ → 还款」，选择付款账户和要还的信用卡、花呗或白条，输入金额后点「完成」。也可以展开钱包卡片，点对应卡片的「记还款」，这张卡会自动填入「还款至」。日账只记录资金变动，不能代扣或向银行发起还款。还款本金不重复计入支出，手续费按原规则单独计入。
- **记退款**。打开原支出，在金额下方点「记录退款」。已全额退款的账单不会再显示该入口。
- **查流水**。账单页的「全部账单」可搜索历史记录。「筛选」只影响当日明细。月历和报告都有「本月明细」。
- 在「报告」中上下滑动，月份和图表切换按钮会留在顶部。点按圆环选择分类，按住后可以沿环拖动。横拖柱状图可切换月份。两种图表切换时保留月份和选中的分类，也可以中途点回原图。
- **找更多选项**。记账页的「全部分类」保留完整分类列表。右上角的「选项」按账单类型提供手续费、优惠券、标签等设置。账户类型默认列出五种常用类型，其他类型可点「更多类型」展开。

## 从哪里开始

| 目录 | 用途 |
| --- | --- |
| [shizhang/native-ios](shizhang/native-ios) | 当前原生应用。入口为 [Main.m](shizhang/native-ios/Main.m)，构建脚本为 [build.py](shizhang/native-ios/build.py) |
| [banmei-web/dist](banmei-web/dist) | 网页交互参考，也提供打包所需的分类、图标、品牌资源和卡片素材 |
| [shizhang/tests](shizhang/tests) | 动画与布局、账本模型、导入核对和真机演示测试 |
| [shizhang/preview-ios](shizhang/preview-ios) | 早期预览工程，当前构建仍调用其中的应用图标生成脚本 |
| [shizhang/ios](shizhang/ios) 与 [shizhang/src](shizhang/src) | 早期 Capacitor 和 React 实现，iOS 资源目录中保留了应用图标原图 |

## 在 Windows 上构建原生 IPA

准备 Python 3、Node.js 和 npm。已验证的工具链包括 Zig 0.14.1 和 LLVM 的 Mach-O 链接器。可以将 `zig`、`ld64.lld` 加入 PATH，或将环境变量 `ZIG`、`LLD` 分别设为对应的可执行文件路径。脚本也支持 Rust 工具链提供的 `rust-lld.exe`。

从仓库根目录打开 PowerShell，保留两个项目目录的相对位置。

```powershell
npm ci --prefix .\shizhang --no-audit --no-fund
python .\shizhang\native-ios\build.py --compile-only
python .\shizhang\native-ios\build.py
```

默认产物位于 `shizhang/reports/candidate/`。使用 `--release` 会把 IPA 写到仓库根目录。安装时需要另行签名。覆盖升级前先在「设置 → 导入与导出」备份完整账本，保留原应用和签名身份。

## 测试与数据

使用以下命令运行本地布局和手势测试。

```powershell
zig cc .\shizhang\tests\motion.c -O2 -o "$env:TEMP\rizhang-motion.exe"
& "$env:TEMP\rizhang-motion.exe"
```

[rizhang.m](shizhang/tests/rizhang.m) 在 GNUstep Foundation 下测试账户余额、分类、换向和编辑草稿。[interaction.h](shizhang/tests/interaction.h) 中的演示场景使用内存账本。[device.py](shizhang/tests/device.py) 会重新启动应用，观察正在使用的手机时请勿运行。用 `light-reportscroll` 和 `dark-reportscroll` 场景可检查收入柱状图上滑后，月份栏是否停在状态栏下方。

账本和备份包含敏感信息。请将实际流水、导入文件、备份、签名凭据和真机截图留在仓库外。
