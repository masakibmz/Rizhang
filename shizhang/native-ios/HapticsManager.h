#pragma once
typedef enum { RZLight,RZSelection,RZSuccess,RZWarning } RZHaptic;
@interface HapticsManager:NSObject
+ (void)prepareSuccess;
+ (void)send:(RZHaptic)type;
+ (void)amountKey:(id)sender;
@end
@implementation HapticsManager
+ (UIImpactFeedbackGenerator *)success{
    // A single, prewarmed pulse on commit. The success banner is visual only.
    static UIImpactFeedbackGenerator *pulse;
    if(!pulse)pulse=[[UIImpactFeedbackGenerator alloc]initWithStyle:1];
    return pulse;
}
+ (void)prepareSuccess{if(!Demo)[[self success] prepare];}
+ (void)send:(RZHaptic)type{
    if(Demo)return;
    static UISelectionFeedbackGenerator *selection;
    static UIImpactFeedbackGenerator *light;
    static UINotificationFeedbackGenerator *warning;
    static double previous;
    double now=CACurrentMediaTime();
    if((type==RZSelection||type==RZLight)&&now-previous<.045)return;
    previous=now;
    switch(type){
        case RZLight:
            if(!light)light=[[UIImpactFeedbackGenerator alloc]initWithStyle:0];
            [light impactOccurred];[light prepare];break;
        case RZSelection:
            if(!selection)selection=[UISelectionFeedbackGenerator new];
            [selection selectionChanged];[selection prepare];break;
        case RZSuccess:[[self success] impactOccurred];break;
        case RZWarning:
            if(!warning)warning=[UINotificationFeedbackGenerator new];
            [warning notificationOccurred:1];break;
    }
}
// Amount keys have an independent opt-out and are never rate limited.
+ (void)amountKey:(id)sender{
    if(Demo||N(Book[@"muteKeys"]))return;
    static UISelectionFeedbackGenerator *key;
    if(!key)key=[UISelectionFeedbackGenerator new];
    [key selectionChanged];[key prepare];
}
@end
static void feedback(void){[HapticsManager send:RZSelection];}
static void impact(void){[HapticsManager send:RZSuccess];}
