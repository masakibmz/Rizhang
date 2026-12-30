package app.shizhang.pocketledger

import android.Manifest
import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.speech.RecognitionListener
import android.speech.RecognizerIntent
import android.speech.SpeechRecognizer
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.foundation.text.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.*
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.input.*
import androidx.compose.ui.text.style.*
import androidx.compose.ui.unit.*
import com.google.android.gms.tasks.Tasks
import com.google.mlkit.vision.common.InputImage
import com.google.mlkit.vision.text.TextRecognition
import com.google.mlkit.vision.text.chinese.ChineseTextRecognizerOptions
import java.time.*
import kotlin.math.*
import kotlinx.coroutines.*

@Composable
fun OcrScreen(inline: Boolean = false, capture: CaptureUnit? = null, compact: Boolean = false) {
    val s = rz
    val ctx = LocalContext.current
    val focus = LocalFocusManager.current
    val scope = rememberCoroutineScope()
    var launched by rememberPage("requested") { mutableStateOf(false) }
    var status by rememberPage("status") { mutableStateOf("选择一张支付成功、收款或退款截图") }
    var raw by rememberPage("raw") { mutableStateOf("") }
    val route = LocalRoute.current
    val scan = if (inline) route.entryForm.scan else remember { ScanRequest() }
    val reading = scan.reading
    val selected = capture ?: route.item as? CaptureUnit ?: CaptureUnit(s.entryUnit)
    fun analyze(uri: Uri?) {
        val bookId = s.active
        scope.launch {
            scan.run {
                if (uri == null) {
                    status = "选择一张支付成功、收款或退款截图"
                    if (!inline && s.stack.lastOrNull() === route) s.pop()
                    return@run
                }
                raw = ""
                status = "正在本机识别…"
                try {
                    val text =
                        withContext(Dispatchers.IO) {
                            val bmp = loadPicture(ctx, uri, 3100)
                            try {
                                TextRecognition.getClient(
                                        ChineseTextRecognizerOptions.Builder().build()
                                    )
                                    .use { reader ->
                                        Tasks.await(reader.process(InputImage.fromBitmap(bmp, 0)))
                                            .textBlocks
                                            .flatMap { it.lines }
                                            .sortedWith(
                                                compareBy<com.google.mlkit.vision.text.Text.Line> {
                                                        (it.boundingBox?.centerY() ?: 0) / 22
                                                    }
                                                    .thenBy { it.boundingBox?.left ?: 0 }
                                            )
                                            .joinToString("\n") { it.text }
                                    }
                            } finally {
                                bmp.recycle()
                            }
                        }
                    if (
                        s.active != bookId ||
                            route.closing ||
                            s.stack.lastOrNull() !== route ||
                            s.busy ||
                            (inline && route.entryForm.currency != selected.code)
                    )
                        return@run
                    raw = text
                    val unit = if (inline) selected.copy(rate = route.entryForm.quote) else selected
                    val draft = ocrDraft(raw, s.book, s.library, unit = unit)
                    status =
                        if (draft == null) "未能确认一笔 ${selected.code} 金额，请核对币种或换图"
                        else if (s.navigation.deliverCapture(route, draft, "截图识别")) "已识别，请核对草稿"
                        else "草稿已变更，请重新识别"
                } catch (e: CancellationException) {
                    throw e
                } catch (_: Exception) {
                    status = "未能识别文字，请重试或手动填写"
                } finally {
                    if (status == "正在本机识别…") status = "选择一张支付成功、收款或退款截图"
                }
            }
        }
    }
    val picker = rememberLauncherForActivityResult(ActivityResultContracts.GetContent(), ::analyze)
    fun paste() {
        val uri =
            runCatching {
                    ctx.getSystemService(ClipboardManager::class.java)
                        .primaryClip
                        ?.getItemAt(0)
                        ?.uri
                }
                .getOrNull()
        if (uri?.scheme == "content") analyze(uri) else s.say("剪贴板里没有可读取的图片")
    }
    if (inline) {
        LaunchedEffect(status, reading) {
            if (!reading && !status.startsWith("选择") && !status.startsWith("已识别")) s.say(status)
        }
        EntryTool("ScanText", if (reading) "识别中…" else "识别截图", Modifier.fillMaxWidth(), compact) {
            focus.clearFocus()
            if (!reading) picker.launch("image/*")
        }
        return
    }
    LaunchedEffect(Unit) {
        if (!launched) {
            launched = true
            if (route.key == "paste") paste() else picker.launch("image/*")
        }
    }
    SheetPage("截图记账") {
        Gap(16)
        CardBox {
            Column(
                Modifier.padding(22.dp).fillMaxWidth(),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                if (reading) BusyMark(Modifier.size(44.dp)) else Glyph("ScanText", 50, pal.tint)
                Gap(16)
                T(status, 17, pal.ink, Semi, align = TextAlign.Center, lines = 3)
                Gap()
                T(
                    "图片在本机处理，不会自动附到账单中。\n核对草稿后点「完成」才会保存。",
                    14,
                    pal.muted,
                    align = TextAlign.Center,
                    lines = 4,
                )
            }
        }
        Gap(17)
        CTA("选择截图", enabled = !reading) { picker.launch("image/*") }
        Gap()
        CTA("粘贴截图", secondary = true, enabled = !reading) { paste() }
        Gap()
        CTA("手动记账", secondary = true, enabled = !reading) {
            s.pop()
            if (s.stack.lastOrNull()?.name != "entry") s.entry()
        }
        if (raw.isNotBlank() && !s.book.hidden) {
            Gap()
            Section("识别文字")
            CardBox {
                T(raw.take(1500), 14, pal.muted, modifier = Modifier.padding(16.dp), lines = 45)
            }
        }
    }
}

