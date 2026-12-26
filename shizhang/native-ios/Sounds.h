#pragma once
#if __has_include(<AudioToolbox/AudioToolbox.h>)
#import <AudioToolbox/AudioToolbox.h>
#else
typedef unsigned int SystemSoundID;
typedef const void *CFURLRef;
extern int AudioServicesCreateSystemSoundID(CFURLRef file,SystemSoundID *sound);
extern void AudioServicesPlaySystemSound(SystemSoundID sound);
#endif
// Short UI sounds only. Leave the system's normal UI sound and mute
// policy in place. No audio session takeover and no volume changes.
typedef enum { RZRecorded, RZStashed, RZCardLanded, RZRemoved, RZCueCount } RZCue;
static SystemSoundID cues[RZCueCount];
static void prepareCues(void){
    if(Demo||N(Book[@"muteEffects"]))return;
    NSArray *files=@[@"rz-01-record",@"rz-02-save",@"rz-03-card",@"rz-04-remove"];
    for(int i=0;i<RZCueCount;i++)if(!cues[i]){
        NSURL *url=[[NSBundle mainBundle] URLForResource:files[i] withExtension:@"wav" subdirectory:nil];
        SystemSoundID sid=0;
        if(url&&AudioServicesCreateSystemSoundID((__bridge CFURLRef)url,&sid)==0)cues[i]=sid;
    }
}
static void soundCue(RZCue which){
    if(Demo||N(Book[@"muteEffects"])||which>=RZCueCount)return;
    if(!cues[which])prepareCues();
    if(cues[which])AudioServicesPlaySystemSound(cues[which]);
}
