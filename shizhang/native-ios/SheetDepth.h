#pragma once
// Walk up past UIKit's private sheet container to read its live corner radius.
static double inheritedCornerRadius(UIView *v,double fallback){
    for(int i=0;i<3&&v&&![v isKindOfClass:[UIWindow class]];i++,v=v.superview)
        if(v.layer.cornerRadius>.5)return v.layer.cornerRadius;
    return fallback;
}
// Snapshots (_UIReplicantView) can ignore cornerRadius on themselves in newer
// UIKit builds. Wrap them in a plain UIView for clipping and an outer host for shadow.
static UIView *wrapSnapshot(UIView *host,CGRect frame,UIView *snapshot,double radius,NSUInteger corners,BOOL castShadow){
    UIView *wrap=block(host,frame,CLEAR,0);
    if(castShadow)roundedShadow(wrap,radius,18,0,isNight()?.28:.14);
    UIView *clip=block(wrap,wrap.bounds,CLEAR,0);
    clip.autoresizingMask=2|16;clip.clipsToBounds=YES;
    if(radius>0){roundView(clip,radius);clip.layer.maskedCorners=corners;}
    snapshot.frame=clip.bounds;[clip addSubview:snapshot];
    return wrap;
}
// UIKit owns the page-sheet scale, detents, keyboard and vertical drag.
// Animate the extra shade on its transition coordinator, including the
// reversal of an interactive dismissal. Never inspect UIKit's dimmer.
@interface RZPageSheet:UINavigationController{
 @public UIView *shade;
}
@end
@implementation RZPageSheet
- (void)viewDidLoad{
    [super viewDidLoad];
    self.view.tintAdjustmentMode=1;
}
- (void)dim:(BOOL)present{
    UIView *veil=shade;
    if(!veil)return;
    double opacity=isNight()?.14:.095;
    double end=present?opacity:0;
    id<UIViewControllerTransitionCoordinator> coordinator=self.transitionCoordinator;
    BOOL scheduled=[coordinator animateAlongsideTransitionInView:veil.superview animation:^(id<UIViewControllerTransitionCoordinatorContext> context){
        veil.alpha=end;
    } completion:^(id<UIViewControllerTransitionCoordinatorContext> context){
        veil.alpha=context.cancelled?(present?0:opacity):end;
    }];
    if(!scheduled)veil.alpha=end;
}
- (void)traitCollectionDidChange:(UITraitCollection *)old{
    [super traitCollectionDidChange:old];
    if(shade&&shade.alpha>0&&old.userInterfaceStyle!=self.traitCollection.userInterfaceStyle)
        shade.alpha=isNight()?.14:.095;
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
// transient in-memory views wrapped in plain clipping containers, matching
// UIKit's exact presented geometry at frame 0 without altering live pages.
@interface RZSideReturn:NSObject{
    UIView *canvas,*backClip,*veil,*frontHost;
    double direction,amount,grip,startScale,startRadius,endRadius;
    CGPoint startCenter,endCenter;
    __weak RZPageSheet *owner;
    CADisplayLink *clock;
    RZPageGlide glide;
    BOOL tracking;
}
- (BOOL)begin:(RZPageSheet *)sheet direction:(double)sign;
- (void)move:(double)fraction;
- (void)end:(RZPageSheet *)sheet close:(BOOL)close speed:(double)speed;
- (void)cancel;
@end
static __weak RZSideReturn *activeSideReturn;
static void cancelSideReturn(void){[activeSideReturn cancel];}
@implementation RZSideReturn
- (void)finish:(BOOL)close{
    [clock invalidate];clock=nil;
    if(activeSideReturn==self)activeSideReturn=nil;
    RZPageSheet *sheet=owner;
    BOOL live=canvas.window&&sheet.view.window&&sheet.presentingViewController&&!sheet.presentedViewController&&!sheet.modalInPresentation;
    if(close&&live){
        [self move:1];
        UIView *overlay=canvas;canvas=nil;
        [sheet dismissViewControllerAnimated:NO completion:^{[overlay removeFromSuperview];}];
    }else{
        [self move:0];
        [canvas removeFromSuperview];canvas=nil;
    }
}
- (void)cancel{
    tracking=NO;
    if(canvas||clock)[self finish:NO];
}
- (BOOL)begin:(RZPageSheet *)sheet direction:(double)sign{
    UIView *source=sheet.presentingViewController.view,*current=sheet.view;
    if(!source.window||!current.window||sheet.transitionCoordinator||!AppWindow||!easeOn())return NO;
    cancelSideReturn();
    direction=sign;owner=sheet;
    // Capture both layers in normal tint and without our extra sheet shade.
    NSInteger savedTint=source.tintAdjustmentMode;
    if(savedTint!=1)source.tintAdjustmentMode=1;
    UIView *front=[current snapshotViewAfterScreenUpdates:NO];
    sheet->shade.hidden=YES;
    UIView *back=[source snapshotViewAfterScreenUpdates:YES];
    sheet->shade.hidden=NO;
    if(savedTint!=1)source.tintAdjustmentMode=savedTint;
    if(!front||!back)return NO;
    double w=W(AppWindow),h=H(AppWindow);
    CGPoint curTL=[current convertPoint:(CGPoint){0,0} toView:AppWindow];
    CGPoint curBR=[current convertPoint:(CGPoint){W(current),H(current)} toView:AppWindow];
    double curW=hi(1,fabs(curBR.x-curTL.x)),curH=hi(1,fabs(curBR.y-curTL.y));
    CGPoint srcTL=[source convertPoint:(CGPoint){0,0} toView:AppWindow];
    CGPoint srcBR=[source convertPoint:(CGPoint){W(source),H(source)} toView:AppWindow];
    double liveW=fabs(srcBR.x-srcTL.x),restW=hi(1,W(source)),restH=hi(1,H(source));
    BOOL nested=restH<h-1;
    double finalY=nested?hi(0,h-restH):0;
    startScale=(liveW>1&&liveW<restW-.5)?lo(1,liveW/restW):1;
    startCenter=(startScale<.999||fabs(srcTL.y-finalY)>.5)
        ?(CGPoint){(srcTL.x+srcBR.x)*.5,(srcTL.y+srcBR.y)*.5}
        :(CGPoint){w*.5,finalY+restH*.5};
    endCenter=(CGPoint){w*.5,finalY+restH*.5};
    endRadius=nested?inheritedCornerRadius(source,RZRadiusSheet):0;
    startRadius=nested?endRadius:(startScale<.999?inheritedCornerRadius(source,14):0);

    canvas=block(AppWindow,AppWindow.bounds,[UIColor blackColor],0);canvas.userInteractionEnabled=NO;
    if(nested){
        UIView *grand=sheet.presentingViewController.presentingViewController.view;
        UIView *under=grand.window?[grand snapshotViewAfterScreenUpdates:NO]:nil;
        if(under){
            CGPoint gTL=[grand convertPoint:(CGPoint){0,0} toView:AppWindow];
            CGPoint gBR=[grand convertPoint:(CGPoint){W(grand),H(grand)} toView:AppWindow];
            double gW=hi(1,fabs(gBR.x-gTL.x)),gH=hi(1,fabs(gBR.y-gTL.y));
            UIView *underWrap=wrapSnapshot(canvas,box(gTL.x,gTL.y,gW,gH),under,inheritedCornerRadius(grand,14),15,NO);
            block(underWrap,underWrap.bounds,alpha(semantic(RZScrim),.35),0).userInteractionEnabled=NO;
        }
    }
    backClip=block(canvas,box(0,finalY,restW,restH),CLEAR,0);
    backClip.clipsToBounds=YES;backClip.layer.cornerCurve=@"continuous";
    backClip.layer.maskedCorners=nested?3:15;
    back.frame=backClip.bounds;[backClip addSubview:back];
    veil=block(backClip,backClip.bounds,semantic(RZScrim),0);

    double frontRadius=inheritedCornerRadius(current,RZRadiusSheet);
    NSUInteger frontCorners=(curTL.y+curH<h-1)?15:3;
    frontHost=wrapSnapshot(canvas,box(curTL.x,curTL.y,curW,curH),front,frontRadius,frontCorners,YES);

    UIPanGestureRecognizer *catchPan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(catchReturn:)];
    catchPan.maximumNumberOfTouches=1;[canvas addGestureRecognizer:catchPan];
    activeSideReturn=self;
    [self move:0];return YES;
}
- (void)move:(double)fraction{
    amount=hi(0,lo(1,fraction));
    double covered=1-amount,w=W(canvas);
    RZPageDepth depth=pageDepth(covered,w,direction,YES);
    frontHost.transform=transform(0,1,direction*w*amount,0);
    double scale=1-(1-startScale)*covered;
    backClip.center=(CGPoint){endCenter.x+(startCenter.x-endCenter.x)*covered,
                              endCenter.y+(startCenter.y-endCenter.y)*covered};
    backClip.transform=transform(0,scale,0,0);
    roundView(backClip,endRadius+(startRadius-endRadius)*covered);
    veil.alpha=depth.darkness;
}
- (void)end:(RZPageSheet *)sheet close:(BOOL)close speed:(double)speed{
    tracking=NO;canvas.userInteractionEnabled=YES;
    double target=close?1:0;
    if(fabs(amount-target)<.001){[self finish:close];return;}
    double width=hi(1,W(canvas));
    glide=rzPageGlide(amount,target,speed/width,1,CACurrentMediaTime());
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
    [self finish:live&&!tracking&&glide.to==1];
}
- (void)dealloc{[clock invalidate];[canvas removeFromSuperview];}
@end
