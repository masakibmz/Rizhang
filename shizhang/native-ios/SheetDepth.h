#pragma once
// UIKit owns the page-sheet scale, detents, keyboard and vertical drag.
// Animate the extra shade on its transition coordinator, including the
// reversal of an interactive dismissal. Never inspect UIKit's dimmer.
@interface RZPageSheet:UINavigationController{
 @public UIView *shade;
}
@end
@implementation RZPageSheet
- (void)dim:(BOOL)present{
    UIView *veil=shade;
    if(!veil)return;
    double opacity=isNight()?.14:.095;
    double end=present?opacity:0;
    id<UIViewControllerTransitionCoordinator> coordinator=self.transitionCoordinator;
    BOOL scheduled=[coordinator animateAlongsideTransition:^(id<UIViewControllerTransitionCoordinatorContext> context){
        veil.alpha=end;
    } completion:^(id<UIViewControllerTransitionCoordinatorContext> context){
        veil.alpha=context.cancelled?(present?0:opacity):end;
    }];
    if(!scheduled)veil.alpha=end;
}
- (void)viewWillAppear:(BOOL)animated{
    [super viewWillAppear:animated];
    UIView *back=self.presentingViewController.view;
    if(!shade&&back&&back!=self.view){
        shade=block(back,back.bounds,semantic(RZScrim),0);shade.userInteractionEnabled=NO;
        shade.autoresizingMask=2|16;shade.alpha=0;
    }
    [self dim:YES];
}
- (void)viewWillDisappear:(BOOL)animated{
    [super viewWillDisappear:animated];
    if(self.beingDismissed)[self dim:NO];
}
- (void)viewDidDisappear:(BOOL)animated{
    [super viewDidDisappear:animated];
    if(self.beingDismissed||!self.presentingViewController){[shade removeFromSuperview];shade=nil;}
}
- (void)dealloc{[shade removeFromSuperview];}
@end

// The system dismissal gesture is vertical. A horizontal return uses two
// transient in-memory views, without altering the real pages' layout or
// scroll offsets. The actual controller is dismissed only on completion.
@interface RZSideReturn:NSObject{
    UIView *canvas,*back,*veil,*front;
    double direction,amount,grip;
    __weak RZPageSheet *owner;
    CADisplayLink *clock;
    RZPageGlide glide;
    BOOL tracking;
}
- (BOOL)begin:(RZPageSheet *)sheet direction:(double)sign;
- (void)move:(double)fraction;
- (void)end:(RZPageSheet *)sheet close:(BOOL)close speed:(double)speed;
@end
@implementation RZSideReturn
- (BOOL)begin:(RZPageSheet *)sheet direction:(double)sign{
    UIView *source=sheet.presentingViewController.view,*current=sheet.view;
    if(!source.window||!current.window||sheet.transitionCoordinator||!AppWindow||!easeOn())return NO;
    direction=sign;owner=sheet;
    front=[current snapshotViewAfterScreenUpdates:NO];
    // Capture the previous screen without our own additional tint.
    sheet->shade.hidden=YES;
    back=[source snapshotViewAfterScreenUpdates:YES];
    sheet->shade.hidden=NO;
    if(!front||!back)return NO;
    CGPoint origin=[current convertPoint:(CGPoint){0,0} toView:AppWindow];
    double w=W(AppWindow),h=H(AppWindow);
    canvas=block(AppWindow,AppWindow.bounds,CLEAR,0);canvas.userInteractionEnabled=NO;
    double y=hi(0,h-H(source));
    back.frame=box(0,y,w,H(source));[canvas addSubview:back];
    if(y>0){roundView(back,RZRadiusSheet);back.clipsToBounds=YES;}
    veil=block(canvas,canvas.bounds,semantic(RZScrim),0);
    front.frame=box(origin.x,origin.y,W(current),H(current));[canvas addSubview:front];
    roundView(front,RZRadiusSheet);front.layer.maskedCorners=3;front.clipsToBounds=YES;
    UIPanGestureRecognizer *catchPan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(catchReturn:)];
    catchPan.maximumNumberOfTouches=1;[canvas addGestureRecognizer:catchPan];
    [self move:0];return YES;
}
- (void)move:(double)fraction{
    amount=hi(0,lo(1,fraction));double w=W(canvas);
    RZPageDepth depth=pageDepth(1-amount,w,direction,YES);
    front.transform=transform(0,1,direction*w*amount,0);
    back.transform=transform(0,depth.scale,depth.offset,7*(1-amount));
    veil.alpha=depth.darkness;
}
- (void)end:(RZPageSheet *)sheet close:(BOOL)close speed:(double)speed{
    tracking=NO;canvas.userInteractionEnabled=YES;
    double width=hi(1,W(canvas));
    glide=rzPageGlide(amount,close?1:0,speed/width,1,CACurrentMediaTime());
    if(!clock)clock=motionClock(self,@selector(frame:));
}
- (void)catchReturn:(UIPanGestureRecognizer *)pan{
    if(!clock)return;
    if(pan.state==1){tracking=YES;grip=amount;}
    if(!tracking)return;
    double w=hi(1,W(canvas));
    [self move:grip+direction*[pan translationInView:canvas].x/w];
    if(pan.state<=2)return;
    double speed=direction*[pan velocityInView:canvas].x;
    BOOL close=pan.state==3&&speed> -360&&backComplete(amount*w,speed,w);
    [self end:owner close:close speed:speed];
}
- (void)frame:(CADisplayLink *)link{
    if(link!=clock)return;
    RZPageSheet *sheet=owner;
    BOOL live=canvas.window&&sheet.view.window&&sheet.presentingViewController&&!sheet.presentedViewController&&!sheet.modalInPresentation;
    if(live&&easeOn()){
        if(tracking)return;
        if(link.targetTimestamp<glide.began+glide.duration){
            [self move:rzPageAt(glide,link.targetTimestamp)];return;
        }
    }
    if(live&&!tracking&&glide.to==1){
        [self move:1];
        [sheet dismissViewControllerAnimated:NO completion:^{[self->canvas removeFromSuperview];}];
    }else [canvas removeFromSuperview];
    // After the original pan ends, the display link owns this transition.
    clock=nil;[link invalidate];
}
- (void)dealloc{[canvas removeFromSuperview];}
@end
