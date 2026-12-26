#pragma once
#import "Kit.h"
#import "ReelMotion.h"
#import "../tests/ReelTrace.h"
// Fixed viewport and a bounded window of prebound tickets.
@interface RZPaper:UIButton
@property NSInteger slot;
@property(strong) UILabel *ordinal,*account,*time,*kind;
@property(strong) UIImageView *accountIcon,*categoryIcon;
@property(strong) UIView *paper;
@property(strong) UILabel *caption;
@property(strong) UILabel *amount;
@property(strong) UIView *badge;
@end
@implementation RZPaper @end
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
static void openLedgerDay(NSString *date);
static void pinchLedger(UIPinchGestureRecognizer *gesture,BOOL month);
@interface LedgerHome:LedgerScreen<RZReelInput,UIGestureRecognizerDelegate>{
 @public
    BOOL month;
    NSMutableArray *rowIcons;
    NSMutableDictionary *cells,*dayNumbers;
    NSArray *records,*displayed;
    RZReelView *wheel;
    UIScrollView *list;
    UIView *currentMark;
    UILabel *remaining;
    double step,drumHeight;
    long selected,filter;
    NSString *savedDay,*savedID;
    BOOL building;
    RZPaper *papers[RZReelCapacity];
    RZReelTrace *trace;
    CADisplayLink *reelClock;
    RZReelDrag drag;
    RZReelGlide glide;
    BOOL trackingReel,elastic;
    double reelOffset,lastInteraction;
    NSMutableDictionary *iconCache;
    long frontSlot;
}
- (BOOL)monthly;
- (void)placeReel:(double)offset;
- (void)cancelReel;
@end
@implementation LedgerHome
- (BOOL)monthly{return NO;}
- (void)viewDidLoad{
 [super viewDidLoad];month=[self monthly];filter=-1;selected=-1;
 scroll.scrollEnabled=NO;
 UIPanGestureRecognizer *swipe=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(swipe:)];
 swipe.delegate=self;swipe.maximumNumberOfTouches=1;[self.view addGestureRecognizer:swipe];
 UIPinchGestureRecognizer *zoom=[[UIPinchGestureRecognizer alloc]initWithTarget:self action:@selector(pinch:)];
 [self.view addGestureRecognizer:zoom];
}
- (void)viewDidDisappear:(BOOL)animated{
 [super viewDidDisappear:animated];[self cancelReel];
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldReceiveTouch:(UITouch *)touch{
 if(![gesture isKindOfClass:[UIPanGestureRecognizer class]])return YES;
 lastInteraction=CACurrentMediaTime();
 // Like the web reel, reserve this surface for switching bills. Exclude
 // the page swipe before it asks UIKit to determine the pan direction.
 if(displayed.count>1&&touch.view==wheel)return NO;
 return YES;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)gesture{
 if(![gesture isKindOfClass:[UIPanGestureRecognizer class]])return YES;
 CGPoint v=[(UIPanGestureRecognizer *)gesture velocityInView:self.view];return fabs(v.x)>fabs(v.y)*1.25;
}
- (void)pinch:(UIPinchGestureRecognizer *)g{if(g.state==1)[self cancelReel];pinchLedger(g,month);}
- (void)swipe:(UIPanGestureRecognizer *)g{
 double x=[g translationInView:self.view].x;
 if(g.state<=2){list.transform=transform(0,1,x*.47,0);return;}
 long n=g.state==3&&fabs(x)>48?(x>0?-1:1):0;
 if(n){Day=shift(Day,n,month);[self reload];feedback();list.transform=transform(0,1,42*n,0);}
 [UIView animateWithDuration:.32 delay:0 usingSpringWithDamping:.88 initialSpringVelocity:0 options:6 animations:^{self->list.transform=transform(0,1,0,0);} completion:nil];
}
- (void)move:(UIButton *)sender{Day=sender.tag?shift(Day,sender.tag,YES):today();feedback();[self reload];appear(list,9);}
- (void)day:(UIButton *)sender{openLedgerDay(sender.accessibilityLabel);}
- (void)privacy{Hidden=!Hidden;Generation++;[self reload];}
- (void)add{openEntry(self,nil);}
- (void)allHere{openList(self,displayed,month?@"本月明细":dayName(Day));}
- (void)clearFilter{filter=-1;[self reload];appear(list,8);}
- (void)filterList{
 NSArray *options=ledgerFilters();
 choose(self,@"筛选明细",options,^(NSString *s){
  self->filter=(long)[options indexOfObject:s]-1;[self reload];appear(self->list,8);
 });
}
- (void)draw{
 building=YES;wheel.owner=nil;currentMark=nil;
 [reelClock invalidate];reelClock=nil;trackingReel=NO;trace=nil;
 self.view.backgroundColor=pageTint();
 UIView *wash=block(scroll,box(0,0,width,top+335),CLEAR,0);
 gradient(wash,alpha(ORANGE,dark?.095:.05),alpha(ORANGE,0),0);
 NSString *ym=prefix(Day,7);
 NSString *title=month?F(@"%@年%ld月",prefix(Day,4),N(piece(Day,5,2))):F(@"%ld月%ld日",N(piece(Day,5,2)),N(piece(Day,8,2)));
 BOOL showToday=!month&&!EQ(Day,today()),showWeek=!month&&(!showToday||width>=355);
 double weekSpace=showWeek?36:0;
 double t=month?167:lo(131,width-119-22-weekSpace-(showToday?70:0)-2);
 [dateTitle(scroll,box(RZPageInset,top+RZTopCenter-24,t,48),NO,self,@selector(pickDay)) displayDate:title];
 if(showWeek)label(scroll,box(t+22,top+RZTopCenter-11,34,24),weekday(Day),14,.16,MUTED,0);
 pageActions(scroll,top,width,self);
 if(showToday)button(scroll,box(t+22+weekSpace,top+RZTopCenter-22,70,44),@"回到今天",ORANGE,14,self,@selector(move:),0);
 if(Demo&&!month&&[Review hasSuffix:@"-reelinput"]){
    trace=[RZReelTrace new];
    trace->label=label(scroll,box(12,top+2,width-136,50),@"上下滑动测试票据",14,.32,INK,1);
    trace->label.numberOfLines=2;trace->label.backgroundColor=plain();
 }
 records=rowsFor(month?ym:Day);displayed=records;
 if(!month&&lastSavedRecord){savedDay=Day;savedID=lastSavedRecord;lastSavedRecord=nil;filter=-1;}
 if(!month&&filter>=0){
    NSMutableArray *filtered=[NSMutableArray new];
    NSString *type=ledgerFilters()[filter+1];
    for(NSDictionary *r in records)if(EQ(type,@"待报销")?pendingReimbursement(r):EQ(r[@"type"],type))[filtered addObject:r];
    displayed=filtered;
 }
 double y=top+RZPageTop;
 drumHeight=lo(256,hi(184,lo(width*.61,height*.295)));step=drumHeight*.407;
 wheel=[[RZReelView alloc]initWithFrame:box(0,y,width,drumHeight)];
 wheel.clipsToBounds=YES;wheel.multipleTouchEnabled=YES;
 elastic=easeOn();reelOffset=0;iconCache=[NSMutableDictionary new];
 for(int i=0;i<RZReelCapacity;i++)papers[i]=nil;
 frontSlot=-100;
 [scroll addSubview:wheel];
 NSString *period=month?ym:Day;
 selected=0;
 if(EQ(savedDay,period)&&savedID)for(long j=0;j<displayed.count;j++)if(EQ(displayed[j][@"id"],savedID)){selected=j;break;}
 savedDay=period;
 if(displayed.count){
    wheel.owner=self;
    savedID=displayed[selected][@"id"];
    for(long j=0;j<RZReelCapacity&&j<displayed.count;j++){
       RZPaper *paper=[[RZPaper alloc]initWithFrame:box(17,0,width-34,step)];
       paper.tag=paper.slot=-1;paper.hidden=YES;papers[j]=paper;
       [self makePaper:paper];[wheel addSubview:paper];
    }
    [self placeReel:step*selected];
 }else{
    glyph(wheel,box(0,drumHeight/2-62,width,45),@"receipt",29,MUTED);
    BOOL filtered=!month&&filter>=0;
    label(wheel,box(20,drumHeight/2-15,width-40,26),filtered?@"没有符合条件的账单":month?@"本月暂无记录":@"暂无记录",16,.3,MUTED,1);
    if(filtered)button(wheel,box(30,drumHeight/2+16,width-60,44),@"清除筛选",ORANGE,16,self,@selector(clearFilter),0);
    else if(!ROWS.count){
        button(wheel,box(width/2-116,drumHeight/2+16,106,44),@"＋ 记一笔",ORANGE,16,self,@selector(add),0);
        button(wheel,box(width/2+4,drumHeight/2+16,116,44),@"从钱迹导入",MUTED,15,self,@selector(startImport),0);
    }else button(wheel,box(30,drumHeight/2+16,width-60,44),@"记一笔",ORANGE,16,self,@selector(add),0);
 }
 y+=drumHeight+1;
 Totals t0=sum(records,nil);
 for(long k=0;k<2;k++){
   double x=22+k*(width-70)*.52,w=(width-70)*.48;
   label(scroll,box(x,y,51,40),k?@"收入":month?@"月支出":EQ(Day,today())?@"今日支出":@"支出",13,0,MUTED,0);
   label(scroll,box(x+(k?34:53),y,w-(k?34:53),40),money(k?t0.in:t0.out),15,.43,receiptTint(k),0);
 }
 UIButton *eye=tap(scroll,box(width-58,y-2,44,44),@"金额显隐",self,@selector(privacy),0);
 glyph(eye,eye.bounds,Hidden?@"eye.slash":@"eye",16,MUTED);y+=46;
 double available=height-y-hi(bottom,80);
 list=[[RZButtonScroll alloc]initWithFrame:box(0,y+1,width,hi(110,available))];
 boundScroll(list);list.backgroundColor=plain();roundView(list,25);list.layer.maskedCorners=3;
 [scroll addSubview:list];
 if(month)[self calendar];else [self timeline];
 scroll.contentSize=(CGSize){width,height};building=NO;
}
- (void)startImport{openImport(self);}
- (void)makePaper:(RZPaper *)b{
 double w=width-34,h=drumHeight*.649;
 UIView *leaf=block(b,box(0,(step-h)/2,w,h),CLEAR,0);b.paper=leaf;
 UIBezierPath *outline=receiptOutline(w,h);
 shade(leaf,8,4,dark?.27:.14);leaf.layer.shadowPath=outline.CGPath;leaf.userInteractionEnabled=NO;
 // Only this static paper backing is cached. The amount, icon and name
 // continue to transform independently and are not snapshots.
 leaf.layer.rasterizationScale=[UIScreen mainScreen].scale;
 leaf.layer.shouldRasterize=YES;
 UIView *p=block(leaf,leaf.bounds,rgb(dark?0x242836:0xFFFEF9),0);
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
 b.ordinal.font=[UIFont monospacedDigitSystemFontOfSize:12 weight:.32];
 UIBezierPath *line=[UIBezierPath bezierPath];[line moveToPoint:(CGPoint){13,h*.705}];[line addLineToPoint:(CGPoint){w-13,h*.705}];
 CAShapeLayer *dash=[CAShapeLayer layer];dash.frame=p.bounds;dash.path=line.CGPath;
 dash.strokeColor=alpha(MUTED,.46).CGColor;dash.lineWidth=.9;dash.lineDashPattern=@[@4,@3];[p.layer addSublayer:dash];
 b.accountIcon=picture(block(p,box(20,h*.84-9,18,18),CLEAR,5),box(0,0,18,18),nil,0);
 b.account=label(p,box(45,h*.84-11,w-179,22),@"",14,.15,MUTED,0);
 b.time=label(p,box(w-134,h*.84-11,114,22),@"",13,.14,MUTED,2);
 b.time.font=[UIFont monospacedDigitSystemFontOfSize:13 weight:.2];
 b.badge=block(b,box(20,(step-36)/2-3,36,36),CLEAR,11);b.badge.userInteractionEnabled=NO;
 b.categoryIcon=picture(b.badge,b.badge.bounds,nil,0);
 double edge=hi(128,w*.46);
 b.caption=label(b,box(66,step/2-22,edge-70,38),@"",20,.52,INK,0);
 b.amount=label(b,box(edge,step/2-32,w-edge-20,58),@"",lo(44,width*.10),.55,INK,2);
 [b addTarget:self action:@selector(paper:) forControlEvents:tapEvent];
}
- (void)bindIcon:(UIImageView *)image name:(NSString *)name{
 UIView *base=image.superview;NSString *c=standardLabel(text(name));
 NSString *logo=RZLibrary[@"logos"][c];
 double side=W(base),pad=logo?0:round(side*.18);
 image.frame=box(pad,pad,side-pad*2,side-pad*2);
 base.clipsToBounds=YES;
 if(logo){base.backgroundColor=CLEAR;image.image=[UIImage imageNamed:logo];return;}
 UIColor *ink=iconColor(c);base.backgroundColor=alpha(ink,.115);
 NSString *cacheKey=F(@"%ld/%@",(long)side,c);
 UIImage *cached=iconCache[cacheKey];
 if(cached){image.image=cached;return;}
 NSString *key=RZLibrary[@"marks"][c];
 UIImage *icon=key?[UIImage imageNamed:F(@"rz-%@",key)]:nil;
 image.image=[(icon?:symbol(iconName(c),side*.52)) imageWithTintColor:ink renderingMode:1];
 if(image.image&&iconCache.count<96)iconCache[cacheKey]=image.image;
}
- (void)bindPaper:(RZPaper *)b number:(long)i{
 NSDictionary *r=displayed[i];b.tag=i;
 NSString *title=displayRowLabel(r),*account=text(r[@"from"]);
 NSString *metadata=rowAccounts(r);
 NSString *v=F(@"%@%@",Hidden||moveRow(r)?@"":plusRow(r)?@"+":@"−",money(CENTS(r)));
 b.caption.text=title;b.amount.text=v;b.amount.textColor=rowColor(r);
 b.accessibilityLabel=F(@"%@ %@ %@",title,v,metadata);
 b.kind.text=F(@"%@凭证",r[@"type"]);
 b.ordinal.text=F(@"%02ld  /  %02ld",i+1,(long)displayed.count);
 b.account.text=metadata;
 b.time.text=F(@"%@  %@",piece(r[@"date"],5,5),piece(r[@"date"],11,5));
 [self bindIcon:b.accountIcon name:badgeName(account)];
 [self bindIcon:b.categoryIcon name:categoryOf(r)];
}
- (void)placeReel:(double)offset{
 if(!displayed.count||step<=0)return;
 if(frontSlot>=0&&offset==reelOffset)return;
 reelOffset=offset;
 long count=(long)displayed.count;
 double position=hi(0,lo(count-1,offset/step));
 long place=(long)hi(0,lo(count-1,round(position)));
 if(place!=selected){
    selected=place;savedID=displayed[place][@"id"];[self highlight];
 }
 long first=reelWindowStart(place,count);
 for(long j=first;j<first+RZReelCapacity&&j<count;j++){
   RZPaper *b=papers[j%RZReelCapacity];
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
   b.caption.transform=(CGAffineTransform){1-q*.25,0,0,1-q*.25,q*26,0};
   b.amount.transform=(CGAffineTransform){1-q*.54,0,0,1-q*.54,-q*width*.135,0};
 }
 if(frontSlot!=place){[wheel bringSubviewToFront:papers[place%RZReelCapacity]];frontSlot=place;}
}
- (void)stopClock{
    [reelClock invalidate];reelClock=nil;
}
- (void)cancelReel{
    trackingReel=NO;[self stopClock];
    if(displayed.count&&selected>=0)[self placeReel:selected*step];
}
- (void)finishReel:(double)position{
    [self stopClock];[self placeReel:position];
    lastInteraction=CACurrentMediaTime();
    if(trace)[trace finish];
    [self revealSelection];
}
- (void)advanceReel:(CADisplayLink *)link{
    if(link!=reelClock)return;
    if(!wheel.window){[self cancelReel];return;}
    if(trackingReel)return; // touch events paint immediately, without a frame queue
    if(link.targetTimestamp>=glide.began+glide.duration){[self finishReel:glide.goal];return;}
    [self placeReel:reelAt(glide,link.targetTimestamp)];
}
- (void)coastTo:(double)goal speed:(double)speed{
    trackingReel=NO;
    if(!easeOn()||fabs(goal-reelOffset)<.25){[self finishReel:goal];return;}
    glide=reelGlide(reelOffset,goal,speed,step,CACurrentMediaTime());
    if(!reelClock)reelClock=motionClock(self,@selector(advanceReel:));
}
- (void)paper:(RZPaper *)b{
    if(!b||b.hidden||b.tag<0||b.tag>=displayed.count)return;
    if(selected==b.tag){
        [self cancelReel];openDetailFrom(self,displayed[selected],b.badge,b.caption,b.amount);
    }else [self coastTo:b.tag*step speed:0];
}
- (void)reelTouch:(UITouch *)touch phase:(NSInteger)phase{
    if(!displayed.count||step<=0)return;
    CGPoint p=[touch locationInView:wheel];
    double now=touch.timestamp;
    if(phase==0){
        lastInteraction=CACurrentMediaTime();
        BOOL stopping=reelClock&&fabs(reelOffset-glide.goal)>.5;
        [self stopClock];trackingReel=YES;
        drag=reelBegin(p.x,p.y,reelOffset,now,stopping);
        if(trace)[trace touchAt:now offset:reelOffset];
        return;
    }
    if(!trackingReel)return;
    if(phase==3){[self cancelReel];return;}
    long count=(long)displayed.count;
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
        long index=selected+(fabs(y)<=drumHeight*.309?0:y<0?-1:1);
        if(index>=0&&index<count)[self paper:papers[index%RZReelCapacity]];
        return;
    }
    double v=reelReleaseVelocity(drag,now,(count-1)*step);
    [self coastTo:reelDestination(reelOffset,v,step,count) speed:v];
}
- (void)highlight{
 if(!currentMark)return;
 BOOL shown=selected<80;currentMark.hidden=!shown;
 if(shown){
   currentMark.frame=box(17,54+selected*70,width-34,68);

 }
}
- (void)revealSelection{
 if(!currentMark||currentMark.hidden)return;
 double y=currentMark.frame.origin.y,target=list.contentOffset.y;
 if(y+73>target+H(list))target=y+73-H(list);
 else if(y<target)target=y-51;
 target=lo(scrollLimit(list),hi(0,target));
 if(fabs(target-list.contentOffset.y)>1)[list setContentOffset:(CGPoint){0,target} animated:easeOn()&&!building];
}
- (void)line:(RowButton *)b{
 [self cancelReel];[self placeReel:step*b.tag];[self openRow:b];
}
- (void)selectCalendarDate:(NSString *)date entry:(NSString *)entry{
 if(!month||!cells[date])return;
 if(!EQ(date,lastDay)){
    UIButton *previous=cells[lastDay],*cell=cells[date];
    previous.backgroundColor=CLEAR;cell.backgroundColor=alpha(ORANGE,.1);roundView(cell,14);
    ((UILabel *)dayNumbers[lastDay]).textColor=INK;
    ((UILabel *)dayNumbers[date]).textColor=ORANGE;
    lastDay=date;
 }
 if(!entry||EQ(entry,savedID))return;
 for(long i=0;i<displayed.count;i++)if(EQ(entry,displayed[i][@"id"])){
    [self cancelReel];[self placeReel:i*step];break;
 }
}
- (void)timeline{
 rowIcons=[NSMutableArray new];
 double y=53;
 label(list,box(22,5,54,42),@"明细",20,.51,INK,0);
 label(list,box(73,6,width-251,41),F(@"%lu 笔",displayed.count),14,.04,MUTED,0);
 button(list,box(width-176,5,82,42),@"全部账单",ORANGE,14,self,@selector(all),0);
 button(list,box(width-90,5,72,42),filter<0?@"筛选 ⌄":F(@"%@ ⌄",ledgerFilters()[filter+1]),filter<0?MUTED:ORANGE,14,self,@selector(filterList),0);
 currentMark=block(list,box(17,y,width-34,68),alpha(ORANGE,dark?.14:.055),16);
 block(currentMark,box(0,25,3,17),ORANGE,2);
 for(long i=0;i<displayed.count&&i<80;i++){
   NSDictionary *r=displayed[i];
   RowButton *b=[[RowButton alloc]initWithFrame:box(0,y,width,70)];b.record=r;b.tag=i;
   [b addTarget:self action:@selector(line:) forControlEvents:tapEvent];[list addSubview:b];
   label(b,box(23,21,42,28),piece(r[@"date"],11,5),13,.12,MUTED,0);
   b.mark=tile(b,76,15,39,categoryOf(r));[rowIcons addObject:b.mark];
   b.nameLabel=label(b,box(128,10,width-255,26),displayRowLabel(r),16,.38,INK,0);
   NSString *meta=rowAccounts(r);
   label(b,box(128,36,width-260,23),meta,13,.03,MUTED,0);
   b.priceLabel=label(b,box(width-142,17,119,36),F(@"%@%@",moveRow(r)||Hidden?@"":plusRow(r)?@"+":@"−",Hidden?@"••••":decimal(CENTS(r))),17,.47,rowColor(r),2);
   b.accessibilityLabel=F(@"%@ %@ %@",b.nameLabel.text,b.priceLabel.text,meta);
   if(i+1<displayed.count){separator(b,128,69);block(b,box(95,58,1,23),alpha(MUTED,.18),0);}
   y+=70;
 }
 if(!displayed.count)currentMark.hidden=YES;
 else [self highlight];
 if(displayed.count>80){button(list,box(25,y+7,width-50,46),@"查看当日全部明细",ORANGE,14,self,@selector(allHere),0);y+=54;}
 list.contentSize=(CGSize){width,y+12};[self revealSelection];
}
- (void)calendar{
 cells=[NSMutableDictionary new];dayNumbers=[NSMutableDictionary new];
 UIButton *detail=tap(list,box(21,0,width-184,42),@"查看本月明细",self,@selector(allHere),0);
 label(detail,detail.bounds,F(@"本月明细  %lu 笔  ›",records.count),16,.36,ORANGE,0);
 monthArrow(list,box(width-159,0,44,41),self,@selector(move:),-1);
 button(list,box(width-113,0,44,41),@"今天",ORANGE,14,self,@selector(move:),0);
 monthArrow(list,box(width-67,0,44,41),self,@selector(move:),1);
 NSString *first=F(@"%@-01",prefix(Day,7));int offset=(int)(N([dateFormat(@"e") stringFromDate:toDate(first)])+5)%7;
 int last=(int)N(piece(shift(shift(first,1,YES),-1,NO),8,2));
 double col=(width-38)/7,hh=lo(74,hi(62,(H(list)-115)/((last+offset+6)/7)));
 NSMutableDictionary *byDay=[NSMutableDictionary new];
 for(NSDictionary *r in records){
    NSString *key=prefix(r[@"date"],10);NSMutableArray *group=byDay[key];
    if(!group){group=[NSMutableArray new];byDay[key]=group;}[group addObject:r];
 }
 for(int j=0;j<7;j++)label(list,box(19+j*col,40,col,26),piece(@"一二三四五六日",j,1),13,.09,MUTED,1);
 for(int j=0;j<last;j++){
   NSString *d=F(@"%@-%02d",prefix(Day,7),j+1);
   double x=20+((offset+j)%7)*col,y=69+((offset+j)/7)*hh;
   NSArray *a=byDay[d];Totals totals=sum(a,nil);
   UIButton *b=tap(list,box(x,y,col-3,hh-2),d,self,@selector(day:),j);
   cells[d]=b;
   if(EQ(d,Day)){b.backgroundColor=alpha(ORANGE,.1);roundView(b,14);}
   dayNumbers[d]=label(b,box(0,0,W(b),18),F(@"%d",j+1),14,.33,EQ(d,Day)?ORANGE:INK,1);
   if(a.count){
      // Reserve disjoint bands for date, icons and amount, even on a
      // six-week month at the narrowest phone width.
      BOOL pair=a.count>1;double gap=2;
      double side=lo(hh-40,pair?lo(22,floor((W(b)-gap-2)/2)):23);
      double left=(W(b)-(pair?2*side+gap:side))*.5,iy=(hh-side)*.5;
      tile(b,left,iy,side,categoryOf(a[0]));
      if(a.count==2)tile(b,left+side+gap,iy,side,categoryOf(a[1]));
      if(a.count>2){
         UILabel *extra=label(b,box(left+side+gap,iy,side,side),F(@"+%lu",a.count-1),11,.34,ORANGE,1);
         extra.backgroundColor=alpha(ORANGE,.11);roundView(extra,side*.32);extra.clipsToBounds=YES;
      }
      long val=totals.out?totals.out:totals.in;
      NSString *s=Hidden?@"•••":fabs((double)val)>=1000000?F(@"%.1f万",val/1000000.):F(@"%g",val/100.);
      label(b,box(0,hh-19,W(b),16),s,11,.19,receiptTint(!totals.out),1);
   }
 }
 long n=(offset+last+6)/7;
 list.contentSize=(CGSize){width,84+n*hh};
}
@end
@interface LedgerCalendar:LedgerHome @end
@implementation LedgerCalendar
- (BOOL)monthly{return YES;}
@end
