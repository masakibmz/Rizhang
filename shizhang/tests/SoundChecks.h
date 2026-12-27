#pragma once
// Run the production queue, graph, ticket and haptic code with deterministic
// time, buffer completions and hardware failures. No device or ledger needed.
typedef void (^RZTestTask)(void);
@interface RZTestQueue:NSObject {
    RZTestTask tasks[128];
}
@property NSUInteger count;
@end
@implementation RZTestQueue
+ (instancetype)mainQueue{
    static RZTestQueue *ui;
    if(!ui)ui=[RZTestQueue new];
    return ui;
}
- (void)addOperationWithBlock:(RZTestTask)task{
    if(_count>=128)abort();
    tasks[_count++]=task;
}
- (void)drain{
    for(int i=0;i<_count;i++){tasks[i]();tasks[i]=nil;}
    _count=0;
}
@end
static double audioTime=1,timerAt;
static RZTestTask idleTask;
static double CACurrentMediaTime(void){return audioTime;}
static int testCueAttr(void *attr,int qos,int relative){
    if(attr||qos!=33||relative)abort();
    return qos;
}
static RZTestQueue *testCueQueue(const char *label,int qos){
    if(qos!=33)abort();
    return [RZTestQueue new];
}
static void testCueAsync(RZTestQueue *queue,RZTestTask block){[queue addOperationWithBlock:block];}
static double testCueTime(int base,long long delay){return audioTime+delay/1e9;}
static void testCueAfter(double when,RZTestQueue *queue,RZTestTask block){
    if(idleTask)abort();
    timerAt=when;idleTask=block;
}

static NSString *const AVAudioSessionCategoryAmbient=@"Ambient";
static NSString *const AVAudioSessionInterruptionNotification=@"interrupt";
static NSString *const AVAudioSessionInterruptionTypeKey=@"type";
static NSString *const AVAudioSessionInterruptionReasonKey=@"reason";
static NSString *const AVAudioSessionMediaServicesWereResetNotification=@"reset";
static NSString *const AVAudioEngineConfigurationChangeNotification=@"config";
enum { AVAudioSessionInterruptionTypeEnded=0,AVAudioSessionInterruptionReasonDefault=0 };
@interface AVAudioSession:NSObject
@property BOOL active,fail,failCategory;
@property int activations,deactivations,categories,hints;
@property float outputVolume;
@property double preferred;
@property(copy) NSString *category,*portName;
@end
@implementation AVAudioSession
+ (instancetype)sharedInstance{
    static AVAudioSession *session;
    if(!session)session=[AVAudioSession new];
    return session;
}
- (instancetype)currentRoute{return self;}
- (NSArray *)outputs{return self.portName?@[self]:@[];}
- (BOOL)setCategory:(NSString *)category error:(NSError **)error{
    self.categories++;self.category=category;return !self.failCategory;
}
- (BOOL)setPreferredIOBufferDuration:(double)duration error:(NSError **)error{
    self.hints++;self.preferred=duration;return NO; // the route may decline a hint
}
- (BOOL)setActive:(BOOL)value error:(NSError **)error{
    if(value)self.activations++;else self.deactivations++;
    self.active=value&&!self.fail;return !self.fail;
}
@end

