#pragma once
// The two tabs lend their live lists to the animation. Rows keep their
// original views and their scroll offsets, including on a cancelled pinch.
@interface RZFlyingIcon:NSObject {
 @public UIView *icon,*parent;
    CGPoint home,start;
}
@end
@implementation RZFlyingIcon @end
@interface RZDayFlight:UIView{
 @public
    NSInteger origin,destination;
    NSString *targetDate;
    double progress,pinchStart;
    BOOL pinching;
 @private
    LedgerHome *daily,*calendar;
    UIScrollView *lines,*grid;
    CGRect dayFrame,monthFrame;
    CGPoint anchor;
    NSMutableArray *icons;
    CADisplayLink *clock;
    double began,duration,initial;
}
- (void)endFlight;
- (void)grab;
@end
static RZDayFlight *dayFlight;
@implementation RZDayFlight
- (CGAffineTransform)zoom:(double)s{
    return (CGAffineTransform){s,0,0,s,(anchor.x-W(self)*.5)*(1-s),(anchor.y-H(self)*.5)*(1-s)};
}
- (void)paint:(double)q{
    progress=q;
    lines.alpha=unitRZ(1-q*1.85);lines.transform=[self zoom:1-.32*q];
    grid.alpha=unitRZ((q-.24)*1.39);grid.transform=[self zoom:1+.9*(1-q)*(1-q)];
    long i=0;
    for(RZFlyingIcon *token in icons){
        double f=unitRZ(q*(1+i*.015)),s=interpolate(1,18/W(token->icon),f);
        double dx=icons.count>1?(i?5:-5):0;
        token->icon.transform=(CGAffineTransform){s,0,0,s,0,0};
        token->icon.center=(CGPoint){interpolate(token->start.x,anchor.x+dx,f),interpolate(token->start.y,anchor.y,f)};
        token->icon.alpha=unitRZ((1-f)*5);i++;
    }
}
- (void)installDay:(LedgerHome *)day month:(LedgerHome *)month{
    daily=day;calendar=month;lines=day->page.list;grid=month->page.list;
    dayFrame=lines.frame;monthFrame=grid.frame;
    self.backgroundColor=plain();self.clipsToBounds=YES;self.userInteractionEnabled=NO;
    [Tabs.view addSubview:self];
    [self addSubview:grid];[self addSubview:lines];
    grid.frame=self.bounds;lines.frame=self.bounds;
    UIButton *cell=month->page.cells[targetDate];
    double cy=cell.center.y;
    UIScrollView *dates=month->page.calendarGrid;
    if(cy<dates.contentOffset.y+H(cell)*.5)placeScroll(dates,cy-H(cell)*.5-2);
    else if(cy>dates.contentOffset.y+H(dates)-H(cell)*.5)placeScroll(dates,cy+H(cell)*.5+2-H(dates));
    anchor=[cell convertPoint:(CGPoint){W(cell)*.5,month->page.calendarIconY} toView:self];
    icons=[NSMutableArray new];
    for(UIView *icon in daily->page.rowIcons){
        double top=icon.superview.frame.origin.y-lines.contentOffset.y;
        if(top>H(self))break;
        if(top+H(icon.superview)<0)continue;
        CGPoint start=[icon.superview convertPoint:icon.center toView:self];
        if(start.y<0||start.y>H(self))continue;
        RZFlyingIcon *token=[RZFlyingIcon new];
        token->icon=icon;token->parent=icon.superview;
        token->home=icon.center;token->start=start;
        [icons addObject:token];[self addSubview:icon];
    }
    // Composite only the two clipped viewports. The moving icons stay
    // independent, so neither viewport's pixels change during a pinch.
    lines.clipsToBounds=grid.clipsToBounds=YES;
    lines.layer.rasterizationScale=grid.layer.rasterizationScale=[UIScreen mainScreen].scale;
    lines.layer.shouldRasterize=grid.layer.shouldRasterize=YES;
    [self paint:origin];
}
- (void)endFlight{
    [clock invalidate];clock=nil;
    lines.layer.shouldRasterize=grid.layer.shouldRasterize=NO;
    for(RZFlyingIcon *token in icons){
        UIView *icon=token->icon;icon.transform=transform(0,1,0,0);icon.alpha=1;
        [token->parent addSubview:icon];icon.center=token->home;
    }
    lines.transform=grid.transform=transform(0,1,0,0);lines.alpha=grid.alpha=1;
    if(daily->page.list==lines){lines.frame=dayFrame;[daily->page addSubview:lines];}
    if(calendar->page.list==grid){grid.frame=monthFrame;[calendar->page addSubview:grid];}
    [self removeFromSuperview];
    if(dayFlight==self)dayFlight=nil;
}
- (void)grab{
    [clock invalidate];clock=nil;
    pinching=YES;pinchStart=progress;
}
- (void)step:(CADisplayLink *)link{
    if(clock!=link)return;
    if(!easeOn()){[self endFlight];return;}
    if(!began)began=link.timestamp;
    double k=unitRZ((link.targetTimestamp-began)/duration);
    [self paint:interpolate(initial,destination,rzEaseOut(k))];
    if(k>=1||!self.window)[self endFlight];
}
- (void)settle:(NSInteger)target{
    pinching=NO;destination=target;
    initial=progress;began=0;
    duration=hi(MotionSpec.fade,fabs(target-initial)*MotionSpec.period);
    if(!easeOn()||fabs(initial-target)<.001){[self endFlight];return;}
    if(!clock)clock=motionClock(self,@selector(step:));
}
@end

