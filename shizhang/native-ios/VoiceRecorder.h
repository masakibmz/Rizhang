#pragma once
#import "VoiceEntry.h"

// Microphone capture is bounded by a press, a foreground session and the
// lifetime of this sheet. No audio file is created. Permission prompts
// never start a recording automatically after the user's finger has lifted.
@interface RZVoiceRecorder:LedgerScreen {
    SFSpeechRecognizer *recognizer;
    SFSpeechAudioBufferRecognitionRequest *request;
    SFSpeechRecognitionTask *task;
    AVAudioEngine *engine;
    UIButton *hold;
    UILabel *transcript,*hint;
    NSString *spoken,*message;
    BOOL authorized,requested,holding,tapped,network,finishing,sessionOwned;
    BOOL outside,finalReady,delivering;
    NSInteger serial;
    long ledgerEpoch;
@public
    __weak UIViewController *destination;
    NSString *captureCode;
    NSDictionary *captureQuote;
}
- (void)cancelCapture;
@end
static __weak RZVoiceRecorder *activeVoice;
@implementation RZVoiceRecorder
- (void)status:(NSString *)value{message=value;hint.text=value;}
- (BOOL)canSwipeBack{return !holding&&[super canSwipeBack];}
- (void)showHoldState{
    if(!holding)return;
    NSString *title=outside?@"松开手指，取消录音":@"松开结束";
    [hold setTitle:title forState:0];hold.accessibilityLabel=title;
    hold.backgroundColor=outside?semantic(RZNegative):ORANGE;
    [self status:outside?title:finalReady?@"已完成转写 · 松开结束":
        network?@"本次使用联网识别 · 松开结束":@"本机识别中 · 松开结束"];
}
- (void)dragOutside{if(holding){outside=YES;[self showHoldState];}}
- (void)dragInside{if(holding){outside=NO;[self showHoldState];}}
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"语音记账";
    recognizer=[[SFSpeechRecognizer alloc]initWithLocale:[NSLocale localeWithLocaleIdentifier:@"zh-CN"]];
    ledgerEpoch=BookEpoch;
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(interruption:) name:AVAudioSessionInterruptionNotification object:nil];
    [self status:@"首次使用请允许语音识别与麦克风。也可以直接输入文字。"];
}
- (void)interruption:(NSNotification *)note{
    if(activeVoice==self&&N(note.userInfo[AVAudioSessionInterruptionTypeKey])!=AVAudioSessionInterruptionTypeEnded)
        [self cancelCapture];
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(requested||Demo||!recognizer)return;
    requested=YES;
    __weak RZVoiceRecorder *weak=self;
    [SFSpeechRecognizer requestAuthorization:^(NSInteger status){
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            RZVoiceRecorder *page=weak;
            if(!page||!page.view.window)return;
            if(status!=3){[page status:@"未获得语音识别权限。可在系统设置中允许，或改用文字输入。"];return;}
            [[AVAudioSession sharedInstance] requestRecordPermission:^(BOOL granted){
                [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                    RZVoiceRecorder *current=weak;
                    if(!current||!current.view.window)return;
                    current->authorized=granted;
                    [current status:!granted?@"未获得麦克风权限。可在系统设置中允许，或改用文字输入。":
                        current->recognizer.supportsOnDeviceRecognition?@"本机识别 · 松开结束，滑出后松开取消":
                        @"此设备暂不支持离线中文。按下后可选择联网识别或输入文字。"];
                }];
            }];
        }];
    }];
}
- (void)draw{
    double y=top+20,w=width-2*RZInset;
    UIView *panel=block(scroll,box(RZInset,y,w,180),PAPER,RZRadiusCard);
    glyph(panel,box(12,11,38,34),@"waveform",20,ORANGE);
    label(panel,box(54,10,w-69,36),F(@"实时转写 · %@",captureCode),RZTypeBody,RZSemibold,INK,0);
    transcript=label(panel,box(18,52,w-36,110),spoken.length?spoken:@"试试说「微信买咖啡花了十三，备注给小李」",19,RZMedium,spoken.length?INK:MUTED,0);
    transcript.numberOfLines=4;y+=192;
    hint=label(scroll,box(RZInset+4,y,w-8,62),message,14,RZRegular,MUTED,1);hint.numberOfLines=3;y+=74;
    hold=button(scroll,box(RZInset,y,w,64),holding?@"松开结束":@"按住说话",onAccent(),19,self,@selector(releaseVoice),0);
    hold.backgroundColor=ORANGE;roundView(hold,RZRadiusCard);
    [hold addTarget:self action:@selector(pressVoice) forControlEvents:1<<0];
    [hold addTarget:self action:@selector(dragOutside) forControlEvents:1<<5];
    [hold addTarget:self action:@selector(dragInside) forControlEvents:1<<4];
    [hold addTarget:self action:@selector(cancelCapture) forControlEvents:(1<<7)|(1<<8)];
    [self showHoldState];
    y+=76;
    button(scroll,box(RZInset,y,w,48),@"输入或修正文字",ORANGE,RZTypeBody,self,@selector(typeInstead),0);
    y+=58;
    UILabel *info=label(scroll,box(RZInset+4,y,w-8,55),@"每次最多 30 秒，不保存音频。草稿里可直接点备注修改，核对后点「完成」才会入账。",RZTypeCaption,RZRegular,MUTED,1);
    info.numberOfLines=3;[self finish:y+70];
}
- (void)stopAudio{
    @try{
        [engine stop];
        if(tapped)[engine.inputNode removeTapOnBus:0];
    }@catch(...){}
    tapped=NO;engine=nil;
    if(sessionOwned){
        AVAudioSession *session=[AVAudioSession sharedInstance];
        [session setActive:NO error:0];[session setCategory:AVAudioSessionCategoryAmbient error:0];
        sessionOwned=NO;
    }
    if(activeVoice==self){if(!holding&&!finishing)activeVoice=nil;cueRecording=NO;}
    [hold setTitle:@"按住说话" forState:0];
    hold.accessibilityLabel=@"按住说话";hold.backgroundColor=ORANGE;
}
- (void)cancelCapture{
    serial++;holding=NO;finishing=NO;network=NO;outside=NO;finalReady=NO;
    [self stopAudio];
    [task cancel];task=nil;
    if(request){[request endAudio];request=nil;}
    [self status:@"录音已停止。按住重试，或输入文字。"];
}
- (void)viewWillDisappear:(BOOL)animated{
    if(holding||finishing||task||sessionOwned)[self cancelCapture];
    [super viewWillDisappear:animated];
}
- (void)usePhrase:(NSString *)phrase{
    if(delivering||ledgerEpoch!=BookEpoch||!self.view.window||self.presentedViewController||!destination)return;
    spoken=captureTrim(phrase);transcript.text=spoken;transcript.textColor=INK;
    NSDictionary *draft=voiceDraftInUnit(spoken,stamp([NSDate date]),captureCode,captureQuote);
    if(!draft){
        [self status:F(@"请核对 %@ 金额。若有多个金额，用「实付」或「改成」指定一个，或点「输入或修正文字」。",captureCode)];return;
    }
    delivering=YES;
    UIViewController *page=destination;
    long epoch=ledgerEpoch;
    [self dismissViewControllerAnimated:easeOn() completion:^{
        if(epoch==BookEpoch)showCapturedEntry(page,draft,@"语音识别");
    }];
}
- (void)typeInstead{
    if(holding||finishing)[self cancelCapture];
    inputText(self,@"输入一句话记账",spoken?:@"",NO,^(NSString *phrase){
        [self performSelector:@selector(usePhrase:) withObject:phrase afterDelay:.32];
    });
}
- (void)finishText:(NSNumber *)token{
    if(N(token)!=serial||!finishing)return;
    NSString *phrase=spoken;
    [self cancelCapture];[self usePhrase:phrase];
}
- (void)releaseVoice{
    if(!holding)return;
    holding=NO;finishing=YES;
    [self stopAudio];
    if(finalReady){[self finishText:@(serial)];return;}
    if(!request){[self cancelCapture];return;}
    [request endAudio];request=nil;
    [self status:@"正在整理文字…"];
    [self performSelector:@selector(finishText:) withObject:@(serial) afterDelay:2.0];
}
- (void)limitVoice:(NSNumber *)token{
    if(N(token)!=serial||!holding)return;
    // Stop the microphone at 30s even if the finger is in the cancel area.
    // Releasing outside must never open a draft.
    if(outside){[self stopAudio];[self showHoldState];return;}
    [self releaseVoice];
}
- (void)beginListening:(NSInteger)token{
    if(token!=serial||!holding||!self.view.window||!cueForeground||ledgerEpoch!=BookEpoch){
        if(token==serial)[self cancelCapture];return;
    }
    AVAudioSession *session=[AVAudioSession sharedInstance];
    sessionOwned=YES;
    if(![session setCategory:AVAudioSessionCategoryRecord error:0]||![session setActive:YES error:0]){
        [self cancelCapture];[self status:@"麦克风暂时不可用。请结束通话后重试，或输入文字。"];return;
    }
    request=[SFSpeechAudioBufferRecognitionRequest new];
    request.requiresOnDeviceRecognition=!network;
    request.shouldReportPartialResults=YES;
    __weak RZVoiceRecorder *weak=self;
    task=[recognizer recognitionTaskWithRequest:request resultHandler:^(SFSpeechRecognitionResult *result,NSError *error){
        NSString *words=result.bestTranscription.formattedString;
        BOOL final=[result isFinal];
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            RZVoiceRecorder *page=weak;
            if(!page||token!=page->serial)return;
            if(words.length){
                page->spoken=words;page->transcript.text=words;page->transcript.textColor=INK;
            }
            if(error&&!final){
                [page cancelCapture];
                [page status:@"识别被中断。可检查系统语言和听写设置，或点下方修正文字。"];return;
            }
            if(final){
                // Recognition can end before touch-up. The finger still
                // decides whether to keep or discard the result.
                page->task=nil;page->request=nil;
                if(page->holding){
                    page->finalReady=YES;[page stopAudio];[page showHoldState];return;
                }
                [page finishText:@(token)];
            }
        }];
    }];
    engine=[AVAudioEngine new];BOOL started=NO;
    @try{
        AVAudioNode *input=engine.inputNode;
        AVAudioFormat *format=[input outputFormatForBus:0];
        if(task&&format.channelCount&&format.sampleRate>0){
            SFSpeechAudioBufferRecognitionRequest *live=request;
            [input installTapOnBus:0 bufferSize:1024 format:format block:^(AVAudioPCMBuffer *buffer,AVAudioTime *when){
                [live appendAudioPCMBuffer:buffer];
            }];
            tapped=YES;[engine prepare];started=[engine startAndReturnError:0];
        }
    }@catch(...){started=NO;}
    if(!started){[self cancelCapture];[self status:@"录音启动失败。请检查麦克风或改用文字输入。"];return;}
    [self showHoldState];
    [self performSelector:@selector(limitVoice:) withObject:@(token) afterDelay:30];
}
- (void)pressVoice{
    if(holding||finishing||self.presentedViewController)return;
    if(!authorized||(!recognizer.available&&!recognizer.supportsOnDeviceRecognition)||!cueQueue||!cueForeground){
        [self status:@"语音暂不可用。请检查语音识别与麦克风权限，或输入文字。"];return;
    }
    if(!recognizer.supportsOnDeviceRecognition&&!network){
        choose(self,@"未提供本机中文识别。联网识别会将本次语音发送给 Apple。",@[@"允许下一次联网识别",@"改用文字输入"],^(NSString *value){
            if([value hasPrefix:@"允许"]){self->network=YES;[self status:@"已同意下次联网识别，请重新按住说话。"];}
            else [self performSelector:@selector(typeInstead) withObject:nil afterDelay:.32];
        });
        return;
    }
    activeVoice=self;holding=YES;outside=NO;finalReady=NO;spoken=@"";transcript.text=@"请说话…";
    [self showHoldState];
    NSInteger token=++serial;
    // Drain the existing audio FIFO before taking over the shared session.
    cueRecording=YES;stopCues();
    dispatch_async(cueQueue,^{
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{[self beginListening:token];}];
    });
}
@end
static void openVoice(UIViewController *owner,NSString *unit,NSDictionary *quote){
    if(owner.presentedViewController)return;
    RZVoiceRecorder *recorder=[RZVoiceRecorder new];
    recorder->destination=owner;recorder->captureCode=unit;recorder->captureQuote=quote;
    showSheet(owner,recorder);
}
