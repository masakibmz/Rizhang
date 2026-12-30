#pragma once
#import "Kit.h"
#import "ReelMotion.h"
#import "../tests/ReelTrace.h"
// Fixed viewport and a bounded window of prebound tickets.
@interface RZPaper:RZPressButton
@property NSInteger slot;
@property(strong) UILabel *ordinal,*account,*time,*kind,*note;
@property(strong) UIImageView *accountIcon,*categoryIcon;
@property(strong) UIView *paper;
@property(strong) UILabel *caption;
@property(strong) UILabel *amount;
@property(strong) UIView *badge;
@end
@implementation RZPaper @end
static void accountAndNote(UILabel *account,UILabel *note,CGRect frame,NSString *value,NSString *memo){
    account.text=value;note.hidden=!memo.length;
    note.text=memo.length?F(@" · %@",memo):nil;
    double room=frame.size.width,h=frame.size.height;
    double accountW=accountWithNoteWidth(room,[account sizeThatFits:(CGSize){4096,h}].width+1,
                                         memo.length?[note sizeThatFits:(CGSize){4096,h}].width+1:0);
    account.frame=box(frame.origin.x,frame.origin.y,accountW,h);
    note.frame=box(frame.origin.x+accountW,frame.origin.y,room-accountW,h);
    account.minimumScaleFactor=.78;note.adjustsFontSizeToFitWidth=NO;note.lineBreakMode=4;
}
// Reuse the same outline for the paper mask and its shadow. A perforated
// stub, two scoops and a torn bottom edge remain fixed as the reel moves.
static UIBezierPath *receiptOutline(double w,double h){
    double y=h*.705,r=lo(8,h*.059),corner=5;
    UIBezierPath *path=[UIBezierPath bezierPath];
    [path moveToPoint:(CGPoint){corner,0}];[path addLineToPoint:(CGPoint){w-corner,0}];
    [path addQuadCurveToPoint:(CGPoint){w,corner} controlPoint:(CGPoint){w,0}];
    [path addLineToPoint:(CGPoint){w,y-r}];
    [path addArcWithCenter:(CGPoint){w,y} radius:r startAngle:-1.57079632679 endAngle:-4.71238898038 clockwise:NO];
    [path addLineToPoint:(CGPoint){w,h-3}];
    long teeth=(long)round(w/8.5);double step=w/teeth;
    for(long i=0;i<teeth;i++){
        [path addLineToPoint:(CGPoint){w-(i+.5)*step,h-6.5}];
        [path addLineToPoint:(CGPoint){w-(i+1)*step,h-3}];
    }
    [path addLineToPoint:(CGPoint){0,y+r}];
    [path addArcWithCenter:(CGPoint){0,y} radius:r startAngle:1.57079632679 endAngle:-1.57079632679 clockwise:NO];
    [path addLineToPoint:(CGPoint){0,corner}];
    [path addQuadCurveToPoint:(CGPoint){corner,0} controlPoint:(CGPoint){0,0}];
    [path closePath];return path;
}
// A contact anywhere on a receipt, including its printed margins, belongs
// to the same surface. The buttons remain available to accessibility.
@protocol RZReelInput
- (void)reelTouch:(UITouch *)touch phase:(NSInteger)phase;
@end
@interface RZReelView:UIView{
    UITouch *finger;
}
@property(weak) id<RZReelInput> owner;
@end
@implementation RZReelView
- (UIView *)hitTest:(CGPoint)p withEvent:(UIEvent *)event{
    UIView *v=[super hitTest:p withEvent:event];
    return v&&self.owner?self:v;
}
- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event{
    if(finger||touches.count!=1){
        if(finger)[self.owner reelTouch:finger phase:3];
        finger=nil;return;
    }
    finger=touches.anyObject;[self.owner reelTouch:finger phase:0];
}
- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)event{
    if(finger&&[touches containsObject:finger])[self.owner reelTouch:finger phase:1];
}
- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)event{
    if(!finger||![touches containsObject:finger])return;
    UITouch *ended=finger;finger=nil;[self.owner reelTouch:ended phase:2];
}
- (void)touchesCancelled:(NSSet *)touches withEvent:(UIEvent *)event{
    if(finger)[self.owner reelTouch:finger phase:3];
    finger=nil;
}
@end
static NSArray *ledgerFilters(void){return @[@"全部",@"支出",@"收入",@"转账",@"还款",@"退款",@"报销",@"待报销"];}
static void toggleLedgerCalendar(void);
static void openLedgerDay(NSString *date);
static void pinchLedger(UIPinchGestureRecognizer *gesture,BOOL month);
// A day/month owns its real UIKit views, reel selection and scroll position.
// The controller is always the target of buttons, even on prefetched pages.
@interface RZPeriodPanel:UIView {
@public RZPaper *papers[RZReelCapacity];
}
@property(copy) NSString *date;
@property(strong) RZPageTitle *heading;
@property(strong) NSMutableArray *rowIcons,*rowRules;
@property(strong) NSMutableDictionary *cells,*dayNumbers;
@property(strong) NSArray *records,*displayed;
@property(strong) RZReelView *wheel;
@property(strong) UIScrollView *list,*calendarGrid;
@property double calendarIconY;
@property(strong) UIView *currentMark;
@property long selected,markedRow,frontSlot;
@property double reelOffset;
@end
@implementation RZPeriodPanel @end

