#pragma once
#import "CelebrationMotion.h"
// A single touch-transparent animation. All views and feedback generators
// are prepared once before the first display tick.
@interface RZCelebration:UIView{
    UIView *plaque,*emblem,*bits[28];
    UILabel *caption;
    CADisplayLink *clock;
    UIImpactFeedbackGenerator *pulse;
    double began;
    int count;
    BOOL pulsed;
}
- (void)stop;
- (void)start:(NSString *)message;
@end
@implementation RZCelebration
- (void)stop{[clock invalidate];clock=nil;[self removeFromSuperview];}
- (void)didMoveToWindow{[super didMoveToWindow];if(!self.window){[clock invalidate];clock=nil;}}
- (void)start:(NSString *)message{
    self.userInteractionEnabled=NO;
    BOOL quiet=!easeOn();
    double midX=W(self)*.5,midY=H(self)*.385;
    count=quiet?0:28;
    unsigned palette[]={0x56dbb0,0xffbf4b,0xff7993,0x81b8ff,0xb498ff,0x42c9dc};
    for(int i=0;i<count;i++){
        double w=i%3?6:8,h=i%3?12:8;
        bits[i]=block(self,box(0,0,w,h),rgb(palette[i%6]),i%3?2:4);
        bits[i].alpha=0;
    }
    plaque=block(self,box(midX-94,midY-64,188,128),rgb(0x19233d),30);
    gradient(plaque,rgb(0x253b53),rgb(0x151c30),30);
    roundedShadow(plaque,30,23,10,.26);
    emblem=block(plaque,box(63,16,62,62),alpha(rgb(0x53edbc),.17),31);
    UIView *disc=block(emblem,box(6,6,50,50),rgb(0x61e4b4),25);
    glyph(disc,disc.bounds,@"checkmark",26,rgb(0x102f30));
    caption=label(plaque,box(8,81,172,32),message,19,.54,WHITE,1);
    pulse=[[UIImpactFeedbackGenerator alloc]initWithStyle:quiet?0:1];
    if(!Demo)[pulse prepare];
    if(quiet){
        if(!Demo)[pulse impactOccurred];
        [self performSelector:@selector(stop) withObject:nil afterDelay:1.05];return;
    }
    plaque.alpha=0;clock=motionClock(self,@selector(frame:));
}
- (void)frame:(CADisplayLink *)timer{
    if(!began)began=timer.timestamp;
    double t=timer.targetTimestamp-began,life=1.32;
    if(t>=life||!self.window||!easeOn()){[self stop];return;}
    double arrive=partyPhase(t/.34),fade=partyPhase((life-t)/.24);
    double rise=1-(1-arrive)*(1-arrive)*(1-arrive);
    plaque.alpha=partyPhase(t/.11)*fade;
    plaque.transform=transform(0,.83+.17*rise+.055*sin(arrive*3.14159265),0,19*(1-rise)-14*(1-fade));
    caption.alpha=partyPhase((t-.09)/.17);
    caption.transform=transform(0,1,0,7*(1-caption.alpha));
    double p=partyPhase((t-.04)/.31);
    emblem.transform=transform(-18*(1-p),.3+.7*(1-(1-p)*(1-p)*(1-p))+.17*sin(3.14159265*p),0,0);
    if(!pulsed&&t>=.18){
        pulsed=YES;if(!Demo)[pulse impactOccurred];
    }
    double since=t-.13;
    for(int i=0;i<count;i++){
        RZRibbonBit bit=confettiAt(i,since,lo(W(self)*.52,218));
        UIView *v=bits[i];v.center=(CGPoint){W(self)*.5+bit.x,H(self)*.385-9+bit.y};
        v.transform=transform(bit.tilt,bit.scale,0,0);v.alpha=bit.alpha*fade;
    }
}
@end
