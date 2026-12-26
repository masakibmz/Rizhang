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
    double end=present?.105:0;
    id<UIViewControllerTransitionCoordinator> coordinator=self.transitionCoordinator;
    BOOL scheduled=[coordinator animateAlongsideTransition:^(id<UIViewControllerTransitionCoordinatorContext> context){
        veil.alpha=end;
    } completion:^(id<UIViewControllerTransitionCoordinatorContext> context){
        veil.alpha=context.cancelled?(present?0:.105):end;
    }];
    if(!scheduled)veil.alpha=end;
}
- (void)viewWillAppear:(BOOL)animated{
    [super viewWillAppear:animated];
    UIView *back=self.presentingViewController.view;
    if(!shade&&back&&back!=self.view){
        shade=block(back,back.bounds,[UIColor blackColor],0);shade.userInteractionEnabled=NO;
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
    double direction,amount;
}
- (BOOL)begin:(RZPageSheet *)sheet direction:(double)sign;
- (void)move:(double)fraction;
- (void)end:(RZPageSheet *)sheet close:(BOOL)close speed:(double)speed;
@end
@implementation RZSideReturn
- (BOOL)begin:(RZPageSheet *)sheet direction:(double)sign{
    UIView *source=sheet.presentingViewController.view,*current=sheet.view;
    if(!source.window||!current.window||sheet.transitionCoordinator||!AppWindow||!easeOn())return NO;
    direction=sign;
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
    if(y>0){roundView(back,28);back.clipsToBounds=YES;}
    veil=block(canvas,canvas.bounds,[UIColor blackColor],0);
    front.frame=box(origin.x,origin.y,W(current),H(current));[canvas addSubview:front];
    roundView(front,30);front.layer.maskedCorners=3;front.clipsToBounds=YES;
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
    double travel=close?1-amount:amount;
    double time=hi(.135,lo(.31,.12+.23*travel));
    if(fabs(speed)>500)time=lo(time,hi(.11,1.7*W(canvas)*travel/fabs(speed)));
    canvas.userInteractionEnabled=YES;
    [UIView animateWithDuration:time delay:0 usingSpringWithDamping:.98 initialSpringVelocity:0 options:6 animations:^{
        [self move:close?1:0];
    } completion:^(BOOL ok){
        if(ok&&close&&sheet.presentingViewController&&!sheet.presentedViewController&&!sheet.modalInPresentation){
            [sheet dismissViewControllerAnimated:NO completion:^{[self->canvas removeFromSuperview];}];
        }else [self->canvas removeFromSuperview];
    }];
}
- (void)dealloc{[canvas removeFromSuperview];}
@end
