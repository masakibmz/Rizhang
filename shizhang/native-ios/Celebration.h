#pragma once
#import "CelebrationMotion.h"
// A single touch-transparent animation. All views and feedback generators
// are prepared once before the first display tick.
@interface RZCelebration:UIView{
    UIView *plaque,*emblem,*coins[3],*bits[44];
    UILabel *caption;
    CADisplayLink *clock;
    UIImpactFeedbackGenerator *light,*strong;
    double began;
    int count,pulses;
    BOOL saving,milestone,quiet;
}
- (void)stop;
- (void)start:(NSString *)message saving:(BOOL)deposit achieved:(BOOL)reached;
@end
@implementation RZCelebration
- (void)stop{[clock invalidate];clock=nil;[self removeFromSuperview];}
- (void)didMoveToWindow{[super didMoveToWindow];if(!self.window){[clock invalidate];clock=nil;}}
- (void)makePig{
    for(int j=0;j<3;j++){
        UIView *coin=block(plaque,box(0,0,24,24),rgb(0xffb531),12);coins[j]=coin;
        block(coin,box(2,2,20,20),rgb(0xffda61),10);
        label(coin,coin.bounds,@"¥",14,.61,rgb(0x99540f),1);coin.alpha=0;
    }
    emblem=block(plaque,box(52,12,84,70),CLEAR,0);
    UIColor *pink=rgb(0xff97aa);
    UIView *tail=block(emblem,box(2,31,13,13),CLEAR,7);
    tail.layer.borderWidth=3;tail.layer.borderColor=pink.CGColor;
    block(emblem,box(21,53,11,12),pink,4);block(emblem,box(52,53,11,12),pink,4);
    UIView *pig=block(emblem,box(10,17,62,43),pink,21);
    gradient(pig,rgb(0xffc2c6),rgb(0xff809b),21);
    UIView *ear=block(emblem,box(51,13,13,14),pink,4);ear.transform=transform(24,1,0,0);
    block(emblem,box(29,18,23,3),rgb(0x953552),1.5);
    block(emblem,box(56,30,5,5),rgb(0x56283e),2.5);
    block(emblem,box(49,38,9,5),rgb(0xff6888),2.5);
    UIView *nose=block(emblem,box(65,34,13,14),rgb(0xff6686),5);
    block(nose,box(7,4,2.5,6),rgb(0x9f405c),1.25);
}
- (void)start:(NSString *)message saving:(BOOL)deposit achieved:(BOOL)reached{
    self.userInteractionEnabled=NO;
    saving=deposit;milestone=reached;quiet=!easeOn();
    double midX=W(self)*.5,midY=H(self)*.385;
    count=quiet?0:milestone?44:28;
    unsigned palette[]={0x56dbb0,0xffbf4b,0xff7993,0x81b8ff,0xb498ff,0x42c9dc};
    for(int i=0;i<count;i++){
        double w=i%3?6:8,h=i%3?12:8;
        bits[i]=block(self,box(0,0,w,h),rgb(palette[i%6]),i%3?2:4);
        bits[i].alpha=0;
    }
    plaque=block(self,box(midX-94,midY-64,188,128),rgb(0x19233d),30);
    gradient(plaque,rgb(saving?0x3b345b:0x253b53),rgb(0x151c30),30);
    roundedShadow(plaque,30,23,10,.26);
    if(saving)[self makePig];
    else{
        emblem=block(plaque,box(63,16,62,62),alpha(rgb(0x53edbc),.17),31);
        UIView *disc=block(emblem,box(6,6,50,50),rgb(0x61e4b4),25);
        glyph(disc,disc.bounds,@"checkmark",26,rgb(0x102f30));
    }
    if(milestone)glyph(plaque,box(125,12,31,29),@"sparkles",23,rgb(0xffdc65));
    caption=label(plaque,box(8,81,172,32),message,19,.54,WHITE,1);
    light=[[UIImpactFeedbackGenerator alloc]initWithStyle:0];strong=[[UIImpactFeedbackGenerator alloc]initWithStyle:1];
    if(!Demo){[light prepare];[strong prepare];}
    if(quiet){
        if(!Demo)[light impactOccurred];
        [self performSelector:@selector(stop) withObject:nil afterDelay:1.05];return;
    }
    plaque.alpha=0;clock=motionClock(self,@selector(frame:));
}
- (void)frame:(CADisplayLink *)timer{
    if(!began)began=timer.timestamp;
    double t=timer.targetTimestamp-began,life=milestone?1.92:saving?1.54:1.32;
    if(t>=life||!self.window||!easeOn()){[self stop];return;}
    double arrive=partyPhase(t/.34),fade=partyPhase((life-t)/.24);
    double rise=1-(1-arrive)*(1-arrive)*(1-arrive);
    plaque.alpha=partyPhase(t/.11)*fade;
    plaque.transform=transform(0,.83+.17*rise+.055*sin(arrive*3.14159265),0,19*(1-rise)-14*(1-fade));
    caption.alpha=partyPhase((t-.09)/.17);
    caption.transform=transform(0,1,0,7*(1-caption.alpha));
    if(saving){
        double squash=0;
        for(int i=0;i<3;i++){
            double f=coinPhase(t,i),offset=i==0?-36:i==1?34:0;
            UIView *coin=coins[i];
            coin.alpha=partyPhase(f*6)*partyPhase((1-f)*8);
            coin.center=(CGPoint){92+offset*(1-f)*(1-f),-40+80*f*f};
            coin.transform=transform((1-f)*(i==1?108:-108),1-f*.16,0,0);
            double p=partyPhase((t-coinImpact(i))/.17);
            squash+=sin(3.14159265*p);
        }
        emblem.transform=(CGAffineTransform){1+.08*squash,0,0,1-.12*squash,0,3*squash};
    }else{
        double p=partyPhase((t-.04)/.31);
        emblem.transform=transform(-18*(1-p),.3+.7*(1-(1-p)*(1-p)*(1-p))+.17*sin(3.14159265*p),0,0);
    }
    int wanted=saving?(t>=coinImpact(2)?3:t>=coinImpact(1)?2:t>=coinImpact(0)?1:0):(t>=.18?1:0);
    if(milestone&&t>=.91)wanted=4;
    if(wanted>pulses){
        pulses=wanted;
        if(!Demo){
            if(wanted==4||!saving)[strong impactOccurred];
            else{[light impactOccurred];[light prepare];}
        }
    }
    double since=t-(milestone?.77:saving?.33:.13);
    for(int i=0;i<count;i++){
        RZRibbonBit bit=confettiAt(i,since,lo(W(self)*.52,218));
        UIView *v=bits[i];v.center=(CGPoint){W(self)*.5+bit.x,H(self)*.385-9+bit.y};
        v.transform=transform(bit.tilt,bit.scale,0,0);v.alpha=bit.alpha*fade;
    }
}
@end
