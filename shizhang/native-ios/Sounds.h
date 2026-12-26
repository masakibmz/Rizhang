#pragma once
#if __has_include(<AVFAudio/AVFAudio.h>)
#import <AVFAudio/AVFAudio.h>
#elif !defined(GNUSTEP)
extern NSString * const AVAudioSessionCategoryAmbient;
extern NSString * const AVAudioSessionRouteChangeNotification;
@interface AVAudioSessionPortDescription:NSObject
@property(readonly) NSString *portName;
@end
@interface AVAudioSessionRouteDescription:NSObject
@property(readonly) NSArray *outputs;
@end
@interface AVAudioSession:NSObject
+ (instancetype)sharedInstance;
@property(readonly) NSString *category;
@property(readonly) float outputVolume;
@property(readonly) AVAudioSessionRouteDescription *currentRoute;
- (BOOL)setCategory:(NSString *)category error:(NSError **)error;
- (BOOL)setActive:(BOOL)active error:(NSError **)error;
@end
@interface AVAudioPlayer:NSObject
- (instancetype)initWithContentsOfURL:(NSURL *)url error:(NSError **)error;
- (BOOL)prepareToPlay;
- (BOOL)play;
- (void)stop;
@property float volume;
@property double currentTime;
@end
#endif

typedef enum { RZRecorded, RZStashed, RZCardLanded, RZRemoved, RZCueCount } RZCue;
typedef enum { RZPlayed, RZVolumeZero, RZSessionFailed, RZFileFailed, RZPlayFailed } RZPlayResult;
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
static BOOL cueForeground;
static BOOL automaticSounds(void){
    return cueForeground&&!Demo&&effectsEnabled()&&soundPercent()>0;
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
        case RZPlayed:
            if([AVAudioSession sharedInstance].outputVolume<=0)return @"媒体音量为 0，请用手机音量键调高。";
            return F(@"已请求播放「%@」，遵循手机静音模式。",cueTitle(which));
    }
}

// The UI reads preferences on the main thread. The serial queue exclusively
// owns the players. Opening an audio route cannot stall a display tick.
static NSOperationQueue *cueQueue(void){
    static NSOperationQueue *queue;
    if(!queue){queue=[NSOperationQueue new];queue.maxConcurrentOperationCount=1;}
    return queue;
}
static AVAudioPlayer *players[RZCueCount];
static AVAudioPlayer *currentPlayer;
static BOOL sessionActive;
// Only the main thread issues tickets. A new tap supersedes a slow load,
// without cancelling the teardown queued by a preceding switch-off.
static unsigned cueTicket;
static unsigned nextCueTicket(void){
    unsigned ticket=__atomic_load_n(&cueTicket,__ATOMIC_RELAXED)+1;
    __atomic_store_n(&cueTicket,ticket,__ATOMIC_RELEASE);
    return ticket;
}
static BOOL latestCue(unsigned ticket){
    return ticket==__atomic_load_n(&cueTicket,__ATOMIC_ACQUIRE);
}
static BOOL startCueSession(void){
    AVAudioSession *session=[AVAudioSession sharedInstance];
    if(!EQ(session.category,AVAudioSessionCategoryAmbient)&&
       ![session setCategory:AVAudioSessionCategoryAmbient error:0])return NO;
    sessionActive=[session setActive:YES error:0];
    return sessionActive;
}
static AVAudioPlayer *playerForCue(RZCue which){
    if(players[which])return players[which];
    NSURL *url=[[NSBundle mainBundle] URLForResource:cueFile(which) withExtension:@"wav" subdirectory:nil];
    if(!url)return nil;
    AVAudioPlayer *player=[[AVAudioPlayer alloc]initWithContentsOfURL:url error:0];
    if(!player)return nil;
    [player prepareToPlay];
    players[which]=player;
    return player;
}
static RZPlayResult playOnCueQueue(RZCue which,NSInteger volume,unsigned ticket){
    if(volume<=0)return RZVolumeZero;
    if(!startCueSession())return RZSessionFailed;
    // An interrupted session or changed route may invalidate a prepared
    // player. Rebuild only the requested one and retry once.
    for(int attempt=0;attempt<2;attempt++){
        AVAudioPlayer *player=playerForCue(which);
        if(!player)return RZFileFailed;
        if(!latestCue(ticket))return RZPlayFailed;
        if(currentPlayer&&currentPlayer!=player)[currentPlayer stop];
        currentPlayer=player;
        player.currentTime=0;
        player.volume=(float)volume/100.0f;
        if([player play])return RZPlayed;
        [player stop];currentPlayer=nil;players[which]=nil;
    }
    return RZPlayFailed;
}
static void prepareCues(void){
    if(!automaticSounds())return;
    [cueQueue() addOperationWithBlock:^{
        if(!startCueSession())return;
        for(int i=0;i<RZCueCount;i++)playerForCue((RZCue)i);
    }];
}
static void stopCues(void){
    nextCueTicket();
    NSOperationQueue *queue=cueQueue();
    [queue cancelAllOperations];
    [queue addOperationWithBlock:^{
        currentPlayer=nil;
        for(int i=0;i<RZCueCount;i++){[players[i] stop];players[i]=nil;}
        if(sessionActive)[[AVAudioSession sharedInstance] setActive:NO error:0];
        sessionActive=NO;
    }];
}
static void setCueForeground(BOOL active){
    cueForeground=active;
    if(active)prepareCues();else stopCues();
}
static void requestCue(RZCue which,RZPreviewResult preview){
    if(!cueForeground||Demo||(unsigned)which>=RZCueCount||(!preview&&!automaticSounds()))return;
    NSInteger volume=soundPercent();
    unsigned ticket=nextCueTicket();
    [cueQueue() addOperationWithBlock:^{
        if(!latestCue(ticket))return;
        RZPlayResult status=playOnCueQueue(which,volume,ticket);
        if(preview)[[NSOperationQueue mainQueue] addOperationWithBlock:^{
            if(latestCue(ticket))preview(status);
        }];
    }];
}
static void soundCue(RZCue which){requestCue(which,nil);}