static int lookups,opens,decodes,starts,prepares,pauses,stops,schedules,attachments,nodeStarts;
static int startFailures,nodeFailures,scheduleFailures;
static BOOL missingSound,invalidSound,badFormat,shortRead,noOutput;
@interface RZTestBundle:NSObject @end
@implementation RZTestBundle
+ (instancetype)mainBundle{return [self new];}
- (NSURL *)URLForResource:(NSString *)name withExtension:(NSString *)ext subdirectory:(NSString *)sub{
    lookups++;
    return missingSound?nil:[NSURL fileURLWithPath:F(@"/%@.%@",name,ext)];
}
@end
@interface AVAudioFormat:NSObject
@property double sampleRate;
@property unsigned channelCount;
@end
@implementation AVAudioFormat @end
@interface AVAudioPCMBuffer:NSObject
@property(strong) AVAudioFormat *format;
@property unsigned frameLength;
@property(copy) NSString *name;
@end
@implementation AVAudioPCMBuffer
- (instancetype)initWithPCMFormat:(AVAudioFormat *)format frameCapacity:(unsigned)capacity{
    if((self=[super init])){_format=format;_frameLength=capacity;}
    return self;
}
@end
@interface AVAudioFile:NSObject
@property long long length;
@property(strong) AVAudioFormat *processingFormat;
@property(copy) NSString *name;
@end
@implementation AVAudioFile
- (instancetype)initForReading:(NSURL *)url error:(NSError **)error{
    opens++;
    if(invalidSound)return nil;
    if((self=[super init])){
        _name=url.lastPathComponent;_length=4800;
        _processingFormat=[AVAudioFormat new];_processingFormat.channelCount=1;
        _processingFormat.sampleRate=badFormat?44100:48000;
    }
    return self;
}
- (BOOL)readIntoBuffer:(AVAudioPCMBuffer *)buffer error:(NSError **)error{
    decodes++;buffer.name=self.name;
    if(shortRead)buffer.frameLength--;
    return YES;
}
@end

typedef NSInteger AVAudioPlayerNodeCompletionCallbackType;
enum { AVAudioPlayerNodeCompletionDataRendered=1 };
typedef void (^RZTestRendered)(AVAudioPlayerNodeCompletionCallbackType);
@interface AVAudioPlayerNode:NSObject
@property float volume;
@property BOOL playing;
@property(copy) RZTestRendered completion;
@property(strong) AVAudioPCMBuffer *buffer;
@end
static AVAudioPlayerNode *lastVoice;
@implementation AVAudioPlayerNode
- (void)play{
    nodeStarts++;
    if(nodeFailures){nodeFailures--;return;}
    self.playing=YES;
}
- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer completionCallbackType:(NSInteger)type
    completionHandler:(RZTestRendered)callback{
    if(!self.playing||self.completion||!buffer||type!=AVAudioPlayerNodeCompletionDataRendered)abort();
    if(scheduleFailures){scheduleFailures--;[NSException raise:@"Route" format:@"Lost output"];}
    schedules++;self.completion=callback;self.buffer=buffer;lastVoice=self;
}
- (void)finish{
    if(!self.completion)return;
    self.completion(AVAudioPlayerNodeCompletionDataRendered);
    self.completion=nil;
}
@end
@interface AVAudioEngine:NSObject
@property BOOL running;
@end
@implementation AVAudioEngine
- (instancetype)outputNode{return self;}
- (instancetype)mainMixerNode{return self;}
- (AVAudioFormat *)outputFormatForBus:(NSUInteger)bus{
    AVAudioFormat *format=[AVAudioFormat new];
    if(!noOutput){format.sampleRate=44100;format.channelCount=2;}
    return format;
}
- (void)attachNode:(AVAudioPlayerNode *)node{attachments++;}
- (void)connect:(AVAudioPlayerNode *)node to:(id)mixer format:(AVAudioFormat *)format{
    if(!node||!mixer||format.channelCount!=1||format.sampleRate!=48000)abort();
}
- (void)prepare{prepares++;}
- (BOOL)startAndReturnError:(NSError **)error{
    starts++;
    if(![AVAudioSession sharedInstance].active)abort();
    if(startFailures){startFailures--;return NO;}
    self.running=YES;return YES;
}
- (void)pause{pauses++;self.running=NO;}
- (void)stop{stops++;self.running=NO;}
@end

