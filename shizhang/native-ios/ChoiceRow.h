#pragma once
#import "ChoiceMotion.h"

// Keep the cell, icon and leading text edge fixed. Reveal just the controls
// inside the trailing margin, including on the first and last rounded rows.
@interface RZChoiceCell:UITableViewCell{
 @public NSString *key;
    UILabel *nameLabel;
    UIView *check;
    UIButton *editButton,*deleteButton;
    double rowWidth,travel;
 @private CADisplayLink *clock;
    double initial,goal,began,duration;
}
- (void)dragTo:(double)value;
- (void)settle:(double)value;
@end
@implementation RZChoiceCell
- (void)paint:(double)value{
    travel=value;
    RZChoicePose pose=choicePose(rowWidth,value,deleteButton!=nil,check!=nil);
    RZChoiceSize s=choiceSize(rowWidth,deleteButton!=nil);
    nameLabel.frame=box(60,10,pose.titleWidth,38);
    check.alpha=hi(0,1-pose.reveal/20);
    editButton.frame=box(pose.renameX,7,s.button,44);
    editButton.alpha=lo(1,pose.reveal/30)*hi(0,1-pose.stretch*2.5);
    if(deleteButton){
        deleteButton.frame=box(pose.deleteX,7,pose.deleteWidth,44);
        deleteButton.alpha=lo(1,hi(0,(pose.reveal-s.button-7)/28));
    }
}
- (void)dragTo:(double)value{
    [self paint:value];
    CADisplayLink *old=clock;clock=nil;[old invalidate];
}
- (void)frameStep:(CADisplayLink *)link{
    double t=lo(1,hi(0,(link.targetTimestamp-began)/duration));
    if(link!=clock)return;
    if(!self.window||!easeOn()||t>=1){[self dragTo:goal];return;}
    [self paint:initial+(goal-initial)*rzEaseOut(t)];
}
- (void)settle:(double)value{
    if(!easeOn()||fabs(travel-value)<.5){[self dragTo:value];return;}
    initial=travel;goal=value;began=CACurrentMediaTime();
    duration=lo(MotionSpec.settle,MotionSpec.fade+.001*fabs(initial-goal));
    if(!clock)clock=motionClock(self,@selector(frameStep:));
}
@end