@interface LedgerHome:LedgerScreen<RZReelInput,UIGestureRecognizerDelegate>{
 @public
    BOOL month;
    RZPeriodPanel *page;
    double step,drumHeight;
    long filter;
    NSString *savedDay,*savedID;
    BOOL building;
    RZReelTrace *trace;
    CADisplayLink *reelClock;
    RZReelDrag drag;
    RZReelGlide glide;
    BOOL trackingReel,elastic,reelLandingPending;
    __weak RZPaper *pressedPaper;
    long reelOrigin;
    double lastInteraction;
    NSMutableDictionary *iconCache;
    UIPanGestureRecognizer *datePan;
    RZPeriodPanel *earlier,*later,*incoming;
    CADisplayLink *pageClock;
    RZPageGlide pageGlide;
    double pageX,gripX;
    NSInteger pageDirection,warmToken,calendarMode;
    BOOL paging,calendarIcons;
}
- (RZPeriodPanel *)buildDate:(NSString *)date heading:(RZPageTitle *)heading;
- (void)finishPaging;
- (void)calendar;
- (BOOL)monthly;
- (void)placeReel:(double)offset;
- (void)cancelReel;
@end
@implementation LedgerHome
- (BOOL)monthly{return NO;}
- (void)viewDidLoad{
 [super viewDidLoad];month=[self monthly];filter=-1;self.title=@"账单";
 if(month&&!Demo){
    calendarIcons=[[NSUserDefaults standardUserDefaults] integerForKey:@"RZCalendarIcons"]==1;
    NSInteger saved=[[NSUserDefaults standardUserDefaults] integerForKey:@"RZCalendarAmounts"];
    if(saved>=RZCalendarBoth&&saved<=RZCalendarIn)calendarMode=saved;
 }
 scroll.scrollEnabled=scroll.bounces=scroll.alwaysBounceVertical=NO;
 datePan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(swipe:)];
 datePan.delegate=self;datePan.maximumNumberOfTouches=1;[self.view addGestureRecognizer:datePan];
 UIPinchGestureRecognizer *zoom=[[UIPinchGestureRecognizer alloc]initWithTarget:self action:@selector(pinch:)];
 [self.view addGestureRecognizer:zoom];
}
- (void)viewDidAppear:(BOOL)animated{
 [super viewDidAppear:animated];[self scheduleNeighbours];
}
- (void)viewDidDisappear:(BOOL)animated{
 [super viewDidDisappear:animated];[self finishPaging];[self cancelReel];
 warmToken++;earlier=later=nil;
}
- (void)rememberSelection{
 savedDay=month?prefix(page.date,7):page.date;
 savedID=page.displayed.count?page.displayed[page.selected][@"id"]:nil;
}
- (void)scheduleNeighbours{
 if(!page||!easeOn()||(earlier&&later))return;
 [self performSelector:@selector(warmNeighbour:) withObject:@(++warmToken) afterDelay:.12];
}
- (void)warmNeighbour:(NSNumber *)token{
 if(N(token)!=warmToken||!page.window||generation!=Generation||self.presentedViewController||
    !EQ(lastDay,Day)||!easeOn()||paging||pageClock)return;
 // Only build one surface per idle pass. Never do so while the user is
 // scrolling bills, dismissing a sheet, or pinching between views.
 UIScrollView *visible=page.calendarGrid?:page.list;
 if(page.list.superview!=page||trackingReel||reelClock||visible.tracking||visible.dragging||
    visible.decelerating||CACurrentMediaTime()-lastInteraction<.13){
    [self scheduleNeighbours];return;
 }
 if(!earlier)earlier=[self buildDate:shift(page.date,-1,month) heading:nil];
 else if(!later)later=[self buildDate:shift(page.date,1,month) heading:nil];
 [self scheduleNeighbours];
}
- (void)removeIncoming{
 [incoming.heading removeFromSuperview];[incoming removeFromSuperview];
 incoming=nil;pageDirection=0;
}
- (void)abandonPaging{
 warmToken++;[pageClock invalidate];pageClock=nil;paging=NO;
 [self removeIncoming];earlier=later=nil;pageX=gripX=0;
}
- (void)prepareDirection:(NSInteger)direction date:(NSString *)target{
 if(direction==pageDirection&&incoming)return;
 [self removeIncoming];
 pageDirection=direction;
 RZPeriodPanel *cached=direction<0?earlier:later;
 if(target&&(!cached||!EQ(target,cached.date))){
    // A jump to today may span many pages. If the user catches and
    // cancels it, the next swipe still gets the immediate neighbour.
    cached=[self buildDate:target heading:nil];
 }else if(!cached){
    cached=[self buildDate:shift(page.date,direction,month) heading:nil];
    if(direction<0)earlier=cached;else later=cached;
 }
 incoming=cached;
 incoming.userInteractionEnabled=NO;incoming.heading.userInteractionEnabled=NO;
 [scroll addSubview:incoming];[pageHeader->titleClip addSubview:incoming.heading];
}
- (void)positionPage:(RZPeriodPanel *)surface at:(double)x{
 surface.transform=transform(0,1,x,0);
 // Only the left title travels, inside its own clipped viewport.
 surface.heading.transform=transform(0,1,x*W(surface.heading)/width,0);
}
- (void)paintPaging:(double)x{
 pageX=rzPageOffset(x,width);
 NSInteger n=pageX<0?1:pageX>0?-1:0;
 if(n&&n!=pageDirection)[self prepareDirection:n date:nil];
 [self positionPage:page at:pageX];
 if(incoming)[self positionPage:incoming at:pageX+pageDirection*width];
}
- (void)landPaging:(BOOL)commit{
 [pageClock invalidate];pageClock=nil;paging=NO;
 if(commit&&incoming){
    RZPeriodPanel *prior=page;
    [prior.heading removeFromSuperview];[prior removeFromSuperview];
    page=incoming;pageHeader->heading=page.heading;
    // Preserve the last page for an immediate reverse without rebuilding it.
    BOOL adjacent=EQ(prefix(shift(prior.date,pageDirection,month),month?7:10),prefix(page.date,month?7:10));
    earlier=adjacent&&pageDirection>0?prior:nil;
    later=adjacent&&pageDirection<0?prior:nil;
    incoming=nil;pageDirection=0;
    Day=page.date;lastDay=Day;[self rememberSelection];feedback();
 }else [self removeIncoming];
 pageX=gripX=0;[self positionPage:page at:0];
 page.userInteractionEnabled=YES;page.heading.userInteractionEnabled=YES;
 lastInteraction=CACurrentMediaTime();[self scheduleNeighbours];
}
- (void)finishPaging{
 if(!pageClock&&!paging)return;
 BOOL commit=pageClock?pageGlide.to!=0:fabs(pageX)>width*.5;
 [self landPaging:commit&&EQ(lastDay,Day)&&generation==Generation];
}
- (void)advancePaging:(CADisplayLink *)link{
 if(link!=pageClock)return;
 if(!page.window||!easeOn()||link.targetTimestamp>=pageGlide.began+pageGlide.duration){
    [self finishPaging];return;
 }
 [self paintPaging:rzPageAt(pageGlide,link.targetTimestamp)];
}
- (void)settlePage:(NSInteger)n speed:(double)v{
 paging=NO;
 double target=-n*width;
 if(!easeOn()||fabs(pageX-target)<.35){[self landPaging:n!=0];return;}
 page.userInteractionEnabled=NO;page.heading.userInteractionEnabled=NO;
 pageGlide=rzPageGlide(pageX,target,v,width,CACurrentMediaTime());
 pageClock=motionClock(self,@selector(advancePaging:));
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldReceiveTouch:(UITouch *)touch{
 if(gesture!=datePan)return YES;
 lastInteraction=CACurrentMediaTime();
 return page&&page.list.superview==page&&![touch.view isDescendantOfView:pageHeader];
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)gesture{
 if(gesture!=datePan)return YES;
 if(trackingReel&&drag.moved)return NO;
 return rzAcross([datePan translationInView:self.view],[datePan velocityInView:self.view]);
}
- (void)pinch:(UIPinchGestureRecognizer *)g{
 if(g.state==1){[self finishPaging];[self cancelReel];}
 pinchLedger(g,month);
}
- (void)swipe:(UIPanGestureRecognizer *)g{
 if(g.state==1){
    [self cancelReel];warmToken++;
    if(pageClock){
        // Catch the presentation exactly where it is, in either direction.
        [pageClock invalidate];pageClock=nil;
        if(incoming&&fabs(pageX)>width*.5){
            double carry=pageX+pageDirection*width;
            [self landPaging:YES];[self paintPaging:carry];
        }
    }
    gripX=pageX;paging=YES;
 }
 if(!paging)return;
 double x=gripX+[g translationInView:self.view].x;
 if(easeOn())[self paintPaging:x];
 if(g.state<=2)return;
 double v=[g velocityInView:self.view].x;
 NSInteger n=g.state==3?rzPageIntent(x,v,width):0;
 if(n&&pageDirection!=n)[self prepareDirection:n date:nil];
 [self settlePage:n speed:v];
}
- (void)move:(UIButton *)sender{
 // Opposite arrows can turn around while the old page is still in flight.
 if(pageClock&&pageGlide.to&&sender.tag&&sender.tag==-pageDirection){
    [pageClock invalidate];pageClock=nil;[self settlePage:0 speed:0];return;
 }
 [self finishPaging];[self cancelReel];
 NSString *target=sender.tag?shift(Day,sender.tag,YES):today();
 if(EQ(target,Day))return;
 if(month&&EQ(prefix(Day,7),prefix(target,7))){
    Day=target;[self selectCalendarDate:target entry:nil];feedback();return;
 }
 NSInteger n=[target compare:Day]<0?-1:1;
 [self prepareDirection:n date:target];[self paintPaging:0];
 [self settlePage:n speed:0];
}
- (void)toggleCalendar{
 [self finishPaging];[self cancelReel];toggleLedgerCalendar();
}
- (void)day:(UIButton *)sender{openLedgerDay(sender.accessibilityLabel);}
- (void)privacy{
    if(!setAmountsHidden(!Hidden)){notice(self,@"金额显示设置未保存",ReadError?:@"请检查本机剩余空间。");return;}
    [self reload];
}
- (void)add{openEntry(self,nil);}
- (void)allHere{
    NSString *period=month?prefix(page.date,7):page.date;
    NSString *kind=!month&&filter>=0?ledgerFilters()[filter+1]:nil;
    openFilteredList(self,page.displayed,month?@"本月明细":dayName(Day),^BOOL(NSDictionary *row){
        return matchesListPeriod(row,period,kind);
    });
}
- (void)selectFilter:(NSInteger)index{
 if(index==filter)return;
 [self finishPaging];filter=index;[self reload];appear(page.list,RZSpaceS);feedback();
}
- (void)clearFilter{[self selectFilter:-1];}
- (void)draw{
 [self abandonPaging];
 page.wheel.owner=nil;
 [reelClock invalidate];reelClock=nil;trackingReel=NO;trace=nil;
 if(!month&&lastSavedRecord){savedDay=Day;savedID=lastSavedRecord;lastSavedRecord=nil;filter=-1;}
 elastic=easeOn();iconCache=[NSMutableDictionary new];
 [self showHeader:month?RZCalendarHeader:RZDayTab title:nil];
 page=[self buildDate:Day heading:pageHeader->heading];
 [scroll addSubview:page];
 [self rememberSelection];
 scroll.contentSize=(CGSize){width,height};
 if(Demo&&!month&&[Review hasSuffix:@"-reelinput"]){
    trace=[RZReelTrace new];
    trace->label=label(pageHeader,box(12,2,width-136,50),@"上下滑动测试票据",14,.32,INK,1);
    trace->label.numberOfLines=2;trace->label.backgroundColor=plain();
 }
 [self scheduleNeighbours];
}
- (RZPeriodPanel *)buildDate:(NSString *)date heading:(RZPageTitle *)heading{
 RZPeriodPanel *active=page;
 building=YES;page=[[RZPeriodPanel alloc]initWithFrame:box(0,0,width,height)];
 page.date=date;page.clipsToBounds=YES;
 page.heading=heading?:[[RZPageTitle alloc]initForTab:month?RZCalendarHeader:RZDayTab width:width date:date owner:self];
 NSString *ym=prefix(date,7);
 NSString *title=month?F(@"%@年%ld月",prefix(date,4),N(piece(date,5,2))):F(@"%ld月%ld日",N(piece(date,5,2)),N(piece(date,8,2)));
 [page.heading displayTitle:title];
 page.records=rowsFor(month?ym:date);page.displayed=page.records;
 if(!month&&filter>=0){
    NSMutableArray *filtered=[NSMutableArray new];
    NSString *type=ledgerFilters()[filter+1];
    for(NSDictionary *r in page.records)if(EQ(type,@"待报销")?pendingReimbursement(r):EQ(r[@"type"],type))[filtered addObject:r];
    page.displayed=filtered;
 }
 double y=top+RZPageTop;
 RZBillLayout layout=billLayout(width,height,top,bottom);
 drumHeight=layout.reel;step=drumHeight*.407;
 page.wheel=[[RZReelView alloc]initWithFrame:box(0,y,width,drumHeight)];
 page.wheel.clipsToBounds=YES;page.wheel.multipleTouchEnabled=YES;
 page.reelOffset=0;
 page.frontSlot=-100;
 [page addSubview:page.wheel];
 NSString *period=month?ym:date;
 page.selected=0;
 if(EQ(savedDay,period)&&savedID)for(long j=0;j<page.displayed.count;j++)if(EQ(page.displayed[j][@"id"],savedID)){page.selected=j;break;}
 if(page.displayed.count){
    page.wheel.owner=self;
    for(long j=0;j<RZReelCapacity&&j<page.displayed.count;j++){
       RZPaper *paper=[[RZPaper alloc]initWithFrame:box(RZInset,0,width-2*RZInset,step)];
       paper.tag=paper.slot=-1;paper.hidden=YES;page->papers[j]=paper;
       [self makePaper:paper];[page.wheel addSubview:paper];
    }
    [self placeReel:step*page.selected];
 }else{
    BOOL filtered=!month&&filter>=0;
    NSString *title=filtered?@"没有符合条件的账单":month?@"本月还没有账单":EQ(date,today())?@"今天还没有账单":@"这一天没有账单";
    NSString *hint=filtered?@"清除筛选，查看当天全部明细":!ROWS.count?@"先记一笔收支，或导入已有记录":@"记账时可以选择交易日期";
    // Keep the same perforation and paper stock on an empty date.
    double paperW=width-2*RZInset,paperH=drumHeight-12;
    UIView *leaf=block(page.wheel,box(RZInset,6,paperW,paperH),CLEAR,0);
    UIBezierPath *outline=receiptOutline(paperW,paperH);
    shade(leaf,7,2,dark?.18:.08);leaf.layer.shadowPath=outline.CGPath;
    UIView *stock=block(leaf,leaf.bounds,semantic(RZReceipt),0);
    CAShapeLayer *mask=[CAShapeLayer layer];mask.frame=stock.bounds;mask.path=outline.CGPath;
    mask.fillColor=[UIColor blackColor].CGColor;stock.layer.mask=mask;
    UIButton *primary=emptyState(leaf,leaf.bounds,@"receipt",title,hint,
        filtered?@"清除筛选":@"记一笔",self,filtered?@selector(clearFilter):@selector(add));
    if(!filtered&&!ROWS.count){
        double y=primary.frame.origin.y,w=W(primary);
        primary.frame=box(paperW*.5-w-RZSpaceXS,y,w,RZAction);
        button(primary.superview,box(paperW*.5+RZSpaceXS,y,w,RZAction),@"从钱迹导入",ORANGE,RZTypeValue,self,@selector(startImport),0);
    }
 }
 Totals t0=sum(page.records,nil);
 RZPeriodChange delta=month?periodChange(ym,t0,page.records.count>0):(RZPeriodChange){0};
 double h=layout.summaryH,split=layout.split,pad=width<360?12:RZInset;
 UIView *summary=block(page,box(RZInset,layout.summaryY,width-2*RZInset,h),PAPER,RZRadiusCard);
 block(summary,box(split,(h-28)*.5,RZStroke,28),hairlineColor(),0).userInteractionEnabled=NO;
 for(int k=0;k<2;k++){
    double x=pad+k*split,w=(k?layout.eyeX:split)-x-RZSpaceXS;
    NSString *name=month?(k?@"月收入":@"月支出"):EQ(date,today())?(k?@"今日收入":@"今日支出"):(k?@"收入":@"支出");
    UIView *caption=block(summary,box(x,h*.5-22,w,20),CLEAR,0);
    metricCaption(caption,name,k?delta.in:delta.out,delta.available,NO,NO);
    amountLabel(summary,box(x,h*.5-2,w,25),money(k?t0.in:t0.out),RZTypeSection,RZBold,receiptTint(k),0);
 }
 UIButton *eye=tap(summary,box(layout.eyeX,(h-RZAction)*.5,RZAction,RZAction),Hidden?@"显示金额":@"隐藏金额",self,@selector(privacy),0);
 glyph(eye,eye.bounds,Hidden?@"eye.slash":@"eye",17,MUTED);
 RZHomeList area=homeListLayout(height,layout.listY,bottom);
 page.list=[[RZButtonScroll alloc]initWithFrame:box(0,area.y,width,area.height)];
 boundScroll(page.list);surfaceStyle(page.list,RZSectionRadius);page.list.layer.maskedCorners=3;
 // A one-point overlap keeps fractional layout coordinates from exposing a hairline.
 block(page,box(0,area.underlayY,width,height-area.underlayY),page.list.backgroundColor,0).userInteractionEnabled=NO;
 if(!month)[page.list.panGestureRecognizer requireGestureRecognizerToFail:datePan];
 [page addSubview:page.list];
 if(month)[self calendar];else [self timeline];
 RZPeriodPanel *built=page;page=active;building=NO;
 return built;
}
- (void)startImport{openImport(self);}
- (void)makePaper:(RZPaper *)b{
 double w=width-2*RZInset,h=drumHeight*.649;
 UIView *leaf=block(b,box(0,(step-h)/2,w,h),CLEAR,0);b.paper=leaf;
 UIBezierPath *outline=receiptOutline(w,h);
 shade(leaf,RZCardShadow.blur,RZCardShadow.dy,dark?.22:.11);leaf.layer.shadowPath=outline.CGPath;leaf.userInteractionEnabled=NO;
 // Only this static paper backing is cached. The amount, icon and name
 // continue to transform independently and are not snapshots.
 leaf.layer.rasterizationScale=[UIScreen mainScreen].scale;
 leaf.layer.shouldRasterize=YES;
 UIView *p=block(leaf,leaf.bounds,semantic(RZReceipt),0);
 b.pressSurface=p;
 CAShapeLayer *mask=[CAShapeLayer layer];mask.frame=p.bounds;mask.path=outline.CGPath;
 mask.fillColor=[UIColor blackColor].CGColor;p.layer.mask=mask;
 block(p,box(0,h*.705,w,h*.295),alpha(ORANGE,dark?.072:.042),0);
 UIImageView *grain=picture(p,p.bounds,[UIImage imageNamed:@"grain"],0);grain.alpha=dark?.13:.22;
 glyph(p,box(18,6,21,h*.2),@"sunrise.fill",15,ORANGE);
 label(p,box(44,6,37,h*.2),appDisplayName(),14,.50,ORANGE,0);
 block(p,box(83,h*.1,1,12),alpha(MUTED,.26),0);
 b.kind=label(p,box(93,6,w-239,h*.2),@"",12,.21,MUTED,0);
 int weights[]={2,1,1,3,1,2,1,1,2,3,1,2,1,1,3,1,2,1};
 double x=w-137;
 for(int i=0;i<18;i++){
    block(p,box(x,h*.1-2,weights[i],16),alpha(MUTED,.63),0);x+=weights[i]+1.5;
 }
 b.ordinal=label(p,box(w-80,6,61,h*.2),@"",12,.28,MUTED,2);
 UIBezierPath *line=[UIBezierPath bezierPath];[line moveToPoint:(CGPoint){13,h*.705}];[line addLineToPoint:(CGPoint){w-13,h*.705}];
 CAShapeLayer *dash=[CAShapeLayer layer];dash.frame=p.bounds;dash.path=line.CGPath;
 dash.strokeColor=alpha(MUTED,.46).CGColor;dash.lineWidth=.9;dash.lineDashPattern=@[@4,@3];[p.layer addSublayer:dash];
 b.accountIcon=picture(block(p,box(20,h*.84-9,18,18),CLEAR,5),box(0,0,18,18),nil,0);
 b.account=label(p,box(45,h*.84-11,w-179,22),@"",14,.15,MUTED,0);
 b.note=label(p,box(0,0,0,0),@"",RZTypeCaption,RZMedium,INK,0);
 b.time=label(p,box(w-134,h*.84-11,114,22),@"",13,.14,MUTED,2);
 b.badge=block(b,box(20,(step-36)/2-3,36,36),CLEAR,11);b.badge.userInteractionEnabled=NO;
 b.categoryIcon=picture(b.badge,b.badge.bounds,nil,0);
 RZReceiptColumns columns=receiptColumns(width);
 b.caption=label(b,box(columns.start,step/2-22,columns.name,38),@"",RZTypeSection,RZBold,INK,0);
 b.caption.clipsToBounds=YES;
 b.amount=amountLabel(b,box(columns.amountX,step/2-32,columns.amount,58),@"",lo(RZTypeEntry,width*.10),RZHeavy,INK,2);
 b.amount.minimumScaleFactor=.38;
 [b addTarget:self action:@selector(paper:) forControlEvents:tapEvent];
}
- (void)bindIcon:(UIImageView *)image name:(NSString *)name{
 bindTile(image,name,iconCache);
}
- (void)bindPaper:(RZPaper *)b number:(long)i{
 NSDictionary *r=page.displayed[i];b.tag=i;
 NSString *title=displayRowLabel(r),*account=text(r[@"from"]);
 NSString *metadata=rowAccounts(r),*memo=recordNote(r);
 NSString *v=F(@"%@%@",Hidden||moveRow(r)?@"":plusRow(r)?@"+":@"−",money(CENTS(r)));
 b.caption.text=title;b.amount.text=v;b.amount.textColor=rowColor(r);
 b.kind.text=F(@"%@凭证",r[@"type"]);
 b.ordinal.text=F(@"%02ld  /  %02ld",i+1,(long)page.displayed.count);
 b.time.text=F(@"%@  %@",piece(r[@"date"],5,5),piece(r[@"date"],11,5));
 double w=W(b),y=H(b.paper)*.84-11;
 double timeW=lo(114,[b.time sizeThatFits:(CGSize){500,22}].width+1);
 b.time.frame=box(w-20-timeW,y,timeW,22);
 accountAndNote(b.account,b.note,box(45,y,w-65-timeW-RZSpaceS,22),metadata,memo);
 b.accessibilityLabel=F(@"%@ %@ %@ %@ %@",title,v,metadata,memo,b.time.text);
 [self bindIcon:b.accountIcon name:badgeName(account)];
 [self bindIcon:b.categoryIcon name:categoryOf(r)];
}
- (void)placeReel:(double)offset{
 if(!page.displayed.count||step<=0)return;
 if(page.frontSlot>=0&&offset==page.reelOffset)return;
 page.reelOffset=offset;
 long count=(long)page.displayed.count;
 double position=hi(0,lo(count-1,offset/step));
 long place=(long)hi(0,lo(count-1,round(position)));
 if(place!=page.selected){
    page.selected=place;savedID=page.displayed[place][@"id"];[self highlight];
 }
 long first=reelWindowStart(place,count);
 RZReceiptColumns columns=receiptColumns(width);
 for(long j=first;j<first+RZReelCapacity&&j<count;j++){
   RZPaper *b=page->papers[j%RZReelCapacity];
   if(b.tag!=j)[self bindPaper:b number:j];
   double distance=fabs(position-j);
   if(distance>=1.27){
     if(!b.hidden)b.hidden=YES;
     continue;
   }
   if(b.hidden||b.slot!=j){b.slot=j;b.hidden=NO;}
   b.center=(CGPoint){width*.5,drumHeight*.5+j*step-offset};
   double q=lo(1,distance);q=q*q*(3-2*q);
   b.alpha=(1-q*.37)*unitRZ((1.27-distance)/.27);
   b.paper.alpha=hi(0,1-q*1.6);
   b.paper.transform=(CGAffineTransform){1-.42*q,0,0,1-.42*q,0,0};
   b.badge.transform=(CGAffineTransform){1-q*.31,0,0,1-q*.31,q*19,0};
   b.caption.transform=(CGAffineTransform){1-q*.25,0,0,1-q*.25,q*columns.nameShift,0};
   b.amount.transform=(CGAffineTransform){1-q*.54,0,0,1-q*.54,-q*columns.amountShift,0};
 }
 if(page.frontSlot!=place){[page.wheel bringSubviewToFront:page->papers[place%RZReelCapacity]];page.frontSlot=place;}
}
- (void)stopClock{
    [reelClock invalidate];reelClock=nil;reelLandingPending=NO;
}
- (void)cancelReel{
    pressedPaper.highlighted=NO;pressedPaper=nil;
    trackingReel=NO;[self stopClock];
    if(page.displayed.count&&page.selected>=0)[self placeReel:page.selected*step];
}
- (void)reelLanded{
    if(!reelLandingPending)return;
    reelLandingPending=NO;
    if(page.wheel.window&&cueForeground&&!self.presentedViewController)feedback();
}
- (void)finishReel:(double)position{
    [self reelLanded];
    [self stopClock];[self placeReel:position];
    lastInteraction=CACurrentMediaTime();
    if(trace)[trace finish];
    [self revealSelection];
}
- (void)advanceReel:(CADisplayLink *)link{
    if(link!=reelClock)return;
    if(!page.wheel.window){[self cancelReel];return;}
    if(trackingReel)return; // touch events paint immediately, without a frame queue
    if(!easeOn()||link.targetTimestamp>=glide.began+glide.duration){[self finishReel:glide.goal];return;}
    double position=reelAt(glide,link.targetTimestamp);
    if(reelLandingPending&&reelLandingFrame(glide,link.targetTimestamp,position,step))[self reelLanded];
    [self placeReel:position];
}
- (void)coastTo:(double)goal speed:(double)speed from:(long)origin{
    trackingReel=NO;
    reelLandingPending=step>0&&origin!=(long)round(goal/step);
    if(reelLandingPending)[HapticsManager prepareSelection];
    if(!easeOn()||fabs(goal-page.reelOffset)<.25){[self finishReel:goal];return;}
    glide=reelGlide(page.reelOffset,goal,speed,step,CACurrentMediaTime());
    if(!reelClock)reelClock=motionClock(self,@selector(advanceReel:));
}
- (void)paper:(RZPaper *)b{
    if(!b||b.hidden||b.tag<0||b.tag>=page.displayed.count)return;
    if(page.selected==b.tag){
        [self cancelReel];openDetailFrom(self,page.displayed[page.selected],b.badge,b.caption,b.amount);
    }else [self coastTo:b.tag*step speed:0 from:page.selected];
}
- (void)reelTouch:(UITouch *)touch phase:(NSInteger)phase{
    if(!page.displayed.count||step<=0)return;
    CGPoint p=[touch locationInView:page.wheel];
    double now=touch.timestamp;
    if(phase==0){
        lastInteraction=CACurrentMediaTime();
        BOOL stopping=reelClock&&fabs(page.reelOffset-glide.goal)>.5;
        [self stopClock];trackingReel=YES;elastic=easeOn();reelOrigin=page.selected;
        drag=reelBegin(p.x,p.y,page.reelOffset,now,stopping);
        if(!stopping&&p.x>=12&&p.x<=width-12&&fabs(p.y-drumHeight*.5)<=drumHeight*.309){
            pressedPaper=page->papers[page.selected%RZReelCapacity];pressedPaper.highlighted=YES;
        }
        if(trace)[trace touchAt:now offset:page.reelOffset];
        return;
    }
    if(!trackingReel)return;
    if(phase>=2||fabs(p.y-drag.startY)>=3||fabs(p.x-drag.startX)>=3){
        pressedPaper.highlighted=NO;pressedPaper=nil;
    }
    if(phase==3){[self cancelReel];return;}
    // A horizontal start belongs to the date pager. Do not scroll the reel
    // a few points vertically while UIKit is still determining the axis.
    if(!drag.moved&&fabs(p.x-drag.startX)>=3&&
       rzAcross((CGPoint){p.x-drag.startX,p.y-drag.startY},(CGPoint){0,0})){
        drag.noTap=1;
        if(phase==2)[self cancelReel];
        return;
    }
    long count=(long)page.displayed.count;
    if(count==1){
        if(fabs(p.y-drag.startY)>6||fabs(p.x-drag.startX)>8)drag.noTap=1;
    }else{
        BOOL moving=drag.moved;
        double next=reelMove(&drag,p.x,p.y,now,step,count,elastic);
        if(drag.moved){
            if(!moving&&trace)[trace beganDrag];
            [self placeReel:next];
            if(trace)[trace movedTo:next];
            if(!moving&&phase==1)reelClock=motionClock(self,@selector(advanceReel:));
        }
    }
    if(phase!=2)return;
    trackingReel=NO;
    if(!drag.noTap){
        // The backing is taller than the distance between rows. Assign both
        // its printed header and footer to the focused bill.
        if(p.x<12||p.x>width-12)return;
        double y=p.y-drumHeight*.5;
        long index=page.selected+(fabs(y)<=drumHeight*.309?0:y<0?-1:1);
        if(index>=0&&index<count)[self paper:page->papers[index%RZReelCapacity]];
        return;
    }
    double v=reelReleaseVelocity(drag,now,(count-1)*step);
    [self coastTo:reelDestination(page.reelOffset,v,step,count) speed:v from:reelOrigin];
}
- (void)hideRulesAround:(long)row hidden:(BOOL)hidden{
 if(row<0)return;
 for(long i=row-1;i<=row;i++)if(i>=0&&i<page.rowRules.count)
    ((UIView *)page.rowRules[i]).hidden=hidden;
}
- (void)highlight{
 if(!page.currentMark)return;
 // Update at most four dividers per selection change, including fast flings.
 [self hideRulesAround:page.markedRow hidden:NO];
 BOOL shown=timelineHasMark(page.selected,page.displayed.count);
 page.markedRow=shown?page.selected:-1;page.currentMark.hidden=!shown;
 if(!shown)return;
 page.currentMark.center=(CGPoint){width*.5,timelineRowY(page.selected)+RZLineHeight*.5};
 [self hideRulesAround:page.markedRow hidden:YES];
}
- (void)revealSelection{
 if(!page.currentMark||page.currentMark.hidden)return;
 double target=timelineOffset(page.markedRow,page.list.contentOffset.y,H(page.list),scrollLimit(page.list));
 if(fabs(target-page.list.contentOffset.y)>1)[page.list setContentOffset:(CGPoint){0,target} animated:easeOn()&&!building];
}
- (void)line:(RowButton *)b{
 [self cancelReel];[self placeReel:step*b.tag];[self openRow:b];
}
- (void)selectCalendarDate:(NSString *)date entry:(NSString *)entry{
 if(!month||!page.cells[date])return;
 if(!EQ(date,lastDay)){
    UIButton *previous=page.cells[lastDay],*cell=page.cells[date];
    selectionStyle(previous,NO,CLEAR,RZRadiusControl);selectionStyle(cell,YES,CLEAR,RZRadiusControl);
    ((UILabel *)page.dayNumbers[lastDay]).textColor=INK;
    ((UILabel *)page.dayNumbers[date]).textColor=ORANGE;
    lastDay=date;page.date=date;
    earlier=later=nil;[self scheduleNeighbours];
 }
 if(!entry||EQ(entry,savedID))return;
 for(long i=0;i<page.displayed.count;i++)if(EQ(entry,page.displayed[i][@"id"])){
    [self cancelReel];[self placeReel:i*step];break;
 }
}
- (void)timeline{
 page.rowIcons=[NSMutableArray new];page.rowRules=[NSMutableArray new];page.markedRow=-1;
 RZFilterLayout layout=billFilterLayout(width,filter>=0);
 sectionTitle(page.list,RZPageInset,4,42,@"明细");
 label(page.list,box(61,4,layout.all-67,RZAction),F(@"· %lu 笔",page.displayed.count),RZTypeNote,RZMedium,MUTED,0);
 sectionIcon(page.list,layout.all,4,@"list.bullet.rectangle",@"全部账单",self,@selector(all),0);
 UIButton *filters;
 if(filter>=0){
    NSString *kind=ledgerFilters()[filter+1];
    filters=chevronButton(page.list,box(layout.filter,4,layout.span,RZAction),kind,@"chevron.down",ORANGE,RZTypeNote,nil,0,0);
    filters.accessibilityLabel=F(@"筛选明细，当前为%@",kind);
    filters.backgroundColor=selectionTint();roundView(filters,RZAction*.5);
 }else filters=sectionIcon(page.list,layout.filter,4,@"line.3.horizontal.decrease.circle",@"筛选明细",nil,0,0);
 __weak LedgerHome *owner=self;
 menuChoices(filters,ledgerFilters(),filter+1,^(NSInteger i){[owner selectFilter:i-1];});
 page.currentMark=block(page.list,box(RZMarkInset,0,width-2*RZMarkInset,RZMarkHeight),selectionTint(),RZRadiusControl);
 page.currentMark.userInteractionEnabled=NO;
 block(page.currentMark,box(RZAccentX,(RZMarkHeight-16)*.5,RZAccentWidth,16),ORANGE,1.5);
 long visible=(long)lo(page.displayed.count,RZLineLimit);
 if(!visible){
    page.currentMark.hidden=YES;
    BOOL filtered=filter>=0,link=filtered||ROWS.count;
    double room=H(page.list)-RZSectionHeight,bodyH=link?84:36;
    double y=RZSectionHeight+hi(6,(room-bodyH)*.38);
    NSString *hint=filtered?@"当前筛选下没有账单":@"左右滑动切换日期，点下方 ＋ 记一笔";
    label(page.list,box(16,y,width-32,32),hint,RZTypeNote,RZRegular,MUTED,1);
    if(link){
        UIButton *action=chevronButton(page.list,box((width-148)*.5,y+36,148,RZAction),
            filtered?@"清除筛选":@"查看全部账单",@"chevron.right",ORANGE,RZTypeValue,self,filtered?@selector(clearFilter):@selector(all),0);
        action.backgroundColor=selectionTint();roundView(action,RZAction*.5);
    }
    page.list.contentSize=(CGSize){width,hi(H(page.list),y+bodyH+8)};return;
 }
 RZRecordColumns columns=recordColumns(width,YES);
 for(long i=0;i<visible;i++){
   NSDictionary *r=page.displayed[i];
   RowButton *b=[[RowButton alloc]initWithFrame:box(0,timelineRowY(i),width,RZLineHeight)];b.record=r;b.tag=i;
   [b addTarget:self action:@selector(line:) forControlEvents:tapEvent];[page.list addSubview:b];
   label(b,box(RZLineTextInset,21,42,28),piece(r[@"date"],11,5),13,.12,MUTED,0);
   b.mark=tile(b,76,15,39,categoryOf(r));[page.rowIcons addObject:b.mark];
   b.nameLabel=label(b,box(columns.start,10,columns.title,26),displayRowLabel(r),RZTypeBody,RZSemibold,INK,0);
   NSString *meta=rowAccounts(r),*memo=recordNote(r);
   b.detailLabel=label(b,box(columns.start,36,columns.title,23),meta,RZTypeCaption,RZRegular,MUTED,0);
   b.priceLabel=amountLabel(b,box(columns.amountX,17,columns.amount,36),F(@"%@%@",moveRow(r)||Hidden?@"":plusRow(r)?@"+":@"−",Hidden?@"••••":decimal(CENTS(r))),RZTypeLead,RZBold,rowColor(r),2);
   if(memo.length){
      b.noteLabel=label(b,box(0,0,0,0),memo,RZTypeCaption,RZMedium,MUTED,0);
      RZTimelineText t=timelineText(width,[b.nameLabel sizeThatFits:(CGSize){4096,26}].width+1,
          [b.priceLabel sizeThatFits:(CGSize){4096,36}].width+1,[b.noteLabel sizeThatFits:(CGSize){4096,23}].width+1);
      b.nameLabel.frame=box(columns.start,10,t.name,26);
      b.priceLabel.frame=box(t.priceX,t.note?17:10,t.price,t.note?36:26);
      if(t.note){
          b.noteLabel.frame=box(columns.start+t.name+RZSpaceS,11,t.note,24);
          b.noteLabel.adjustsFontSizeToFitWidth=NO;b.noteLabel.lineBreakMode=4;
          b.detailLabel.frame=box(columns.start,36,t.detail,23);
      }else accountAndNote(b.detailLabel,b.noteLabel,box(columns.start,36,t.detail,23),meta,memo);
   }
   b.accessibilityLabel=F(@"%@ %@ %@ %@ %@",piece(r[@"date"],11,5),b.nameLabel.text,b.priceLabel.text,meta,memo);
   if(i+1<visible){
      UIView *rule=block(b,box(128,RZLineHeight-.5,width-128-RZLineTextInset,.5),hairlineColor(),0);
      rule.userInteractionEnabled=NO;[page.rowRules addObject:rule];
      block(b,box(95,58,1,23),alpha(MUTED,.18),0).userInteractionEnabled=NO;
   }
 }
 [self highlight];
 double y=timelineRowY(visible);
 if(page.displayed.count>visible){button(page.list,box(25,y+7,width-50,46),@"查看当日全部明细",ORANGE,14,self,@selector(allHere),0);y+=54;}
 page.list.contentSize=(CGSize){width,y+12};[self revealSelection];
}
- (void)calendarMode:(NSInteger)mode icons:(BOOL)icons{
 if(!month||page.list.superview!=page||(mode==calendarMode&&icons==calendarIcons))return;
 [self finishPaging];calendarMode=mode;calendarIcons=icons;feedback();
 if(!Demo){
    NSUserDefaults *prefs=[NSUserDefaults standardUserDefaults];
    [prefs setInteger:mode forKey:@"RZCalendarAmounts"];
    [prefs setInteger:icons forKey:@"RZCalendarIcons"];
 }
 earlier=later=nil;warmToken++;
 double y=page.calendarGrid.contentOffset.y;
 [UIView performWithoutAnimation:^{
    empty(self->page.list);[self calendar];placeScroll(self->page.calendarGrid,y);
 }];
 appear(page.calendarGrid,RZSpaceXS);
 [self scheduleNeighbours];
}
- (void)calendar{
 RZCalendarTools tools=calendarTools(width);
 double navX=tools.nav,chooser=tools.chooser,heading=tools.heading;
 NSString *total=F(@"%lu 笔",page.records.count);
 UIButton *detail=tap(page.list,box(tools.margin,4,tools.detail,44),F(@"查看本月明细，%@",total),self,@selector(allHere),0);
 if(heading)sectionTitle(detail,0,0,heading,heading<80?@"明细":@"本月明细");
 UILabel *countLabel=label(detail,box(heading,0,W(detail)-heading,44),F(@"· %@",total),RZTypeNote,RZMedium,MUTED,0);
 double countWidth=lo(W(countLabel),[countLabel sizeThatFits:(CGSize){500,44}].width+1);
 detail.frame=box(tools.margin,4,hi(44,heading+countWidth),44);
 NSArray *labels=@[@"收支",@"支出",@"收入"];
 NSString *description=F(@"月历显示，%@，%@分类图标和笔数",labels[calendarMode],calendarIcons?@"显示":@"隐藏");
 RZPressButton *mode=tap(page.list,box(tools.margin+W(detail)+RZSpaceS,4,chooser,RZAction),description,nil,0,0);
 mode.pressStyle=RZPressKey;
 if(calendarMode!=RZCalendarBoth||calendarIcons){mode.backgroundColor=selectionTint();roundView(mode,RZAction*.5);}
 fitChevron(label(mode,mode.bounds,labels[calendarMode],14,.28,ORANGE,1),glyph(mode,mode.bounds,@"chevron.down",11,ORANGE));
 __weak LedgerHome *weak=self;
 NSInteger selected=calendarMode;BOOL icons=calendarIcons;
 NSMutableArray *options=[NSMutableArray new];
 NSArray *names=@[@"收支都显示",@"只看支出",@"只看收入"];
 for(NSInteger i=0;i<names.count;i++){
    UIAction *choice=[UIAction actionWithTitle:names[i] image:nil identifier:nil handler:^(UIAction *a){
        [weak calendarMode:i icons:icons];
    }];
    choice.state=i==selected?1:0;[options addObject:choice];
 }
 UIAction *toggle=[UIAction actionWithTitle:@"显示分类图标和笔数" image:symbol(@"square.grid.2x2",16) identifier:nil handler:^(UIAction *a){
    [weak calendarMode:selected icons:!icons];
 }];
 toggle.state=icons?1:0;
 // DisplayInline separates independent presentation settings from amounts.
 [options addObject:[UIMenu menuWithTitle:@"" image:nil identifier:nil options:1 children:@[toggle]]];
 mode.menu=[UIMenu menuWithTitle:@"" children:options];mode.showsMenuAsPrimaryAction=YES;
 periodNavigator(page.list,navX,4,@"今天",self,@selector(move:),NO);
 double col=(width-2*RZInset)/7;
 for(int j=0;j<7;j++)label(page.list,box(RZInset+j*col,49,col,24),piece(@"一二三四五六日",j,1),13,.09,MUTED,1);
 [self calendarDates];
}
- (void)calendarDates{
 page.cells=[NSMutableDictionary new];page.dayNumbers=[NSMutableDictionary new];
 NSString *first=F(@"%@-01",prefix(page.date,7));int offset=(int)(N([dateFormat(@"e") stringFromDate:toDate(first)])+5)%7;
 int last=(int)N(piece(shift(shift(first,1,YES),-1,NO),8,2));
 double col=(width-2*RZInset)/7;
 long weeks=(offset+last+6)/7;
 BOOL both=calendarMode==RZCalendarBoth;
 page.list.scrollEnabled=page.list.bounces=page.list.alwaysBounceVertical=NO;page.list.contentSize=page.list.bounds.size;
 UIScrollView *grid=[[RZButtonScroll alloc]initWithFrame:box(0,76,width,H(page.list)-76)];
 page.calendarGrid=grid;boundScroll(grid);[page.list addSubview:grid];
 RZCalendarRows rows=calendarRows(H(grid),col-3,weeks,both,calendarIcons);
 double hh=rows.height;
 grid.contentSize=(CGSize){width,rows.content};grid.scrollEnabled=rows.scroll;grid.bounces=grid.alwaysBounceVertical=rows.scroll;
 if(rows.scroll)[grid.panGestureRecognizer requireGestureRecognizerToFail:datePan];
 page.calendarIconY=rows.iconY+rows.side*.5;
 NSMutableDictionary *byDay=[NSMutableDictionary new];
 for(NSDictionary *r in page.records){
    NSString *key=prefix(r[@"date"],10);NSMutableArray *group=byDay[key];
    if(!group){group=[NSMutableArray new];byDay[key]=group;}[group addObject:r];
 }
 NSString *now=today();
 for(int j=0;j<last;j++){
   NSString *d=F(@"%@-%02d",prefix(page.date,7),j+1);
   double x=RZInset+1.5+((offset+j)%7)*col,y=((offset+j)/7)*hh;
   NSArray *a=byDay[d];Totals totals=sum(a,nil);
   UIButton *b=tap(grid,box(x,y,col-3,hh-2),d,self,@selector(day:),j);
   page.cells[d]=b;
   if(EQ(d,page.date))selectionStyle(b,YES,CLEAR,RZRadiusControl);
   page.dayNumbers[d]=label(b,box(0,rows.numberY,W(b),rows.number),F(@"%d",j+1),calendarIcons?14:15,.33,EQ(d,page.date)?ORANGE:INK,1);
   if(EQ(d,now))block(b,box(W(b)*.5+10,rows.numberY+2,4,4),ORANGE,2).userInteractionEnabled=NO;
   if(a.count){
     if(calendarIcons){
      // Reserve disjoint bands for date, icons and amount, even on a
      // six-week month at the narrowest phone width.
      BOOL pair=a.count>1;double gap=2;
      double side=rows.side;
      double left=(W(b)-(pair?2*side+gap:side))*.5,iy=rows.iconY;
      tile(b,left,iy,side,categoryOf(a[0]));
      if(a.count==2)tile(b,left+side+gap,iy,side,categoryOf(a[1]));
      if(a.count>2){
         UILabel *extra=label(b,box(left+side+gap,iy,side,side),F(@"+%lu",a.count-1),11,.34,ORANGE,1);
         extra.backgroundColor=alpha(ORANGE,.11);roundView(extra,side*.32);extra.clipsToBounds=YES;
      }
     }
     for(int income=0;income<2;income++){
         if(!both&&income!=(calendarMode==RZCalendarIn))continue;
         long amount=income?totals.in:totals.out;
         if(!amount)continue;
         double lineY=rows.amountY+(income&&both?rows.line:0);
         NSString *s=calendarAmount(amount,income);
         amountLabel(b,box(0,lineY,W(b),rows.line),s,calendarIcons?(rows.line<=12?10:11):rows.line>=14?12:11,.21,receiptTint(income),1);
      }
   }
 }
}
@end
@interface LedgerCalendar:LedgerHome @end
@implementation LedgerCalendar
- (BOOL)monthly{return YES;}
@end