// Keep the actual test book in Demo mode throughout, including when testing
// automatic playback. Only the sound code sees this independent demo flag.
static BOOL audioDemo;
#define Demo audioDemo
#define AVAudioSessionPortDescription AVAudioSession
#define NSBundle RZTestBundle
#define NSOperationQueue RZTestQueue
#define dispatch_queue_t RZTestQueue *
#define dispatch_queue_create testCueQueue
#define dispatch_queue_attr_make_with_qos_class testCueAttr
#define dispatch_async testCueAsync
#define dispatch_time testCueTime
#define dispatch_after testCueAfter
#define QOS_CLASS_USER_INTERACTIVE 33
#import "../native-ios/Sounds.h"
#undef QOS_CLASS_USER_INTERACTIVE
#undef dispatch_after
#undef dispatch_time
#undef dispatch_async
#undef dispatch_queue_attr_make_with_qos_class
#undef dispatch_queue_create
#undef dispatch_queue_t
#undef NSOperationQueue
#undef NSBundle
#undef AVAudioSessionPortDescription
// Observe enqueue order as well as pulse counts, without UIKit.
static int pulses,preparedPulses,selections,pendingAtPulse;
@interface RZTestHaptic:NSObject
@property NSInteger style;
@end
@implementation RZTestHaptic
- (instancetype)initWithStyle:(NSInteger)style{
    if((self=[super init]))_style=style;
    return self;
}
- (void)prepare{if(self.style==1)preparedPulses++;}
- (void)impactOccurred{pulses++;pendingAtPulse=cueQueue.count;}
- (void)selectionChanged{selections++;pendingAtPulse=cueQueue.count;}
- (void)notificationOccurred:(NSInteger)event{}
@end
#define UIImpactFeedbackGenerator RZTestHaptic
#define UISelectionFeedbackGenerator RZTestHaptic
#define UINotificationFeedbackGenerator RZTestHaptic
#import "../native-ios/HapticsManager.h"
#undef UINotificationFeedbackGenerator
#undef UISelectionFeedbackGenerator
#undef UIImpactFeedbackGenerator
#undef Demo

