import Foundation
import WidgetKit

// Linked only in the provisioned native host. Main.m locates this public
// Objective-C name at runtime so the standalone IPA needs no Swift runtime.
@objc(RZWidgetBridge)
final class RZWidgetBridge: NSObject {
    @objc static func reloadLedgerWidgets() {
        WidgetCenter.shared.reloadAllTimelines()
    }
}
