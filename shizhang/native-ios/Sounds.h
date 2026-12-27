#pragma once
#if __has_include(<AVFAudio/AVFAudio.h>) && !defined(RZ_STANDALONE_ABI)
#import <AVFAudio/AVFAudio.h>
#import <dispatch/dispatch.h>
#elif !defined(GNUSTEP)
// Public iOS 16 signatures for the SDK-free Windows build.
typedef struct dispatch_queue_s *dispatch_queue_t;
typedef struct dispatch_queue_attr_s *dispatch_queue_attr_t;
typedef unsigned long long dispatch_time_t;
#define DISPATCH_TIME_NOW 0
#define DISPATCH_QUEUE_SERIAL ((dispatch_queue_attr_t)0)
#define QOS_CLASS_USER_INTERACTIVE 0x21
extern dispatch_queue_attr_t dispatch_queue_attr_make_with_qos_class(dispatch_queue_attr_t,unsigned,int);
extern dispatch_queue_t dispatch_queue_create(const char *,dispatch_queue_attr_t);
extern void dispatch_async(dispatch_queue_t,void (^)(void));
extern dispatch_time_t dispatch_time(dispatch_time_t,long long);
extern void dispatch_after(dispatch_time_t,dispatch_queue_t,void (^)(void));

@interface NSNotification:NSObject
@property(readonly) NSDictionary *userInfo;
@property(readonly) id object;
@end
extern NSString * const AVAudioSessionCategoryAmbient;
extern NSString * const AVAudioSessionCategoryRecord;
extern NSString * const AVAudioSessionRouteChangeNotification;
extern NSString * const AVAudioSessionInterruptionNotification;
extern NSString * const AVAudioSessionInterruptionTypeKey;
extern NSString * const AVAudioSessionInterruptionReasonKey;
extern NSString * const AVAudioSessionMediaServicesWereResetNotification;
extern NSString * const AVAudioEngineConfigurationChangeNotification;
enum { AVAudioSessionInterruptionTypeEnded=0,AVAudioSessionInterruptionReasonDefault=0 };
@interface AVAudioSessionPortDescription:NSObject
@property(readonly) NSString *portName;
@end
@interface AVAudioSessionRouteDescription:NSObject
@property(readonly) NSArray *outputs;
@end
@interface AVAudioSession:NSObject
- (void)requestRecordPermission:(void (^)(BOOL))done;
+ (instancetype)sharedInstance;
@property(readonly) float outputVolume;
@property(readonly) AVAudioSessionRouteDescription *currentRoute;
- (BOOL)setCategory:(NSString *)category error:(NSError **)error;
- (BOOL)setPreferredIOBufferDuration:(double)duration error:(NSError **)error;
- (BOOL)setActive:(BOOL)active error:(NSError **)error;
@end
@interface AVAudioFormat:NSObject
@property(readonly) double sampleRate;
@property(readonly) unsigned channelCount;
@end
@interface AVAudioPCMBuffer:NSObject
- (instancetype)initWithPCMFormat:(AVAudioFormat *)format frameCapacity:(unsigned)frames;
@property(readonly) AVAudioFormat *format;
@property(readonly) unsigned frameLength;
@end
@interface AVAudioFile:NSObject
- (instancetype)initForReading:(NSURL *)url error:(NSError **)error;
@property(readonly) long long length;
@property(readonly) AVAudioFormat *processingFormat;
- (BOOL)readIntoBuffer:(AVAudioPCMBuffer *)buffer error:(NSError **)error;
@end
typedef NSInteger AVAudioPlayerNodeCompletionCallbackType;
enum { AVAudioPlayerNodeCompletionDataRendered=1 };
@class AVAudioTime;
@interface AVAudioNode:NSObject
- (void)installTapOnBus:(NSUInteger)bus bufferSize:(unsigned)frames format:(AVAudioFormat *)format block:(void (^)(AVAudioPCMBuffer *,AVAudioTime *))block;
- (void)removeTapOnBus:(NSUInteger)bus;
- (AVAudioFormat *)outputFormatForBus:(NSUInteger)bus;
@end
@interface AVAudioPlayerNode:AVAudioNode
@property float volume;
@property(readonly,getter=isPlaying) BOOL playing;
- (void)play;
- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer completionCallbackType:(AVAudioPlayerNodeCompletionCallbackType)type
     completionHandler:(void (^)(AVAudioPlayerNodeCompletionCallbackType))callback;