static void drainSounds(void){[cueQueue drain];[[RZTestQueue mainQueue] drain];}
static void finishSounds(void){
    for(int i=0;i<RZVoiceCount;i++)[voices[i] finish];
    drainSounds();
}
static void advanceSoundTime(double delta){
    audioTime+=delta;
    if(idleTask&&audioTime>=timerAt){
        RZTestTask fire=idleTask;idleTask=nil;
        testCueAsync(cueQueue,fire);
    }
    drainSounds();
}
static void audioEvent(NSString *name,id object,NSDictionary *info){
    [[NSNotificationCenter defaultCenter] postNotificationName:name object:object userInfo:info];
}
static int checkEffects(void){
    TEST(Demo);Book=blankBook();
    TEST(soundPercent()==85&&!effectsEnabled()&&!automaticSounds());
    AVAudioSession *session=[AVAudioSession sharedInstance];
    NSDictionary *untouched=Book;
    setCueForeground(YES);
    for(int i=0;i<RZCueCount;i++)soundCue(i);
    drainSounds();
    TEST(!automaticSounds()&&!starts&&!session.active&&Book==untouched);
    setCueForeground(NO);drainSounds();
    TEST(!saveSoundPercent(-1)&&!saveSoundPercent(101)&&!N(Book[@"revision"]));
    TEST(commit(@{@"muteEffects":@"0"})&&!effectsEnabled());
    Book=blankBook();
    TEST(commit(@{@"effectVolume":@"bad"})&&soundPercent()==85);
    TEST(commit(@{@"effectVolume":@(-20)})&&soundPercent()==0);
    TEST(commit(@{@"effectVolume":@200})&&soundPercent()==100);
    TEST(commit(@{@"muteKeys":@YES,@"muteSaveFeedback":@NO}));
    long revision=N(Book[@"revision"]);
    TEST(saveSoundPercent(37)&&saveSoundPercent(37)&&N(Book[@"revision"])==revision+1);
    ReadError=@"模拟只读";
    TEST(!saveSoundPercent(24)&&soundPercent()==37);
    ReadError=nil;
    NSData *bytes=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    Book=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0];
    TEST(validBook(Book)&&!effectsEnabled()&&soundPercent()==37&&N(Book[@"muteKeys"])&&saveFeedbackEnabled());
    NSDictionary *prior=Book;
    TEST(!Book[@"muteEffects"]);
    session.portName=@"测试耳机";session.outputVolume=.62f;
    TEST([soundRoute() containsString:@"测试耳机"]&&[soundRoute() containsString:@"62%"]);
    __block RZPlayResult status=RZPlayFailed;
    __block int callbacks=0;
    RZPreviewResult preview=^(RZPlayResult result){callbacks++;status=result;};
    setCueForeground(YES);soundCue(RZRecorded);drainSounds();
    TEST(!automaticSounds()&&!starts&&!session.active);
    TEST(lookups==4&&opens==4&&decodes==4&&session.activations==0);
    TEST(!cueGain(0)&&cueGain(100)==1&&cueGain(50)==.25f);
    for(int i=1;i<100;i++)TEST(cueGain(i)>cueGain(i-1)&&cueGain(i)<i/100.f);

    // A muted settings page may prime the engine but never starts a cue.
    preparePreviewCues();drainSounds();
    TEST(cueEngine.running&&!schedules&&session.active&&!automaticSounds());
    TEST(session.activations==1&&session.categories==1&&session.hints==1);
    TEST(EQ(session.category,AVAudioSessionCategoryAmbient)&&session.preferred==128./48000);
    TEST(starts==1&&prepares==1&&attachments==RZVoiceCount&&nodeStarts==RZVoiceCount);
    NSArray *files=@[@"rz-01-record.wav",@"rz-02-save.wav",@"rz-03-card.wav",@"rz-04-remove.wav"];
    for(int i=0;i<RZCueCount;i++){
        requestCue(i,preview);drainSounds();
        TEST(status==RZPlayed&&callbacks==i+1&&schedules==i+1);
        TEST(lastVoice.buffer==buffers[i]&&EQ(lastVoice.buffer.name,files[i]));
        TEST(lastVoice.volume==.37f*.37f);
        TEST(Book==prior&&!ROWS.count&&!effectsEnabled()&&session.outputVolume==.62f);
        finishSounds();
    }
    TEST(!stops&&session.activations==1&&opens==4&&decodes==4);
    TEST(commit(@{@"muteEffects":@NO}));
    bytes=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    Book=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0];
    TEST(effectsEnabled()&&soundPercent()==37);
    prepareCues();drainSounds();
    TEST(automaticSounds()&&cueEngine.running);
    for(int i=0;i<RZCueCount;i++){
        soundCue(i);drainSounds();
        TEST(lastVoice.buffer==buffers[i]&&lastVoice.volume==.37f*.37f&&EQ(lastVoice.buffer.name,files[i]));
        finishSounds();
    }
    // All voices can overlap. A rendered completion, not stop or a seek,
    // makes a slot immediately reusable, even out of order.
    int plays=schedules;
    for(int i=0;i<RZVoiceCount;i++){
        soundCue(RZCardLanded);drainSounds();
        TEST(voices[i]==lastVoice&&lastVoice.buffer==buffers[RZCardLanded]);
    }
    requestCue(RZCardLanded,preview);drainSounds();
    TEST(status==RZBusy&&schedules==plays+RZVoiceCount&&!stops);
    [voices[2] finish];soundCue(RZCardLanded);drainSounds();
    TEST(lastVoice==voices[2]&&schedules==plays+RZVoiceCount+1);
    finishSounds();
    plays=schedules;
    for(int i=0;i<1000;i++){
        soundCue(RZCardLanded);drainSounds();finishSounds();
    }
    TEST(schedules==plays+1000&&!stops&&starts==1&&nodeStarts==RZVoiceCount);
    TEST(lookups==4&&opens==4&&decodes==4&&session.activations==1&&session.categories==1&&session.hints==1);
    puts("PASS: muted preheat, square-law gain, shared PCM, 1,000 landings without file access, prepare, stop or session IPC.");

    // A later tap supersedes a queued one and extends the one idle deadline.
    plays=schedules;int events=callbacks;
    advanceSoundTime(3.9);TEST(!pauses);
    for(int i=0;i<40;i++)requestCue(i%RZCueCount,preview);
    drainSounds();
    TEST(schedules==plays+1&&callbacks==events+1&&lastVoice.buffer==buffers[RZRemoved]);
    finishSounds();
    advanceSoundTime(.2);TEST(cueEngine.running&&!pauses);
    advanceSoundTime(3.81);TEST(!cueEngine.running&&enginePaused&&pauses==1&&!idleTask);
    AVAudioEngine *cached=cueEngine;
    [HapticsManager prepareSave];drainSounds();
    TEST(cueEngine==cached&&cueEngine.running&&!enginePaused&&prepares==1&&starts==2&&session.activations==1);
    TEST(preparedPulses==1&&pulses==0);
    savedFeedback(RZRecorded,YES);
    TEST(pulses==1&&pendingAtPulse==1&&schedules==plays+1);
    drainSounds();TEST(schedules==plays+2&&lastVoice.buffer==buffers[RZRecorded]);finishSounds();
    savedFeedback(RZStashed,NO);drainSounds();
    TEST(pulses==2&&!pendingAtPulse&&schedules==plays+2);
    TEST(commit(@{@"muteSaveFeedback":@YES}));
    [HapticsManager prepareSave];savedFeedback(RZStashed,YES);drainSounds();
    TEST(preparedPulses==1&&pulses==2&&schedules==plays+3&&lastVoice.buffer==buffers[RZStashed]);
    finishSounds();TEST(commit(@{@"muteSaveFeedback":@NO}));
    advanceSoundTime(.1);[HapticsManager prepareLanding];drainSounds();cardLanded();
    TEST(selections==1&&pendingAtPulse==1);
    drainSounds();TEST(lastVoice.buffer==buffers[RZCardLanded]);finishSounds();

    // Deliberately reuse slot zero across a teardown while its old
    // completion and preview callback are still pending.
    nextVoice=0;requestCue(RZRecorded,preview);[cueQueue drain];
    AVAudioPlayerNode *retired=lastVoice;
    TEST(retired==voices[0]&&retired.completion);
    requestCue(RZStashed,preview);setCueForeground(NO);drainSounds();
    TEST(!automaticSounds()&&!session.active&&!sessionActive&&!cueEngine&&callbacks==events+1);
    plays=schedules;soundCue(RZRecorded);requestCue(RZCardLanded,preview);drainSounds();
    TEST(schedules==plays&&callbacks==events+1);
    setCueForeground(YES);drainSounds();
    TEST(session.active&&cueEngine.running&&cueEngine!=cached&&opens==4);
    soundCue(RZCardLanded);drainSounds();TEST(schedules==plays+1);
    unsigned activeToken=voiceToken[0];
    [retired finish];drainSounds();TEST(activeToken&&voiceToken[0]==activeToken);
    finishSounds();

    // Actual notification registration, delivery, deferred invalidation,
    // refusal during calls and lazy recovery without replaying stale cues.
    events=callbacks;plays=schedules;
    requestCue(RZRemoved,preview);
    audioEvent(AVAudioSessionInterruptionNotification,session,@{AVAudioSessionInterruptionTypeKey:@1});
    drainSounds();
    TEST(cueInterrupted&&!automaticSounds()&&!sessionActive&&!cueEngine&&schedules==plays&&callbacks==events);
    int activations=session.activations;
    preparePreviewCues();soundCue(RZStashed);requestCue(RZRecorded,preview);drainSounds();
    TEST(status==RZSessionFailed&&session.activations==activations&&schedules==plays);
    audioEvent(AVAudioSessionInterruptionNotification,session,@{AVAudioSessionInterruptionTypeKey:@0});
    drainSounds();TEST(!cueInterrupted&&!sessionActive&&schedules==plays);
    soundCue(RZRecorded);drainSounds();
    TEST(session.activations==activations+1&&schedules==plays+1&&sessionActive);
    requestCue(RZStashed,preview);[cueQueue drain];
    audioEvent(AVAudioSessionMediaServicesWereResetNotification,session,nil);drainSounds();
    TEST(!cueEngine&&!sessionActive&&callbacks==events+1&&schedules==plays+2);
    prepareCues();drainSounds();TEST(cueEngine.running&&schedules==plays+2&&opens==4);
    audioEvent(AVAudioEngineConfigurationChangeNotification,cached,nil);drainSounds();
    TEST(cueEngine.running);
    cueEngine.running=NO;
    audioEvent(AVAudioEngineConfigurationChangeNotification,cueEngine,nil);
    TEST(cueEngine);drainSounds();TEST(!cueEngine&&!sessionActive);
    soundCue(RZRecorded);drainSounds();TEST(schedules==plays+3&&session.active);
    audioEvent(AVAudioSessionInterruptionNotification,session,
               @{AVAudioSessionInterruptionTypeKey:@1,AVAudioSessionInterruptionReasonKey:@1});
    drainSounds();TEST(!cueInterrupted&&!cueEngine&&automaticSounds());
    soundCue(RZStashed);drainSounds();TEST(schedules==plays+4&&session.active);
    TEST(opens==4&&decodes==4);
    puts("PASS: idle pause and reuse, audio before haptics, cancellation, interruption, reset, route change and late completions.");

    plays=schedules;
    soundCue(RZStashed);TEST(commit(@{@"muteEffects":@YES}));stopCues();drainSounds();
    TEST(!effectsEnabled()&&!session.active&&!cueEngine&&schedules==plays);
    TEST(saveSoundPercent(0));preparePreviewCues();requestCue(RZRecorded,preview);drainSounds();
    TEST(status==RZVolumeZero&&!session.active&&schedules==plays);
    TEST(saveSoundPercent(100));
    session.failCategory=YES;requestCue(RZRemoved,preview);drainSounds();TEST(status==RZSessionFailed);
    session.failCategory=NO;session.fail=YES;requestCue(RZRemoved,preview);drainSounds();
    TEST(status==RZSessionFailed&&!sessionActive);
    session.fail=NO;
    // Inject corrupt, missing and wrong-format files at foreground preload,
    // never allow a preview to open a file as a fallback.
    buffers[RZRemoved]=nil;
    for(int failure=0;failure<4;failure++){
        missingSound=failure==0;invalidSound=failure==1;badFormat=failure==2;shortRead=failure==3;
        setCueForeground(YES);drainSounds();int before=lookups;
        requestCue(RZRemoved,preview);drainSounds();
        TEST(status==RZFileFailed&&!session.active&&lookups==before&&!buffers[RZRemoved]);
    }
    shortRead=NO;setCueForeground(YES);drainSounds();TEST(buffers[RZRemoved]);
    noOutput=YES;requestCue(RZRemoved,preview);drainSounds();
    TEST(status==RZPlayFailed&&!sessionActive&&!cueEngine);
    noOutput=NO;startFailures=2;activations=session.activations;
    requestCue(RZRemoved,preview);drainSounds();
    TEST(status==RZPlayFailed&&session.activations==activations+2&&!cueEngine&&!session.active);
    startFailures=1;requestCue(RZRemoved,preview);drainSounds();
    TEST(status==RZPlayed&&session.activations==activations+4&&lastVoice.volume==1);
    finishSounds();
    voices[nextVoice].playing=NO;
    requestCue(RZRemoved,preview);drainSounds();
    TEST(status==RZPlayed&&session.activations==activations+5&&schedules==plays+2);
    finishSounds();
