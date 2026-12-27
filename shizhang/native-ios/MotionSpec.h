#pragma once
typedef enum { RZMotionStandard,RZMotionReduced,RZMotionOff } RZMotionLevel;
static RZMotionLevel effectiveMotion(long preference,int accessibility){
    if(preference<RZMotionStandard||preference>RZMotionOff)preference=RZMotionStandard;
    if(accessibility&&preference==RZMotionStandard)return RZMotionReduced;
    return (RZMotionLevel)preference;
}
typedef struct {double tap,fade,settle,expand,period,focus,damping;} RZMotionSpec;
static const RZMotionSpec MotionSpec={.16,.14,.26,.34,.36,.22,.91};
static double motionSeconds(RZMotionLevel mode,double standard){
    if(mode==RZMotionOff||standard<=0)return 0;
    return mode==RZMotionReduced?lo(.12,standard):standard;
}
static double rzEaseOut(double t){
    double u=1-hi(0,lo(1,t));return 1-u*u*u;
}
static long rzAmountAt(long from,long to,double fraction){
    if(fraction<=0)return from;
    if(fraction>=1)return to;
    return (long)round(from+((double)to-from)*fraction);
}
#if defined(__OBJC__) && !defined(GNUSTEP)
// Device preference. It never rewrites a ledger, invalidates undo or travels
// with an imported backup. Check Reduce Motion again when each action starts.
static NSString *const motionPreference=@"rizhang.motion.level";
static RZMotionLevel preferredMotion;
static void loadMotion(void){
    preferredMotion=effectiveMotion([[NSUserDefaults standardUserDefaults] integerForKey:motionPreference],NO);
}
static void saveMotion(NSInteger value){
    preferredMotion=effectiveMotion(value,NO);
    if(!Demo)[[NSUserDefaults standardUserDefaults] setInteger:preferredMotion forKey:motionPreference];
}
static RZMotionLevel motionLevel(void){return effectiveMotion(preferredMotion,UIAccessibilityIsReduceMotionEnabled());}
static BOOL easeOn(void){return motionLevel()==RZMotionStandard;}
static double fadeTime(void){return motionSeconds(motionLevel(),MotionSpec.fade);}
static CADisplayLink *motionClock(id owner,SEL action){
    CADisplayLink *link=[CADisplayLink displayLinkWithTarget:owner selector:action];
    link.preferredFrameRateRange=(CAFrameRateRange){60,120,120};
    [link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    return link;
}
// AllowUserInteraction | BeginFromCurrentState. No queued animation may
// own an earlier destination once the next gesture begins.
enum { RZInterruptible=(1<<1)|(1<<2) };
static void rzAnimate(double duration,double delay,void (^changes)(void),void (^finished)(BOOL)){
    RZMotionLevel level=motionLevel();
    double time=motionSeconds(level,duration);
    if(!time){
        [UIView performWithoutAnimation:changes];
        if(finished)finished(YES);
        return;
    }
    [UIView animateWithDuration:time delay:level==RZMotionStandard?delay:0
        usingSpringWithDamping:level==RZMotionStandard?MotionSpec.damping:1 initialSpringVelocity:0
        options:RZInterruptible animations:changes completion:finished];
}
#endif