@end
@interface AVAudioEngine:NSObject
@property(readonly,getter=isRunning) BOOL running;
@property(readonly) AVAudioNode *mainMixerNode,*outputNode,*inputNode;
- (void)attachNode:(AVAudioNode *)node;
- (void)connect:(AVAudioNode *)from to:(AVAudioNode *)to format:(AVAudioFormat *)format;
- (void)prepare;
- (BOOL)startAndReturnError:(NSError **)error;
- (void)pause;
- (void)stop;
@end
#endif

typedef enum { RZRecorded, RZStashed, RZCardLanded, RZRemoved, RZCueCount } RZCue;
typedef enum { RZPlayed, RZVolumeZero, RZSessionFailed, RZFileFailed, RZPlayFailed, RZBusy } RZPlayResult;
typedef void (^RZPreviewResult)(RZPlayResult);
static NSString *cueTitle(RZCue which){
    return (@[@"记账成功",@"存钱成功",@"卡片落位",@"移出账户"])[which];
}
static NSString *cueFile(RZCue which){
    return (@[@"rz-01-record",@"rz-02-save",@"rz-03-card",@"rz-04-remove"])[which];
}
static NSInteger soundPercent(void){
    id volume=Book[@"effectVolume"];
    if(![volume isKindOfClass:[NSNumber class]])return 85;
    NSInteger n=N(volume);
    return n<0?0:n>100?100:n;
}
static BOOL saveSoundPercent(NSInteger value){
    return value>=0&&value<=100&&(value==soundPercent()||commit(@{@"effectVolume":@(value)}));
}
static BOOL effectsEnabled(void){
    // New and older books without a saved choice stay silent until enabled.
    return [Book[@"muteEffects"] isEqual:@NO];
}
static BOOL cueForeground,cueInterrupted,cueRecording;
static BOOL automaticSounds(void){
    return cueForeground&&!cueInterrupted&&!Demo&&effectsEnabled()&&soundPercent()>0;
}
static NSString *soundRoute(void){
    AVAudioSession *session=[AVAudioSession sharedInstance];
    AVAudioSessionPortDescription *output=session.currentRoute.outputs.firstObject;
    long volume=(long)(session.outputVolume*100+.5);
    NSString *port=output.portName;
    return F(@"%@  ·  媒体音量 %ld%%",port.length?port:@"系统输出",volume);
}
static NSString *cueMessage(RZPlayResult result,RZCue which){
    switch(result){
        case RZVolumeZero:return @"音效音量为 0，请向右拖动滑杆。";
        case RZSessionFailed:return @"无法启用音频会话，请稍后重试。";
        case RZFileFailed:return F(@"「%@」音效文件缺失或无法读取。",cueTitle(which));
        case RZPlayFailed:return F(@"「%@」播放失败，请检查输出设备。",cueTitle(which));
        case RZBusy:return @"正在播放，请稍后试听。";
        case RZPlayed:
            if([AVAudioSession sharedInstance].outputVolume<=0)return @"媒体音量为 0，请用手机音量键调高。";
            return F(@"已请求播放「%@」，遵循手机静音模式。",cueTitle(which));
    }
}

// Preferences, foreground and interruption state live on the main thread.
// Only this serial FIFO touches the engine, its voices and the PCM cache.
static dispatch_queue_t cueQueue;
static AVAudioPCMBuffer *buffers[RZCueCount];
enum { RZVoiceCount=4 };
static AVAudioEngine *cueEngine;
static AVAudioPlayerNode *voices[RZVoiceCount];
static unsigned voiceToken[RZVoiceCount],renderToken,nextVoice;
static BOOL sessionActive,enginePaused;
static unsigned cueTicket;
static unsigned nextCueTicket(void){
    unsigned ticket=__atomic_load_n(&cueTicket,__ATOMIC_RELAXED)+1;
    __atomic_store_n(&cueTicket,ticket,__ATOMIC_RELEASE);
    return ticket;
}
static BOOL latestCue(unsigned ticket){
    return ticket==__atomic_load_n(&cueTicket,__ATOMIC_ACQUIRE);
}
static float cueGain(NSInteger volume){
    float t=(float)volume/100.f;
    return t*t;
}

