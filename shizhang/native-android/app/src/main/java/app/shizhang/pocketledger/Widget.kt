package app.shizhang.pocketledger

import android.Manifest
import android.app.*
import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProvider
import android.content.BroadcastReceiver
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.view.View
import android.widget.RemoteViews
import java.time.*
import kotlinx.coroutines.*

private fun launch(context: Context, name: String): PendingIntent {
    val intent =
        Intent(Intent.ACTION_VIEW, Uri.parse("shizhang://$name"), context, MainActivity::class.java)
            .addFlags(
                Intent.FLAG_ACTIVITY_NEW_TASK or
                    Intent.FLAG_ACTIVITY_CLEAR_TOP or
                    Intent.FLAG_ACTIVITY_SINGLE_TOP
            )
    return PendingIntent.getActivity(
        context,
        name.hashCode(),
        intent,
        PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
    )
}

class TodayWidget : AppWidgetProvider() {
    override fun onUpdate(context: Context, manager: AppWidgetManager, ids: IntArray) {
        val state = (context.applicationContext as Rizhang).ledger
        if (state.loaded) refresh(context, state.book)
    }

    override fun onAppWidgetOptionsChanged(
        context: Context,
        manager: AppWidgetManager,
        id: Int,
        options: Bundle,
    ) {
        onUpdate(context, manager, intArrayOf(id))
    }

    companion object {
        fun refresh(context: Context, b: Book) {
            val manager = AppWidgetManager.getInstance(context)
            val ids = manager.getAppWidgetIds(ComponentName(context, TodayWidget::class.java))
            if (ids.isEmpty()) return
            val d = today()
            val totals = b.period(d.take(7)).sumBills()
            val daily = b.period(d).sumBills().expense
            for (id in ids) {
                val opts = manager.getAppWidgetOptions(id)
                val width = opts.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH)
                val height = opts.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_HEIGHT)
                val locked =
                    opts.getInt(AppWidgetManager.OPTION_APPWIDGET_HOST_CATEGORY) ==
                        android.appwidget.AppWidgetProviderInfo.WIDGET_CATEGORY_KEYGUARD
                val hide = b.hidden || locked
                val wide = width >= 280 && height >= 120
                val remote =
                    RemoteViews(
                        context.packageName,
                        if (wide) R.layout.today_widget_wide else R.layout.today_widget,
                    )
                remote.setTextViewText(R.id.widget_amount, money(daily, hide))
                val hasBudget = !hide && b.budget > 0 && height >= 130
                remote.setViewVisibility(
                    R.id.widget_progress,
                    if (hasBudget) View.VISIBLE else View.GONE,
                )
                if (hasBudget)
                    remote.setProgressBar(
                        R.id.widget_progress,
                        100,
                        (totals.budget * 100.0 / b.budget).toInt().coerceIn(0, 100),
                        false,
                    )
                val budget =
                    if (!hide && b.budget > 0 && width >= 240)
                        if (b.budget >= totals.budget)
                            "   ·   剩余 " + money(b.budget - totals.budget)
                        else "   ·   超支 " + money(totals.budget - b.budget)
                    else ""
                remote.setTextViewText(
                    R.id.widget_month,
                    "本月 " + money(totals.expense, hide) + budget,
                )
                remote.setOnClickPendingIntent(R.id.widget_root, launch(context, "entry"))
                remote.setOnClickPendingIntent(R.id.widget_entry, launch(context, "entry"))
                remote.setOnClickPendingIntent(R.id.widget_ocr, launch(context, "ocr"))
                remote.setOnClickPendingIntent(R.id.widget_voice, launch(context, "voice"))
                val visible = width >= 190
                for (key in listOf(R.id.widget_ocr, R.id.widget_voice)) remote.setViewVisibility(
                    key,
                    if (visible) View.VISIBLE else View.GONE,
                )
                val recent =
                    if (hide || !wide && height < 185) ""
                    else
                        b.rows.take(3).joinToString("\n") {
                            b.label(it).take(if (width < 220 || wide) 4 else 10) +
                                "   " +
                                money(it.amount)
                        }
                remote.setTextViewText(R.id.widget_recent, recent)
                remote.setViewVisibility(
                    R.id.widget_recent,
                    if (recent.isBlank()) View.GONE else View.VISIBLE,
                )
                manager.updateAppWidget(id, remote)
            }
        }
    }
}

class Reminder : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val pending = goAsync()
        val state = (context.applicationContext as Rizhang).ledger
        state.scope.launch {
            try {
                withTimeoutOrNull(4500) {
                    while (!state.loaded && state.readError == null) delay(100)
                }
                if (!state.loaded) return@launch
                val book = state.book
                val dates = upcoming(book)
                if (
                    LocalDate.now() in dates &&
                        (Build.VERSION.SDK_INT < 33 ||
                            context.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) ==
                                PackageManager.PERMISSION_GRANTED)
                ) {
                    val manager = context.getSystemService(NotificationManager::class.java)
                    manager.createNotificationChannel(
                        NotificationChannel(
                            "rz-due",
                            "还款提醒",
                            NotificationManager.IMPORTANCE_DEFAULT,
                        )
                    )
                    val note =
                        Notification.Builder(context, "rz-due")
                            .setContentTitle("日账 · 还款提醒")
                            .setContentText("近期有信用账户需要还款，请在钱包核对。")
                            .setSmallIcon(R.drawable.ic_notification)
                            .setAutoCancel(true)
                            .setContentIntent(
                                PendingIntent.getActivity(
                                    context,
                                    11,
                                    Intent(context, MainActivity::class.java),
                                    PendingIntent.FLAG_IMMUTABLE or
                                        PendingIntent.FLAG_UPDATE_CURRENT,
                                )
                            )
                            .build()
                    manager.notify(2001, note)
                }
                schedule(context, book)
            } finally {
                pending.finish()
            }
        }
    }

    companion object {
        private fun upcoming(book: Book): List<LocalDate> =
            book.accounts
                .filter {
                    book.isCredit(it) && book.wallet.dict(it).dict("statement").flag("notify")
                }
                .flatMap { book.cycles(it) }
                .filter { it.remaining > 0 }
                .flatMap { listOf(it.due.minusDays(3), it.due) }

        fun schedule(context: Context, book: Book) {
            val mgr = context.getSystemService(AlarmManager::class.java)
            val action =
                PendingIntent.getBroadcast(
                    context,
                    2001,
                    Intent(context, Reminder::class.java),
                    PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
                )
            val date =
                upcoming(book)
                    .map {
                        it.atTime(9, 0).atZone(ZoneId.systemDefault()).toInstant().toEpochMilli()
                    }
                    .filter { it > System.currentTimeMillis() }
                    .minOrNull()
            if (date == null) mgr.cancel(action)
            else mgr.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, date, action)
        }
    }
}
