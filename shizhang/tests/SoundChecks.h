#pragma once
// The production routing, cancellation and retry logic runs on two deterministic
// FIFOs. No audio framework, real ledger, or device is needed on Windows.
typedef void (^RZTestTask)(void);
@interface RZTestQueue:NSObject {
    RZTestTask tasks[64];
    int count;
}
@property NSInteger maxConcurrentOperationCount;
@end
@implementation RZTestQueue
+ (instancetype)mainQueue{
    static RZTestQueue *ui;
    if(!ui)ui=[RZTestQueue new];
    return ui;
}
- (void)addOperationWithBlock:(RZTestTask)task{
    if(count>=64)abort();
    tasks[count++]=task;
}
- (void)cancelAllOperations{while(count)tasks[--count]=nil;}
- (void)drain{
    for(int i=0;i<count;i++)tasks[i]();
    [self cancelAllOperations];
}
@end

static NSString *const AVAudioSessionCategoryAmbient=@"Ambient";
@interface AVAudioSession:NSObject
@property BOOL active,fail;
@property float outputVolume;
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
- (BOOL)setCategory:(NSString *)category error:(NSError **)error{self.category=category;return YES;}
- (BOOL)setActive:(BOOL)value error:(NSError **)error{
    self.active=value&&!self.fail;return !self.fail;
}
@end
static int starts,failures,stops;
static BOOL missingSound,invalidSound;
@interface RZTestBundle:NSObject @end
@implementation RZTestBundle
+ (instancetype)mainBundle{return [self new];}
- (NSURL *)URLForResource:(NSString *)name withExtension:(NSString *)ext subdirectory:(NSString *)sub{
    return missingSound?nil:[NSURL fileURLWithPath:F(@"/%@.%@",name,ext)];
}
@end
@interface AVAudioPlayer:NSObject
@property float volume;
@property double currentTime;
@property(copy) NSString *name;
@end
@implementation AVAudioPlayer
- (instancetype)initWithContentsOfURL:(NSURL *)url error:(NSError **)error{
    if(invalidSound)return nil;
    if((self=[super init]))self.name=url.lastPathComponent;
    return self;
}
- (BOOL)prepareToPlay{return YES;}
- (BOOL)play{starts++;if(failures){failures--;return NO;}return YES;}
- (void)stop{stops++;}
@end

// Keep the actual test book in Demo mode throughout, including when testing
// automatic playback. Only the sound code sees this independent demo flag.
static BOOL audioDemo;
#define Demo audioDemo
#define AVAudioSessionPortDescription AVAudioSession
#define NSBundle RZTestBundle
#define NSOperationQueue RZTestQueue
#import "../native-ios/Sounds.h"
#undef NSOperationQueue
#undef NSBundle
#undef AVAudioSessionPortDescription
#undef Demo

static void drainSounds(void){[cueQueue() drain];[[RZTestQueue mainQueue] drain];}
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
    NSArray *files=@[@"rz-01-record.wav",@"rz-02-save.wav",@"rz-03-card.wav",@"rz-04-remove.wav"];
    for(int i=0;i<RZCueCount;i++){
        requestCue(i,preview);drainSounds();
        TEST(status==RZPlayed&&callbacks==i+1&&starts==i+1);
        TEST(EQ(currentPlayer.name,files[i])&&currentPlayer.volume==.37f);
        TEST(Book==prior&&!ROWS.count&&!effectsEnabled()&&session.outputVolume==.62f);
    }
    TEST(EQ(session.category,AVAudioSessionCategoryAmbient)&&stops==3);
    TEST(commit(@{@"muteEffects":@NO}));
    bytes=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    Book=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0];
    TEST(effectsEnabled()&&soundPercent()==37);
    prepareCues();drainSounds();
    TEST(automaticSounds()&&cueQueue().maxConcurrentOperationCount==1);
    for(int i=0;i<RZCueCount;i++){
        AVAudioPlayer *cached=players[i];
        soundCue(i);drainSounds();
        TEST(currentPlayer==cached&&currentPlayer.volume==.37f&&EQ(currentPlayer.name,files[i]));
    }
    int plays=starts,events=callbacks;
    for(int i=0;i<40;i++)requestCue(i%RZCueCount,preview);
    drainSounds();
    TEST(starts==plays+1&&callbacks==events+1&&currentPlayer==players[RZRemoved]);
    requestCue(RZRecorded,preview);[cueQueue() drain];
    requestCue(RZStashed,preview);setCueForeground(NO);drainSounds();
    TEST(!automaticSounds()&&!session.active&&!currentPlayer&&callbacks==events+1);
    plays=starts;soundCue(RZRecorded);requestCue(RZCardLanded,preview);drainSounds();
    TEST(starts==plays&&callbacks==events+1);
    setCueForeground(YES);drainSounds();
    TEST(session.active&&players[RZCardLanded]);
    soundCue(RZCardLanded);drainSounds();TEST(starts==plays+1);
    soundCue(RZStashed);TEST(commit(@{@"muteEffects":@YES}));stopCues();drainSounds();
    TEST(!effectsEnabled()&&!session.active&&!currentPlayer&&starts==plays+1);
    TEST(saveSoundPercent(0));requestCue(RZRecorded,preview);drainSounds();
    TEST(status==RZVolumeZero&&!session.active&&starts==plays+1);
    TEST(saveSoundPercent(100));
    session.fail=YES;requestCue(RZRemoved,preview);drainSounds();TEST(status==RZSessionFailed);
    session.fail=NO;missingSound=YES;requestCue(RZRemoved,preview);drainSounds();TEST(status==RZFileFailed);
    missingSound=NO;invalidSound=YES;requestCue(RZRemoved,preview);drainSounds();TEST(status==RZFileFailed);
    invalidSound=NO;failures=2;plays=starts;
    requestCue(RZRemoved,preview);drainSounds();TEST(status==RZPlayFailed&&starts==plays+2&&!currentPlayer);
    failures=1;requestCue(RZRemoved,preview);drainSounds();
    TEST(status==RZPlayed&&starts==plays+4&&currentPlayer.volume==1);
    session.outputVolume=0;
    TEST([cueMessage(status,RZRemoved) containsString:@"媒体音量为 0"]);
    audioDemo=YES;requestCue(RZRemoved,preview);soundCue(RZRemoved);drainSounds();
    TEST(starts==plays+4&&session.outputVolume==0);
    setCueForeground(NO);drainSounds();
    TEST(!session.active&&N(Book[@"muteKeys"])&&saveFeedbackEnabled()&&!ROWS.count);
    puts("PASS: default silence, saved opt-in, four shared cues, muted previews, rapid taps, cancellation, session lifecycle, route, errors and retry (simulated audio).");
    return 0;
}