static void prepareLedgerEndpoint(NSInteger from,NSString *date){
    LedgerHome *day=screens[0],*month=screens[1];
    LedgerHome *source=screens[from],*target=screens[1-from];
    // Prepare the other endpoint using the same safe area before UIKit
    // mounts it. This also handles the very first switch after launch.
    UIView *targetView=target.view;
    NSString *saved=Day;
    BOOL dirty=target->width!=source->width||target->height!=source->height||
       target->top!=source->top||target->bottom!=source->bottom||
       target->generation!=Generation||!target->page.list;
    if(!from&&!dirty&&month->page.cells[date]){
        [month selectCalendarDate:date entry:day->savedID];return;
    }
    if(!EQ(target->lastDay,date))dirty=YES;
    if(from&&day->filter!=-1){day->filter=-1;dirty=YES;}
    if(!from&&day->page.displayed.count){
        month->savedDay=prefix(date,7);month->savedID=day->savedID;
    }
    if(dirty){
        Day=date;
        targetView.frame=source.view.bounds;
        target->width=source->width;target->height=source->height;
        target->top=source->top;target->bottom=source->bottom;
        target->scroll.frame=source.view.bounds;[target reload];
        Day=saved;
    }
}
static void beginDayFlight(NSInteger from,NSString *date,BOOL pinch){
    if(pinch&&dayFlight&&easeOn()&&EQ(dayFlight->targetDate,date)){
        [dayFlight grab];return;
    }
    if(dayFlight)[dayFlight endFlight];
    if(!easeOn())return;
    LedgerHome *day=screens[0],*month=screens[1],*source=screens[from];
    if(!source->page.list||!source->page.list.window)return;
    prepareLedgerEndpoint(from,date);
    if(!month->page.cells[date]||!day->page.list)return;
    dayFlight=[[RZDayFlight alloc]initWithFrame:source->page.list.frame];
    dayFlight->origin=from;dayFlight->destination=1-from;
    dayFlight->targetDate=date;dayFlight->pinching=pinch;dayFlight->pinchStart=from;
    [dayFlight installDay:day month:month];
}
static void ledgerTabWillChange(NSInteger to){
    NSInteger from=Tabs.selectedIndex;
    if(to==from)return;
    if(from<2)[(LedgerHome *)screens[from] finishPaging];
    if(from>1||to>1){[dayFlight endFlight];return;}
    if(dayFlight&&dayFlight->destination==to)return;
    if(!dayFlight)beginDayFlight(from,Day,NO);
    [dayFlight settle:to];
}
static void openLedgerDay(NSString *date){
    if(!date.length)return;
    beginDayFlight(1,date,NO);
    Day=date;[(LedgerHome *)screens[0] view];
    LedgerHome *home=screens[0];
    if(home->filter!=-1){home->filter=-1;[home reload];}
    [dayFlight settle:0];Tabs.selectedIndex=0;feedback();
}
static NSString *pinchDate;
static void pinchLedger(UIPinchGestureRecognizer *g,BOOL month){
    if(g.state==1){
        pinchDate=Day;
        if(month){
           LedgerHome *calendar=screens[1];CGPoint pt=[g locationInView:calendar->page.calendarGrid];
           double nearest=1e12;
           for(NSString *date in calendar->page.cells){
               UIButton *cell=calendar->page.cells[date];
               double x=pt.x-cell.center.x,y=pt.y-cell.center.y;
               if(x*x+y*y<nearest){nearest=x*x+y*y;pinchDate=date;}
           }
        }
        beginDayFlight(month,pinchDate,YES);
    }
    double start=dayFlight&&dayFlight->pinching?dayFlight->pinchStart:month;
    double q=unitRZ(start+(1-g.scale)*(month?1.95:2.2));
    if(dayFlight&&dayFlight->pinching)[dayFlight paint:q];
    if(g.state<3)return;
    BOOL change=g.state==3&&fabs(q-month)>.35;
    long target=change?!month:month;
    if(change){Day=pinchDate?:Day;feedback();}
    [dayFlight settle:target];
    if(change)Tabs.selectedIndex=target;
    pinchDate=nil;
}