@Composable
fun VoiceScreen() {
    val s = rz
    val route = LocalRoute.current
    val selected = route.item as? CaptureUnit ?: CaptureUnit(s.entryUnit)
    val ctx = LocalContext.current
    val available = remember { SpeechRecognizer.isRecognitionAvailable(ctx) }
    val offline = remember {
        Build.VERSION.SDK_INT >= 31 && SpeechRecognizer.isOnDeviceRecognitionAvailable(ctx)
    }
    var permitted by remember {
        mutableStateOf(
            ctx.checkSelfPermission(Manifest.permission.RECORD_AUDIO) ==
                PackageManager.PERMISSION_GRANTED
        )
    }
    var level by remember { mutableFloatStateOf(0f) }
    var hold by remember { mutableStateOf(VoiceHold.Idle) }
    var finalReady by remember { mutableStateOf(false) }
    val recording = hold.holding
    val waiting = hold == VoiceHold.Waiting
    var network by remember { mutableStateOf(false) }
    var spoken by rememberPage("spoken") { mutableStateOf("") }
    var serial by remember { mutableIntStateOf(0) }
    var recognizer by remember { mutableStateOf<SpeechRecognizer?>(null) }
    var status by remember {
        mutableStateOf(
            when {
                offline -> "本机中文识别 · 松开结束，滑出取消"
                available -> "可选用系统语音服务，或直接输入文字"
                else -> "此设备没有可用的语音服务，可以输入文字记账"
            }
        )
    }
    val request =
        rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { ok ->
            permitted = ok
            status = if (ok) "权限已开启，重新按住说话" else "没有麦克风权限，请改用文字输入或在系统设置中允许"
        }
    val scope = rememberCoroutineScope()
    fun cancel() {
        serial++
        hold = VoiceHold.Idle
        finalReady = false
        network = false
        recognizer?.cancel()
        recognizer?.destroy()
        recognizer = null
    }
    fun accept() {
        if (hold != VoiceHold.Idle || s.busy || !s.foreground || s.stack.lastOrNull() !== route)
            return
        val draft = voiceDraft(spoken, s.book, s.library, unit = selected)
        if (draft == null) {
            status = "请核对 ${selected.code} 金额。若有多个金额，用「实付」或「改成」指定一个，或点「修正文字」。"
            return
        }
        status = "已生成草稿，可以核对修改"
        if (!s.navigation.deliverCapture(route, draft, "语音识别")) status = "草稿已变更，请重新识别"
    }
    fun finish() {
        cancel()
        accept()
    }
    fun release() {
        if (!hold.holding) return
        hold = hold.release(finalReady)
        when (hold) {
            VoiceHold.Cancel -> {
                cancel()
                spoken = ""
                status = "已取消录音"
            }
            VoiceHold.Submit -> finish()
            VoiceHold.Waiting -> {
                status = "正在整理文字…"
                val token = serial
                recognizer?.stopListening()
                scope.launch {
                    delay(2000)
                    if (hold == VoiceHold.Waiting && token == serial) finish()
                }
            }
            else -> Unit
        }
    }
    fun press() {
        if (hold != VoiceHold.Idle || (!available && !offline) || s.stack.lastOrNull() !== route)
            return
        if (!permitted) {
            request.launch(Manifest.permission.RECORD_AUDIO)
            return
        }
        if (!offline && !network) {
            s.ask("使用系统语音服务？", "本机没有离线中文识别。系统语音服务可能通过网络处理本次语音，你也可以直接输入文字。", "允许一次") {
                network = true
                status = "已允许本次识别，请重新按住说话"
            }
            return
        }
        val token = ++serial
        spoken = ""
        hold = VoiceHold.Inside
        finalReady = false
        s.sounds.stop()
        status = "正在准备麦克风…"
        try {
            val listener =
                if (offline && Build.VERSION.SDK_INT >= 31)
                    SpeechRecognizer.createOnDeviceSpeechRecognizer(ctx)
                else SpeechRecognizer.createSpeechRecognizer(ctx)
            recognizer = listener
            listener.setRecognitionListener(
                object : RecognitionListener {
                    override fun onReadyForSpeech(params: Bundle?) {
                        if (token == serial) status = "请说话，松开结束"
                    }

                    override fun onBeginningOfSpeech() {}

                    override fun onRmsChanged(rmsdB: Float) {
                        if (token == serial) level = ((rmsdB + 3) / 15f).coerceIn(0f, 1f)
                    }

                    override fun onBufferReceived(buffer: ByteArray?) {}

                    override fun onEndOfSpeech() {
                        // End of speech is not a pointer release.
                    }

                    override fun onEvent(eventType: Int, params: Bundle?) {}

                    override fun onError(error: Int) {
                        if (serial != token) return
                        cancel()
                        status =
                            when (error) {
                                SpeechRecognizer.ERROR_INSUFFICIENT_PERMISSIONS -> "请检查麦克风权限或改用文字输入"
                                SpeechRecognizer.ERROR_LANGUAGE_UNAVAILABLE,
                                SpeechRecognizer.ERROR_LANGUAGE_NOT_SUPPORTED ->
                                    "系统未提供中文语音模型，请改用文字输入"
                                else -> "未能完成识别，按住重试或输入文字"
                            }
                    }

                    override fun onPartialResults(partial: Bundle?) {
                        if (token == serial && !finalReady)
                            partial
                                ?.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION)
                                ?.firstOrNull()
                                ?.let { spoken = it }
                    }

                    override fun onResults(results: Bundle?) {
                        if (token != serial) return
                        spoken =
                            results
                                ?.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION)
                                ?.firstOrNull() ?: spoken
                        finalReady = true
                        hold = hold.result()
                        if (hold == VoiceHold.Submit) finish() else status = "已识别，松开结束，滑出后松开取消"
                    }
                }
            )
            listener.startListening(
                Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH)
                    .putExtra(
                        RecognizerIntent.EXTRA_LANGUAGE_MODEL,
                        RecognizerIntent.LANGUAGE_MODEL_FREE_FORM,
                    )
                    .putExtra(RecognizerIntent.EXTRA_LANGUAGE, "zh-CN")
                    .putExtra(RecognizerIntent.EXTRA_PARTIAL_RESULTS, true)
                    .putExtra(RecognizerIntent.EXTRA_PREFER_OFFLINE, offline)
            )
            scope.launch {
                delay(30_000)
                if (token == serial && hold.holding && !finalReady) {
                    listener.stopListening()
                    status = "已达 30 秒，松开结束，滑出后松开取消"
                }
            }
        } catch (_: Exception) {
            cancel()
            status = "麦克风暂不可用，请改用输入文字"
        }
    }
    val pressNow by rememberUpdatedState(::press)
    val releaseNow by rememberUpdatedState(::release)
    val cancelNow by rememberUpdatedState(::cancel)
    DisposableEffect(Unit) { onDispose { cancelNow() } }
    LaunchedEffect(s.foreground, s.stack.lastOrNull()) {
        if ((!s.foreground || s.stack.lastOrNull() !== route) && hold != VoiceHold.Idle) {
            cancel()
            status = "已停止录音"
        }
    }
    SheetPage("语音记账") {
        Gap(20)
        CardBox {
            Row(Modifier.padding(15.dp), verticalAlignment = Alignment.CenterVertically) {
                Glyph("Mic", 21, pal.tint)
                Space()
                T("实时转写 · ${selected.code}", 16, pal.ink, Semi, Modifier.weight(1f))
                if (recording) {
                    val color = pal.tint
                    Canvas(Modifier.size(60.dp, 26.dp)) {
                        for (i in 0..9) {
                            val v = size.height * (.07f + level * ((i * 7) % 9 + 1) / 24f)
                            val x = size.width * (i + .5f) / 10
                            drawLine(
                                color,
                                Offset(x, center.y - v),
                                Offset(x, center.y + v),
                                3.dp.toPx(),
                                StrokeCap.Round,
                            )
                        }
                    }
                }
            }
            T(
                spoken.ifBlank { "试试说「微信买咖啡花了十三，备注给小李」" },
                19,
                if (spoken.isBlank()) pal.muted else pal.ink,
                Medium,
                Modifier.padding(18.dp).heightIn(min = 82.dp),
                lines = 6,
            )
        }
        Gap(12)
        T(
            if (hold == VoiceHold.Outside) "松手取消，滑回按钮继续" else status,
            14,
            pal.muted,
            modifier = Modifier.fillMaxWidth().padding(12.dp),
            align = TextAlign.Center,
            lines = 4,
        )
        if (offline || available)
            Box(
                Modifier.fillMaxWidth()
                    .height(64.dp)
                    .reserveReturn()
                    .clip(round(22))
                    .background(if (hold == VoiceHold.Outside) pal.red else pal.tint)
                    .pointerInput(Unit) {
                        awaitEachGesture {
                            val down = awaitFirstDown()
                            down.consume()
                            pressNow()
                            try {
                                while (true) {
                                    val point = awaitPointerEvent().changes.singleOrNull() ?: break
                                    if (point.id != down.id) break
                                    if (point.isConsumed) break
                                    val inside =
                                        point.position.x in 0f..size.width.toFloat() &&
                                            point.position.y in 0f..size.height.toFloat()
                                    hold = hold.move(inside)
                                    point.consume()
                                    if (!point.pressed) {
                                        releaseNow()
                                        break
                                    }
                                }
                            } finally {
                                if (hold.holding) cancelNow()
                            }
                        }
                    },
                contentAlignment = Alignment.Center,
            ) {
                T(
                    if (hold == VoiceHold.Outside) "松手取消"
                    else if (recording) "松开结束" else if (waiting) "识别中…" else "按住说话",
                    19,
                    pal.onTint,
                    Semi,
                )
            }
        Gap()
        CTA(if (spoken.isBlank()) "输入文字记账" else "修正文字", secondary = true) {
            cancel()
            s.prompt("输入一句话记账", spoken, "例如 咖啡十二点三八") {
                spoken = it
                accept()
            }
        }
        if (spoken.isNotEmpty() && !recording && !waiting) {
            Gap()
            CTA("核对草稿") { accept() }
        }
        Hint("每次最多 30 秒，不保存音频。草稿里可直接点备注修改，核对后点「完成」才会入账。")
    }
}
