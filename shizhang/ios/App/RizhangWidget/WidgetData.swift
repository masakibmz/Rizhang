import Foundation
import WidgetKit

struct LedgerSnapshot: Decodable {
    struct Row: Decodable {
        let type, category, date: String
        let amount: Int64
    }

    let version: Int
    let currency, day, month: String
    let masked: Bool
    let todayExpense, monthExpense, budget, budgetSpent, budgetRemaining: Int64?
    let recent: [Row]

    static func read() -> Self? {
        guard let group = Bundle.main.object(forInfoDictionaryKey: "RZAppGroup") as? String,
              let root = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: group),
              let data = try? Data(contentsOf: root.appendingPathComponent("widget-snapshot.json")),
              data.count < 32_768,
              let snapshot = try? JSONDecoder().decode(Self.self, from: data),
              snapshot.version == 1, snapshot.currency == "CNY", snapshot.recent.count <= 3
        else { return nil }
        return snapshot
    }

    static var example: Self {
        Self(version: 1, currency: "CNY", day: LedgerEntry.dayKey(Date()),
             month: String(LedgerEntry.dayKey(Date()).prefix(7)), masked: false,
             todayExpense: 3840, monthExpense: 158420, budget: 300000,
             budgetSpent: 158420, budgetRemaining: 141580, recent: [
                Row(type: "支出", category: "午餐", date: "12:30", amount: 2380),
                Row(type: "支出", category: "咖啡", date: "09:20", amount: 1460),
                Row(type: "收入", category: "返利", date: "09:00", amount: 320)
             ])
    }
}

struct LedgerEntry: TimelineEntry {
    let date: Date
    let snapshot: LedgerSnapshot?

    static func dayKey(_ date: Date) -> String {
        let formatter = DateFormatter()
        formatter.locale = Locale(identifier: "en_US_POSIX")
        formatter.timeZone = .current
        formatter.dateFormat = "yyyy-MM-dd"
        return formatter.string(from: date)
    }

    var current: LedgerSnapshot? {
        guard let data = snapshot, !data.masked, data.day == Self.dayKey(date) else { return nil }
        return data
    }

    var placeholder: String {
        if snapshot?.masked == true { return "金额已隐藏" }
        return snapshot == nil ? "轻点记一笔" : "打开日账更新"
    }

    var progress: Double? {
        guard let budget = current?.budget, budget > 0, let spent = current?.budgetSpent else { return nil }
        return min(1, max(0, Double(spent) / Double(budget)))
    }

    static func amount(_ cents: Int64, symbol: Bool = true) -> String {
        let value = cents.magnitude
        let fraction = value % 100
        let sign = cents < 0 ? "−" : ""
        return "\(sign)\(symbol ? "¥" : "")\(value / 100).\(fraction < 10 ? "0" : "")\(fraction)"
    }
}

struct LedgerProvider: TimelineProvider {
    func placeholder(in context: Context) -> LedgerEntry {
        LedgerEntry(date: Date(), snapshot: .example)
    }

    func getSnapshot(in context: Context, completion: @escaping (LedgerEntry) -> Void) {
        let snapshot = LedgerSnapshot.read()
        let preview = context.isPreview && snapshot != nil ? LedgerSnapshot.example : snapshot
        completion(LedgerEntry(date: Date(), snapshot: preview))
    }

    func getTimeline(in context: Context, completion: @escaping (Timeline<LedgerEntry>) -> Void) {
        let now = Date()
        let calendar = Calendar.current
        let tomorrow = calendar.date(byAdding: .day, value: 1, to: calendar.startOfDay(for: now))
            ?? now.addingTimeInterval(86_400)
        let snapshot = LedgerSnapshot.read()
        // Never label stale values as today's spending, even if the app
        // hasn't been launched since the previous calendar day.
        let entries = [LedgerEntry(date: now, snapshot: snapshot),
                       LedgerEntry(date: tomorrow, snapshot: snapshot)]
        completion(Timeline(entries: entries, policy: .after(min(tomorrow, now.addingTimeInterval(1800)))))
    }
}