// Load on scene activation, even for opt-out books that may preview later.
// Reading the four small WAVs does not activate a session. Their immutable
// samples survive a route change, suspension and media server restart.
static void loadCueBuffers(void){
    for(int i=0;i<RZCueCount;i++){
        if(buffers[i])continue;
        NSURL *url=[[NSBundle mainBundle] URLForResource:cueFile(i) withExtension:@"wav" subdirectory:nil];
        if(!url)continue;
        AVAudioFile *file=[[AVAudioFile alloc] initForReading:url error:0];
        long long frames=file.length;
        AVAudioFormat *format=file.processingFormat;
        if(frames<=0||frames>48000||format.channelCount!=1||format.sampleRate!=48000)continue;
        AVAudioPCMBuffer *pcm=[[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:(unsigned)frames];
        if(pcm&&[file readIntoBuffer:pcm error:0]&&pcm.frameLength==frames)buffers[i]=pcm;
    }
}
static BOOL startCueSession(void){
    AVAudioSession *session=[AVAudioSession sharedInstance];
    if(![session setCategory:AVAudioSessionCategoryAmbient error:0])return NO;
    // Hint only. The mixer converts our mono 48 kHz stream to the actual route.
    [session setPreferredIOBufferDuration:128.0/48000 error:0];
    sessionActive=[session setActive:YES error:0];
    return sessionActive;
}
static void discardCueEngine(void){
    [cueEngine stop];
    for(int i=0;i<RZVoiceCount;i++){voices[i]=nil;voiceToken[i]=0;}
    cueEngine=nil;enginePaused=NO;nextVoice=0;
    if(sessionActive)[[AVAudioSession sharedInstance] setActive:NO error:0];
    sessionActive=NO;
}

// A single timer follows the most recent touch or actual start. Pausing
// retains the prepared graph. Backgrounding or disabling tears it down.
static double cueDeadline;
static void checkCueIdle(void){
    double left=cueDeadline-CACurrentMediaTime();
    if(left>0){
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(long long)(left*1e9)),cueQueue,^{checkCueIdle();});
        return;
    }
    cueDeadline=0;
    if(cueEngine.running){[cueEngine pause];enginePaused=YES;}
}
static void keepCuesWarm(void){
    BOOL schedule=!cueDeadline;
    cueDeadline=CACurrentMediaTime()+4;
    if(schedule)checkCueIdle();
}
static BOOL startCueEngine(AVAudioFormat *format){
    if(!cueEngine){
        cueEngine=[AVAudioEngine new];
        AVAudioFormat *output=[cueEngine.outputNode outputFormatForBus:0];
        if(!output.channelCount||output.sampleRate<=0)return NO;
        for(int i=0;i<RZVoiceCount;i++){
            AVAudioPlayerNode *node=[AVAudioPlayerNode new];
            voices[i]=node;
            [cueEngine attachNode:node];
            [cueEngine connect:node to:cueEngine.mainMixerNode format:format];
        }
        [cueEngine prepare];
    }
    if(![cueEngine startAndReturnError:0]||!cueEngine.running)return NO;
    enginePaused=NO;
    // Start empty timelines now. Each subsequent tap just schedules PCM.
    for(int i=0;i<RZVoiceCount;i++){
        if(!voices[i].playing)[voices[i] play];
        if(!voices[i].playing)return NO;
    }
    return YES;
}
static RZPlayResult scheduleCue(AVAudioPCMBuffer *buffer,float gain,unsigned ticket){
    for(int n=0;n<RZVoiceCount;n++){
        unsigned slot=(nextVoice+n)%RZVoiceCount;
        if(voiceToken[slot])continue;
        AVAudioPlayerNode *node=voices[slot];
        if(!node.playing)return RZPlayFailed;
        node.volume=gain;
        if(!latestCue(ticket))return RZPlayFailed;
        // A retry has the same UI ticket but a new playback lifetime.
        if(!++renderToken)renderToken=1;
        unsigned token=renderToken;
        voiceToken[slot]=token;
        nextVoice=(slot+1)%RZVoiceCount;
        [node scheduleBuffer:buffer completionCallbackType:AVAudioPlayerNodeCompletionDataRendered
           completionHandler:^(AVAudioPlayerNodeCompletionCallbackType type){
            // A completion from a retired graph must never free a new voice.
            dispatch_async(cueQueue,^{
                if(voiceToken[slot]==token)voiceToken[slot]=0;
            });
        }];
        return RZPlayed;
    }
    // Don't cut an audible tail or queue a late sound on top of a newer one.
    return RZBusy;
}
static RZPlayResult runCue(AVAudioPCMBuffer *pcm,NSInteger volume,unsigned ticket,BOOL warmOnly){
    if(volume<=0)return RZVolumeZero;
    if(!pcm)return RZFileFailed;
    for(int attempt=0;attempt<2&&latestCue(ticket);attempt++){
        if(!sessionActive&&!startCueSession())return RZSessionFailed;
        @try{
            // A stopped (not paused) graph points to a lost hardware route.
            BOOL ready=cueEngine.running;
            if(!ready&&(!cueEngine||enginePaused))ready=startCueEngine(pcm.format);
            if(ready){
                RZPlayResult result=warmOnly?RZPlayed:scheduleCue(pcm,cueGain(volume),ticket);
                keepCuesWarm();
                if(result!=RZPlayFailed||!latestCue(ticket))return result;
            }
        }@catch(...){
            // On iOS 16 a route may vanish between isRunning and the void
            // play/schedule calls. AVFAudio can raise instead of returning NO.
        }
        discardCueEngine();
    }
    return RZPlayFailed;
}
static void prepareCuePlayback(BOOL preview){
    if(!cueForeground||cueRecording||Demo||cueInterrupted||(!preview&&!effectsEnabled()))return;
    NSInteger volume=soundPercent();
    if(!volume)return;
    unsigned ticket=__atomic_load_n(&cueTicket,__ATOMIC_ACQUIRE);
    dispatch_async(cueQueue,^{
        for(int i=0;i<RZCueCount;i++)if(buffers[i]){
            runCue(buffers[i],volume,ticket,YES);return;
        }
    });
}
static void prepareCues(void){prepareCuePlayback(NO);}
static void preparePreviewCues(void){prepareCuePlayback(YES);}
static void stopCues(void){
    nextCueTicket();
    if(cueQueue)dispatch_async(cueQueue,^{discardCueEngine();});
}