#ifdef __EXCEPTIONS
    // The default MinGW model build has no ObjC unwinder. Exercise the
    // additional throwing selector when built with native exception support.
    scheduleFailures=1;requestCue(RZRemoved,preview);drainSounds();
    TEST(status==RZPlayed&&session.activations==activations+6&&schedules==plays+3);
    finishSounds();plays++;
    puts("PASS: AVFAudio exception during scheduling, reactivation and successful retry.");
#endif
    nodeFailures=1;cueEngine.running=NO;
    requestCue(RZCardLanded,preview);drainSounds();
    TEST(status==RZPlayFailed&&!sessionActive&&!cueEngine);
    nodeFailures=1;requestCue(RZCardLanded,preview);drainSounds();
    TEST(status==RZPlayed&&schedules==plays+3);
    session.outputVolume=0;
    TEST([cueMessage(status,RZRemoved) containsString:@"媒体音量为 0"]);
    setCueForeground(NO);drainSounds();
    audioDemo=YES;setCueForeground(YES);preparePreviewCues();requestCue(RZRemoved,preview);
    [HapticsManager prepareSave];savedFeedback(RZRecorded,YES);cardLanded();drainSounds();
    TEST(schedules==plays+3&&!session.active&&pulses==2&&selections==1&&session.outputVolume==0);
    setCueForeground(NO);drainSounds();
    TEST(!session.active&&N(Book[@"muteKeys"])&&saveFeedbackEnabled()&&!ROWS.count);
    puts("PASS: silence, session errors, bad audio, lost output and one bounded retry (simulated AVFAudio).");
    return 0;
}
