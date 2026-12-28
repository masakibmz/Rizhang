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
    val scope = rememberCoroutineScope()
    var launched by rememberPage("requested") { mutableStateOf(false) }
    var status by rememberPage("status") { mutableStateOf("选择一张支付成功、收款或退款截图") }
    var reading by remember { mutableStateOf(false) }
    var serial by remember { mutableIntStateOf(0) }
    var raw by rememberPage("raw") { mutableStateOf("") }
    val route = LocalRoute.current
    val selected = capture ?: route.item as? CaptureUnit ?: CaptureUnit(s.entryUnit)
    fun analyze(uri: Uri) {
        if (reading) return
        val token = ++serial
        reading = true
        raw = ""
        status = "正在本机识别…"
        scope.launch {
            val bmp =
                runCatching { withContext(Dispatchers.IO) { loadPicture(ctx, uri, 3100) } }
                    .getOrNull()
            if (bmp == null) {
                reading = false
                status = "无法读取图片，请换一张清晰截图"
                return@launch
            }
            val reader =
                runCatching {
                        TextRecognition.getClient(ChineseTextRecognizerOptions.Builder().build())
                    }
                    .getOrNull()
            if (reader == null) {
                reading = false
                status = "识别服务不可用，请手动记账"
                bmp.recycle()
                return@launch
            }
            reader.process(InputImage.fromBitmap(bmp, 0)).addOnCompleteListener { task ->
                reader.close()
                bmp.recycle()
                if (serial != token || route.closing || s.stack.lastOrNull() !== route)
                    return@addOnCompleteListener
                reading = false
                if (!task.isSuccessful) {
                    status = "未能识别文字，请重试或手动填写"
                    return@addOnCompleteListener
                }
                val rows =
                    task.result.textBlocks
                        .flatMap { it.lines }
                        .sortedWith(
                            compareBy<com.google.mlkit.vision.text.Text.Line> {
                                    (it.boundingBox?.centerY() ?: 0) / 22
                                }
                                .thenBy { it.boundingBox?.left ?: 0 }
                        )
                raw = rows.joinToString("\n") { it.text }
                val draft = ocrDraft(raw, s.book, s.library, unit = selected)
                if (draft == null) status = "未能确认一笔 ${selected.code} 金额，请核对币种或换图"
                else {
                    status = "已识别，请核对草稿"
                    if (inline) s.entry(Draft(draft, source = "截图识别"))
                    else s.completeSheet(route) { s.entry(Draft(draft, source = "截图识别")) }
                }
            }
        }
    }
    val picker =
        rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri ->
            uri?.let(::analyze)
        }
    DisposableEffect(Unit) { onDispose { serial++ } }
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
    val selected = LocalRoute.current.item as? CaptureUnit ?: CaptureUnit(s.entryUnit)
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
    var recording by remember { mutableStateOf(false) }
    var waiting by remember { mutableStateOf(false) }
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
        recording = false
        waiting = false
        network = false
        recognizer?.cancel()
        recognizer?.destroy()
        recognizer = null
    }
    fun accept() {
        val draft = voiceDraft(spoken, s.book, s.library, unit = selected)
        if (draft == null) {
            status = "请核对 ${selected.code} 金额。若有多个金额，用「实付」或「改成」指定一个，或点「修正文字」。"
            return
        }
        status = "已生成草稿，可以核对修改"
        s.entry(Draft(draft, source = "语音记账"))
    }
    fun release() {
        if (!recording) return
        recording = false
        waiting = true
        status = "正在整理文字…"
        recognizer?.stopListening()
        val token = serial
        scope.launch {
            delay(3200)
            if (waiting && token == serial) {
                cancel()
                accept()
            }
        }
    }
    fun press() {
        if (recording || waiting || (!available && !offline)) return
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
        recording = true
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
                        if (token == serial && recording) release()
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
                        if (token == serial)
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
                        cancel()
                        accept()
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
                if (token == serial) release()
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
    LaunchedEffect(s.foreground) {
        if (!s.foreground && (waiting || recording)) {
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
            status,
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
                    .clip(round(22))
                    .background(if (recording) pal.red else pal.tint)
                    .pointerInput(Unit) {
                        awaitEachGesture {
                            val down = awaitFirstDown()
                            down.consume()
                            pressNow()
                            var cancelled = false
                            do {
                                val point =
                                    awaitPointerEvent().changes.firstOrNull { it.id == down.id }
                                        ?: break
                                if (
                                    point.position.x !in 0f..size.width.toFloat() ||
                                        point.position.y !in 0f..size.height.toFloat()
                                ) {
                                    cancelled = true
                                    break
                                }
                                point.consume()
                            } while (point.pressed)
                            if (cancelled) {
                                cancelNow()
                                status = "已取消录音"
                            } else releaseNow()
                        }
                    },
                contentAlignment = Alignment.Center,
            ) {
                T(if (recording) "松开结束" else if (waiting) "识别中…" else "按住说话", 19, pal.onTint, Semi)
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