@interface RZCueMonitor:NSObject
+ (void)observe;
@end
@implementation RZCueMonitor
+ (void)observe{
    NSNotificationCenter *center=[NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(interruption:) name:AVAudioSessionInterruptionNotification object:nil];
    [center addObserver:self selector:@selector(mediaReset:) name:AVAudioSessionMediaServicesWereResetNotification object:nil];
    [center addObserver:self selector:@selector(routeChanged:) name:AVAudioEngineConfigurationChangeNotification object:nil];
}
// These two AVAudioSession notifications are delivered on the main thread.
+ (void)interruption:(NSNotification *)note{
    NSNumber *type=note.userInfo[AVAudioSessionInterruptionTypeKey];
    if(type&&N(type)==AVAudioSessionInterruptionTypeEnded){cueInterrupted=NO;return;}
    // Only interruptions by a competing session (call, Siri) block new
    // sounds. Suspension or a disconnected route may have no end event.
    cueInterrupted=N(note.userInfo[AVAudioSessionInterruptionReasonKey])==AVAudioSessionInterruptionReasonDefault;
    stopCues();
}
+ (void)mediaReset:(NSNotification *)note{
    cueInterrupted=NO;
    stopCues(); // never replay a pre-reset request
}
+ (void)routeChanged:(NSNotification *)note{
    // AVFAudio posts on an internal queue. Do not tear down synchronously.
    id changed=note.object;
    dispatch_async(cueQueue,^{
        if(changed==cueEngine&&!cueEngine.running)discardCueEngine();
    });
}
@end
static void setCueForeground(BOOL active){
    cueForeground=active;
    if(!active||Demo){stopCues();return;}
    cueInterrupted=NO; // the OS may omit the ended event during suspension
    if(!cueQueue){
        cueQueue=dispatch_queue_create("rizhang.cues",
            dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INTERACTIVE,0));
        [RZCueMonitor observe];
    }
    dispatch_async(cueQueue,^{loadCueBuffers();});
    prepareCues();
}
static void requestCue(RZCue which,RZPreviewResult preview){
    if(!cueForeground||cueRecording||Demo||(unsigned)which>=RZCueCount||(!preview&&!automaticSounds()))return;
    NSInteger volume=soundPercent();
    BOOL interrupted=cueInterrupted;
    unsigned ticket=nextCueTicket();
    dispatch_async(cueQueue,^{
        if(!latestCue(ticket))return;
        RZPlayResult status=interrupted?RZSessionFailed:runCue(buffers[which],volume,ticket,NO);
        if(preview)[[NSOperationQueue mainQueue] addOperationWithBlock:^{
            if(latestCue(ticket))preview(status);
        }];
    });
}
static void soundCue(RZCue which){requestCue(which,nil);}
