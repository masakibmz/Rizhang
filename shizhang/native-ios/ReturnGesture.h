#pragma once
// Use a separate delegate so the local chart, reorder and row recognizers
// keep their own policy. Only one presented level closes per gesture.
@interface RZReturnHandler:NSObject<UIGestureRecognizerDelegate>{
 @public UIPanGestureRecognizer *pan;
 @private BOOL reserved,edge,trackingBack;
    double sign;
    RZSideReturn *reveal;
}
@property(weak) LedgerScreen *page;
- (void)attach:(LedgerScreen *)screen;
@end
@implementation RZReturnHandler
- (void)attach:(LedgerScreen *)screen{
    self.page=screen;
    pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(move:)];
    pan.maximumNumberOfTouches=1;pan.delegate=self;
    [screen.view addGestureRecognizer:pan];
    [screen->scroll.panGestureRecognizer requireGestureRecognizerToFail:pan];
}
- (BOOL)available{
    LedgerScreen *p=self.page;
    return p&&p.view.window&&[p canSwipeBack]&&!p.presentedViewController&&
        !p.navigationController.presentedViewController&&!p.navigationController.modalInPresentation&&
        (!p.navigationController||p.navigationController.topViewController==p);
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)touch{
    if(![self available])return NO;
    UIView *root=self.page.view;
    edge=[touch locationInView:root].x<26;reserved=NO;
    for(UIView *v=touch.view;v&&v!=root;v=v.superview){
        if([v isKindOfClass:[UITextField class]]||[v isKindOfClass:[UISearchBar class]]||
           [v isKindOfClass:[UISlider class]]||[v isKindOfClass:[UIDatePicker class]]||
           [v isKindOfClass:[UISwitch class]]||[v isKindOfClass:[UISegmentedControl class]])return NO;
        if(v.tag==RZHorizontalSurface)reserved=YES;
    }
    return !reserved||edge;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    CGPoint v=[pan velocityInView:AppWindow];
    sign=v.x<0?-1:1;
    return [self available]&&backIntent(v,reserved,edge);
}
- (void)move:(UIPanGestureRecognizer *)g{
    LedgerScreen *p=self.page;if(!p)return;
    if(g.state==1){
        trackingBack=YES;
        if([p closesSheetOnBack]&&[p.navigationController isKindOfClass:[RZPageSheet class]]){
            RZSideReturn *candidate=[RZSideReturn new];
            if([candidate begin:(RZPageSheet *)p.navigationController direction:sign])reveal=candidate;
        }
    }
    if(!trackingBack)return;
    UIView *v=p.view;
    double w=W(v),x=hi(0,sign*[g translationInView:AppWindow].x);
    if(reveal){
        [reveal move:x/hi(1,w)];
        if(g.state<=2)return;
        trackingBack=NO;
        double speed=sign*[g velocityInView:AppWindow].x;
        BOOL close=g.state==3&&[self available]&&speed> -360&&backComplete(x,speed,w);
        if(close)feedback();
        [reveal end:(RZPageSheet *)p.navigationController close:close speed:speed];reveal=nil;return;
    }
    if(g.state<=2){
        if(easeOn()){
            double u=x/(x+105);
            v.transform=transform(0,1-u*.035,sign*u*72,0);v.alpha=1-.2*u;
        }
        return;
    }
    trackingBack=NO;
    BOOL back=g.state==3&&[self available]&&backComplete(x,sign*[g velocityInView:AppWindow].x,w);
    [UIView animateWithDuration:easeOn()?(back?.16:.28):0 delay:0 usingSpringWithDamping:.9 initialSpringVelocity:0 options:6 animations:^{
        v.transform=transform(0,1,0,0);v.alpha=1;
    } completion:nil];
    if(back){feedback();[p swipeBack];}
}
@end
