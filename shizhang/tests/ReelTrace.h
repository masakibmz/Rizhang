#pragma once
// Only the explicit six-bill demo creates a trace. Capture timestamps, never
// touches, coordinates or transactions. Render results only after settling.
@interface RZReelTrace:NSObject{
 @public UILabel *label;
 @private double received,start,drag,firstMove;
}
@end
@implementation RZReelTrace
- (void)touchAt:(double)timestamp offset:(double)y{
    received=timestamp;start=y;drag=firstMove=0;
}
- (void)beganDrag{
    if(received)drag=CACurrentMediaTime();
}
- (void)movedTo:(double)y{
    if(drag&&!firstMove&&fabs(y-start)>.01)firstMove=CACurrentMediaTime();
}
- (void)finish{
    if(!received||!drag||!firstMove)return;
    // Includes the user's time to reach the pan threshold. The first changed
    // offset is measured after layout, not after GPU presentation.
    label.text=F(@"触摸到开拖  %.1f ms\n触摸到位移  %.1f ms",(drag-received)*1000,(firstMove-received)*1000);
    received=drag=firstMove=0;
}
@end
