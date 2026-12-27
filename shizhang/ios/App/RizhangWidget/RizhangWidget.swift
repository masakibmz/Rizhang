import SwiftUI
import WidgetKit

private enum Destination {
    static let entry = URL(string: "shizhang://entry")!
    static let ocr = URL(string: "shizhang://ocr")!
    static let voice = URL(string: "shizhang://voice")!
}

private struct LedgerFace: View {
    let entry: LedgerEntry
    @Environment(\.widgetFamily) private var family
    private let accent = Color(red: 0.95, green: 0.35, blue: 0.12)

    @ViewBuilder var body: some View {
        if #available(iOS 17.0, *) {
            content.containerBackground(for: .widget) {
                Color(uiColor: .secondarySystemGroupedBackground)
            }
        } else {
            content
        }
    }

    @ViewBuilder private var content: some View {
        Group {
            switch family {
            case .accessoryCircular:
                circular.widgetURL(Destination.entry)
            case .accessoryRectangular:
                rectangular.widgetURL(Destination.voice)
            case .systemMedium:
                medium.widgetURL(Destination.entry)
            default:
                small.widgetURL(Destination.entry)
            }
        }
        .lineLimit(1)
        .minimumScaleFactor(0.62)
        .monospacedDigit()
        .privacySensitive()
    }

    private var small: some View {
        VStack(alignment: .leading, spacing: 5) {
            HStack {
                Label(entry.snapshot == nil ? "日账" : "今日支出", systemImage: entry.snapshot == nil ? "book.closed.fill" : "sun.max.fill")
                    .foregroundStyle(accent)
                Spacer()
                Image(systemName: "plus.circle.fill").foregroundStyle(accent).font(.title3)
            }
            .font(.caption.weight(.semibold))
            if let data = entry.current, let daily = data.todayExpense, let monthly = data.monthExpense {
                Text(LedgerEntry.amount(daily)).font(.system(size: 28, weight: .bold, design: .rounded))
                Spacer(minLength: 2)
                Text("本月 \(LedgerEntry.amount(monthly))").font(.caption.weight(.medium))
                if let value = entry.progress, let rest = data.budgetRemaining {
                    ProgressView(value: value).tint(rest < 0 ? .red : accent)
                    Text(rest < 0 ? "超支 \(LedgerEntry.amount(-rest))" : "剩余 \(LedgerEntry.amount(rest))")
                        .font(.caption2).foregroundStyle(.secondary)
                } else {
                    Text("轻点记一笔").font(.caption2).foregroundStyle(.secondary)
                }
            } else {
                Spacer()
                if entry.snapshot == nil {
                    Text(entry.date, format: .dateTime.month().day())
                        .font(.system(size: 23, weight: .bold, design: .rounded))
                    Text(entry.date, format: .dateTime.weekday(.wide))
                        .font(.caption).foregroundStyle(.secondary)
                }
                Spacer(minLength: 3)
                Text(entry.placeholder).font(.subheadline.weight(.semibold))
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
    }

    private var medium: some View {
        HStack(spacing: 14) {
            small.frame(maxWidth: .infinity)
            Divider()
            VStack(alignment: .leading, spacing: 6) {
                if let recent = entry.current?.recent, !recent.isEmpty {
                    ForEach(recent.indices, id: \.self) { index in
                        let row = recent[index]
                        let credit = row.type == "收入" || row.type == "退款"
                        HStack(spacing: 4) {
                            Text(row.category.isEmpty ? row.type : row.category)
                                .foregroundStyle(.secondary)
                            Spacer(minLength: 2)
                            Text((credit ? "+" : "") + LedgerEntry.amount(row.amount, symbol: false))
                                .fontWeight(.medium)
                                .foregroundStyle(credit ? Color.green : Color.primary)
                                .layoutPriority(1)
                        }
                        .font(.caption)
                    }
                } else {
                    Text(entry.snapshot?.masked == true ? "流水已隐藏" : "快速记账")
                        .font(.caption.weight(.semibold)).foregroundStyle(.secondary)
                    Link(destination: Destination.entry) {
                        Label("手动记账", systemImage: "square.and.pencil")
                            .font(.subheadline.weight(.semibold))
                            .frame(maxWidth: .infinity, minHeight: 36)
                            .foregroundStyle(accent)
                            .background(accent.opacity(0.13), in: Capsule())
                    }
                }
                Spacer(minLength: 2)
                HStack(spacing: 6) {
                    shortcut("截图", "text.viewfinder", Destination.ocr)
                    shortcut("语音", "mic.fill", Destination.voice)
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
        }
    }

    private func shortcut(_ title: String, _ icon: String, _ url: URL) -> some View {
        Link(destination: url) {
            HStack(spacing: 3) {
                Image(systemName: icon)
                Text(title)
            }
            .font(.caption2.weight(.semibold))
            .frame(maxWidth: .infinity, minHeight: 32)
            .foregroundStyle(accent)
            .background(accent.opacity(0.13), in: Capsule())
        }
    }

    @ViewBuilder private var circular: some View {
        if let value = entry.progress {
            Gauge(value: value) {
                Text("预算")
            } currentValueLabel: {
                Text("\(Int((100 * value).rounded()))%").font(.caption.bold())
            }
            .gaugeStyle(.accessoryCircularCapacity)
            .accessibilityLabel("本月预算已用")
        } else {
            ZStack {
                AccessoryWidgetBackground()
                Image(systemName: "plus").font(.title2.bold()).accessibilityLabel("记一笔")
            }
        }
    }

    private var rectangular: some View {
        VStack(alignment: .leading, spacing: 2) {
            Label("日账 · 语音记账", systemImage: "mic.fill").font(.caption.weight(.semibold))
            if let data = entry.current, let daily = data.todayExpense, let monthly = data.monthExpense {
                Text("今日支出 \(LedgerEntry.amount(daily))").font(.headline)
                Text("本月 \(LedgerEntry.amount(monthly))").font(.caption)
            } else {
                Text(entry.snapshot == nil ? "轻点打开，按住说话" : entry.placeholder).font(.subheadline)
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

@main
struct RizhangWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "RizhangLedger", provider: LedgerProvider()) { entry in
            LedgerFace(entry: entry)
        }
        .configurationDisplayName("日账 · 随手记")
        .description("查看支出、预算和最近流水，轻点打开记账、截图或语音。")
        .supportedFamilies([.systemSmall, .systemMedium, .accessoryCircular, .accessoryRectangular])
    }
}
