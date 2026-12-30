#pragma once
#import "RecordMotion.h"

// Present over the existing list, without stacking another system sheet.
// Keep UIKit's navigation bar, scroll view and edit/refund controllers.
@interface RZRecordFlight:UIViewController<RZRecordClosing,UIGestureRecognizerDelegate>{
 @public Detail *detail;
    __weak UIView *backPage;
    UIView *source[3];
    double sheetTop;
 @private UINavigationController *nav;
    UIView *dimmer,*moving[3],*originalAmount;
    CGPoint start[3],end[3];
    double ratio[3],sourceAlpha[3],progress,initial,goal,began,duration,grip;
    BOOL ready,down,interactive,exiting,offscreen,returning;
    CATransform3D idleDepth;
    RZPageGlide returnGlide;
    double releaseSpeed;
    CADisplayLink *clock;
}
@end
// A row's title is left-aligned and the amount is right-aligned. Use the
// actual text extents, not the centres of the two fixed-width columns.
static CGPoint elementPoint(UIView *v,UIView *host,double *size){
    double x=W(v)*.5;
    *size=W(v);
    if([v isKindOfClass:[UILabel class]]){
        UILabel *l=(UILabel *)v;
        double natural=hi(1,[l sizeThatFits:(CGSize){4096,H(l)}].width);
        double scale=hi(l.minimumScaleFactor,lo(1,W(l)/natural));
        double ink=lo(W(l),natural*scale);
        if(l.textAlignment==0)x=ink*.5;
        if(l.textAlignment==2)x=W(l)-ink*.5;
        *size=l.font.pointSize*scale;
    }
    return [v convertPoint:(CGPoint){x,H(v)*.5} toView:host];
}
static UILabel *recordCopy(UIView *host,UILabel *l){
    double w=hi(1,lo(W(l),[l sizeThatFits:(CGSize){4096,H(l)}].width+1));
    UILabel *copy=label(host,box(0,0,w,H(l)),l.text,l.font.pointSize,0,l.textColor,1);
    copy.font=l.font;copy.minimumScaleFactor=l.minimumScaleFactor;return copy;
}
@implementation RZRecordFlight
- (void)viewDidLoad{
    [super viewDidLoad];
    idleDepth=backPage.layer.sublayerTransform;
    self.view.backgroundColor=CLEAR;self.view.tintColor=ORANGE;self.view.tintAdjustmentMode=1;
    dimmer=block(self.view,self.view.bounds,semantic(RZScrim),0);dimmer.alpha=0;
    detail.flightOwner=self;
    nav=[[UINavigationController alloc]initWithRootViewController:detail];
    [self addChildViewController:nav];
    styleNavigation(nav);nav.view.alpha=0;nav.view.tintAdjustmentMode=1;
    roundView(nav.view,RZRadiusSheet);nav.view.layer.maskedCorners=3;nav.view.clipsToBounds=YES;
    [self.view addSubview:nav.view];[nav didMoveToParentViewController:self];
    UIPanGestureRecognizer *pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(returnPan:)];
    pan.delegate=self;[self.view addGestureRecognizer:pan];
    [detail.view layoutIfNeeded];
    [detail->scroll.panGestureRecognizer requireGestureRecognizerToFail:pan];
}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    double y=sheetTop>0?sheetTop:self.view.safeAreaInsets.top+8;
    dimmer.frame=self.view.bounds;
    nav.view.bounds=box(0,0,W(self.view),H(self.view)-y);
    nav.view.center=(CGPoint){W(self.view)*.5,y+H(nav.view)*.5};
    if(returning||moving[0])[self paint:progress];
}
- (UIView *)target:(long)i{return i==0?detail->mark:i==1?detail->nameLabel:detail->priceLabel;}
- (void)measure{
    backPage.layer.sublayerTransform=idleDepth;
    [self.view layoutIfNeeded];[nav.view layoutIfNeeded];[detail.view layoutIfNeeded];
    for(int i=0;i<3;i++){
        UIView *a=source[i],*b=[self target:i];double sourceSize=1,endSize=1;
        if(a.window||!ratio[i]){
           start[i]=elementPoint(a,self.view,&sourceSize);
           sourceAlpha[i]=a.alpha;
        }
        end[i]=elementPoint(b,self.view,&endSize);
        if(a.window||!ratio[i])ratio[i]=sourceSize/hi(1,endSize);
        // Recreate only the three actors after a return from editing
        // or a layout change. The source table stays in the hierarchy.
        [moving[i] removeFromSuperview];
        moving[i]=i?recordCopy(self.view,(UILabel *)b):tile(self.view,0,0,56,categoryOf(detail->record));
        moving[i].userInteractionEnabled=NO;
        a.alpha=0;b.alpha=0;
    }
    offscreen=end[0].y<nav.view.frame.origin.y+18;
    [originalAmount removeFromSuperview];originalAmount=nil;
    UILabel *price=(UILabel *)source[2];
    if(!EQ(price.text,detail->priceLabel.text))originalAmount=recordCopy(self.view,price);
}
- (void)reveal{
    for(int i=0;i<3;i++){
        source[i].alpha=sourceAlpha[i];[self target:i].alpha=1;
        [moving[i] removeFromSuperview];moving[i]=nil;
    }
    [originalAmount removeFromSuperview];originalAmount=nil;
}
- (void)paint:(double)p{
    progress=recordClamp(p);double t=progress;
    double w=W(self.view),h=H(nav.view);
    double y=H(self.view)-h;
    RZPageDepth depth=pageDepth(t,w,returning&&!down?1:0,easeOn());
    dimmer.alpha=depth.darkness;
    double x=depth.offset*(1-t);
    backPage.layer.sublayerTransform=(CATransform3D){depth.scale,0,0,0,0,depth.scale,0,0,0,0,1,0,x,6*t,0,1};
    if(returning){
        nav.view.alpha=1;
        nav.view.center=(CGPoint){w*.5+(down?0:w*(1-t)),y+h*.5+(down?h*(1-t):0)};
        return;
    }
    nav.view.alpha=recordClamp(t*1.82);
    nav.view.center=(CGPoint){w*.5,y+h*.5+26*(1-t)*(1-t)};
    double f=recordClamp((t-.23)/.77);
    detail->metaPanel.alpha=f;
    detail->metaPanel.transform=transform(0,1,0,recordFieldsOffset(start[2].y,end[2].y,t));
    double alpha=offscreen?recordClamp((1-t)*6):1;
    for(int i=0;i<3;i++){
        double s=ratio[i]+(1-ratio[i])*t;
        moving[i].center=recordPosition(start[i],end[i],t,i);
        moving[i].transform=(CGAffineTransform){s,0,0,s,0,0};
        moving[i].alpha=alpha;
    }
    // The compact row may show a sign or omit ¥. Blend the two formats at
    // the same position, rather than replacing the amount on the last frame.
    if(originalAmount){
        double mix=recordClamp((t-.16)/.31);
        double s=1+(1/hi(.08,ratio[2])-1)*t;
        originalAmount.center=moving[2].center;
        originalAmount.transform=(CGAffineTransform){s,0,0,s,0,0};
        originalAmount.alpha=alpha*(1-mix);moving[2].alpha=alpha*mix;
    }
}
- (void)complete{
    [clock invalidate];clock=nil;
    [self paint:goal];if(moving[0])[self reveal];
    returning=NO;
    if(goal<.5){
        backPage.layer.sublayerTransform=idleDepth;
        exiting=YES;
        [self dismissViewControllerAnimated:NO completion:nil];
    }else{
        nav.view.userInteractionEnabled=YES;
    }
}
- (void)advance:(CADisplayLink *)link{
    if(clock!=link)return;
    if(!self.view.window||!easeOn()){[self complete];return;}
    double k=recordClamp((link.targetTimestamp-began)/duration);
    if(k>=1){[self complete];return;}
    [self paint:returning?rzPageAt(returnGlide,link.targetTimestamp):initial+(goal-initial)*recordEase(k)];
}
- (void)driveTo:(double)to{
    if(exiting)return;
    if(!returning&&!moving[0])[self measure];
    initial=progress;goal=to;began=CACurrentMediaTime();
    duration=recordDuration(initial,goal);
    if(returning){
        double length=down?H(nav.view):W(nav.view);
        returnGlide=rzPageGlide(initial,goal,-releaseSpeed/hi(1,length),1,began);
        duration=returnGlide.duration;
    }
    nav.view.userInteractionEnabled=NO;
    if(!easeOn()||fabs(initial-to)<.001){[self complete];return;}
    [self paint:initial];
    if(!clock)clock=motionClock(self,@selector(advance:));
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(ready)return;
    ready=YES;
    [self driveTo:1];
}
- (void)viewDidDisappear:(BOOL)animated{
    [super viewDidDisappear:animated];
    if(clock||moving[0]||interactive||returning){
        [clock invalidate];clock=nil;
        [self paint:exiting||goal<.5?0:1];
        if(moving[0])[self reveal];
        nav.view.userInteractionEnabled=YES;
    }
    returning=interactive=NO;
    backPage.layer.sublayerTransform=idleDepth;
}
- (void)returnFromDetail{[self driveTo:0];}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)gesture{
    if(!ready||exiting||detail->deleting||self.presentedViewController||detail.presentedViewController)return NO;
    CGPoint v=[(UIPanGestureRecognizer *)gesture velocityInView:self.view];
    if(returning)return down?fabs(v.y)>fabs(v.x):rzAcross((CGPoint){0,0},v);
    double y=[gesture locationInView:self.view].y;
    down=v.y>fabs(v.x)&&(y<nav.view.frame.origin.y+78||detail->scroll.contentOffset.y<.5);
    return down||(v.x>0&&rzAcross((CGPoint){0,0},v));
}
- (void)returnPan:(UIPanGestureRecognizer *)pan{
    if(pan.state==1){
        [clock invalidate];clock=nil;
        // While the three row elements are in flight, reverse that same
        // path instead of swapping in an opaque, fully laid-out sheet.
        grip=progress;interactive=YES;returning=!moving[0];
    }
    if(!interactive)return;
    CGPoint delta=[pan translationInView:self.view];
    double length=down?H(nav.view):W(nav.view);
    [self paint:sheetTravel(grip,down?delta.y:delta.x,length)];
    if(pan.state<3)return;
    interactive=NO;
    CGPoint velocity=[pan velocityInView:self.view];
    releaseSpeed=down?velocity.y:velocity.x;
    BOOL back=pan.state==3&&(down?sheetShouldClose(progress,releaseSpeed,length):
        rzPageIntent((1-progress)*length,releaseSpeed,length)!=0);
    if(back)feedback();
    [self driveTo:back?0:1];
}
@end
static void openDetailFrom(UIViewController *vc,NSDictionary *record,UIView *icon,UILabel *title,UILabel *amount){
    if(vc.presentedViewController)return;
    if(!icon.window||!title.window||!amount.window||!easeOn()){openDetail(vc,record);return;}
    RZRecordFlight *flight=[RZRecordFlight new];
    flight->backPage=vc.view;
    flight->detail=[Detail new];flight->detail->record=record;
    if([vc isKindOfClass:[LedgerScreen class]])flight->detail.originPage=(LedgerScreen *)vc;
    flight->source[0]=icon;flight->source[1]=title;flight->source[2]=amount;
    UIView *sheet=vc.navigationController.view;
    if(sheet.window)flight->sheetTop=[sheet convertPoint:(CGPoint){0,0} toView:AppWindow].y;
    flight.modalPresentationStyle=5; // UIModalPresentationOverFullScreen
    [vc.view endEditing:YES];
    [vc presentViewController:flight animated:NO completion:nil];
}
