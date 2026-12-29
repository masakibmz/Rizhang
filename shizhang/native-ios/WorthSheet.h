#pragma once
// The sampled path changes only on period/width changes. Tracking a finger
// moves two small views; it never rebuilds the path or scans the ledger.
@interface RZWorthPlot:UIView{
    RZWorthRange *range;
    UIBezierPath *trace,*fill,*guides,*baseline;
    UIView *rule,*point;
    UILabel *ticks[RZWorthTickCount];
    double leftEdge;
}
@property(readonly) double leftEdge;
- (void)show:(RZWorthRange *)window series:(RZWorthSeries *)series masked:(BOOL)mask;
- (void)positionDay:(NSInteger)day amount:(NSInteger)cents;
- (NSInteger)dayAt:(double)x;
@end
@implementation RZWorthPlot
@synthesize leftEdge=leftEdge;
- (instancetype)initWithFrame:(CGRect)frame{
    self=[super initWithFrame:frame];if(!self)return nil;
    self.tag=RZHorizontalSurface;self.backgroundColor=CLEAR;self.opaque=NO;
    rule=block(self,box(0,0,1,H(self)),alpha(ORANGE,.36),0);
    point=block(self,box(0,0,RZSpaceM,RZSpaceM),ORANGE,RZSpaceM*.5);
    point.layer.borderColor=PAPER.CGColor;point.layer.borderWidth=2;
    point.userInteractionEnabled=rule.userInteractionEnabled=NO;
    for(int i=0;i<RZWorthTickCount;i++)
        ticks[i]=amountLabel(self,box(0,0,0,0),@"",RZTypeMicro,RZMedium,MUTED,2);
    return self;
}
- (double)x:(NSInteger)day{
    double span=W(self)-leftEdge-RZSpaceS;
    if(range->last<=range->first)return leftEdge+span*.5;
    return leftEdge+span*(day-range->first)/(range->last-range->first);
}
- (double)y:(NSInteger)value{
    double ratio=worthPlotRatio(value,range->minimum,range->maximum);
    return RZSpaceS+(H(self)-2*RZSpaceS)*ratio;
}
- (NSInteger)dayAt:(double)x{
    double ratio=hi(0,lo(1,(x-leftEdge)/hi(1,W(self)-leftEdge-RZSpaceS)));
    return range->first+(NSInteger)round(ratio*(range->last-range->first));
}
- (void)layoutAxis:(BOOL)mask{
    RZWorthAxis axis=worthAxis(range->minimum,range->maximum);
    double labelWidth=0;
    for(int i=0;i<RZWorthTickCount;i++){
        UILabel *tick=ticks[i];tick.hidden=i>=axis.count;
        tick.text=tick.hidden?nil:worthTickLabel(axis.values[i],axis.step,mask);
        if(!tick.hidden)labelWidth=hi(labelWidth,[tick sizeThatFits:(CGSize){500,16}].width+2);
    }
    labelWidth=lo(labelWidth,lo(94,W(self)*.34));
    leftEdge=labelWidth+RZSpaceM;
    guides=[UIBezierPath bezierPath];guides.lineWidth=RZStroke;baseline=nil;
    for(int i=0;i<axis.count;i++){
        double y=[self y:axis.values[i]];
        ticks[i].frame=box(0,y-8,labelWidth,16);
        BOOL zero=!axis.values[i]&&range->minimum<0&&range->maximum>0;
        if(zero){baseline=[UIBezierPath bezierPath];baseline.lineWidth=1;}
        UIBezierPath *line=zero?baseline:guides;
        [line moveToPoint:(CGPoint){leftEdge,y}];[line addLineToPoint:(CGPoint){W(self)-RZSpaceS,y}];
    }
}
- (void)show:(RZWorthRange *)window series:(RZWorthSeries *)series masked:(BOOL)mask{
    BOOL animate=range&&self.window&&motionLevel()!=RZMotionOff;
    range=window;
    [self.layer removeAnimationForKey:@"rz.worth"];
    if(animate){
        CATransition *fade=[CATransition animation];fade.type=kCATransitionFade;fade.duration=fadeTime();
        [self.layer addAnimation:fade forKey:@"rz.worth"];
    }
    [self layoutAxis:mask];
    trace=[UIBezierPath bezierPath];trace.lineWidth=2;
    double lastY=0;BOOL leading=YES;
    for(NSNumber *index in range->indices){
        NSInteger i=N(index),day=N(series->days[i]);
        double x=[self x:day<range->first?range->first:day],y=[self y:N(series->totals[i])];
        if(leading){[trace moveToPoint:(CGPoint){x,y}];leading=NO;}
        else{
            // The prior day's closing balance lasts until the next event.
            [trace addLineToPoint:(CGPoint){x,lastY}];[trace addLineToPoint:(CGPoint){x,y}];
        }
        lastY=y;
    }
    fill=[UIBezierPath bezierPath];[fill appendPath:trace];
    [fill addLineToPoint:(CGPoint){W(self)-RZSpaceS,H(self)}];
    [fill addLineToPoint:(CGPoint){leftEdge,H(self)}];[fill closePath];
    [self setNeedsDisplay];
}
- (void)positionDay:(NSInteger)day amount:(NSInteger)cents{
    double x=[self x:day];
    point.center=(CGPoint){x,[self y:cents]};
    rule.center=(CGPoint){x,H(self)*.5};
}
- (void)drawRect:(CGRect)rect{
    [hairlineColor() setStroke];[guides stroke];
    [alpha(MUTED,.4) setStroke];[baseline stroke];
    [alpha(ORANGE,isNight()?.12:.075) setFill];[fill fill];
    [ORANGE setStroke];[trace stroke];
}
@end

@interface RZWorthSheet:LedgerScreen<UIGestureRecognizerDelegate>{
 @public NSString *account;
 @private NSOperationQueue *worker;
    NSDictionary *sourceBook;
    NSString *asOf;
    NSInteger request,selection,selectedDay,gripDay;
    BOOL reveal;
    RZWorthSeries *series;
    NSArray *ranges;
    RZWorthRange *range;
    RZWorthPlot *plot;
    UILabel *dateLabel,*number,*change,*left,*right,*low,*high;
}
@end
@implementation RZWorthSheet
- (void)viewDidLoad{
    [super viewDidLoad];
    self.title=account?@"账户余额趋势":@"净资产趋势";
    selection=1;worker=[NSOperationQueue new];worker.maxConcurrentOperationCount=1;
}
- (void)dealloc{[worker cancelAllOperations];}
- (void)privacy{reveal=!reveal;[self reload];feedback();}
- (NSString *)figure:(NSInteger)value{return moneyWithPrivacy(value,Hidden&&!reveal);}
- (void)loadSeries:(NSString *)day{
    sourceBook=Book;asOf=day;series=nil;ranges=nil;range=nil;selectedDay=0;
    NSDictionary *snapshot=worthSnapshot(account,day);
    NSInteger token=++request;
    __weak RZWorthSheet *owner=self;
    [worker cancelAllOperations];
    [worker addOperationWithBlock:^{
        @autoreleasepool{
            RZWorthSeries *data=worthHistory(snapshot);
            NSMutableArray *windows=[NSMutableArray new];
            if(data->days.count)for(NSNumber *days in @[@30,@90,@365,@0])[windows addObject:worthRange(data,N(days))];
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                RZWorthSheet *page=owner;
                if(!page||page->request!=token)return;
                page->series=data;page->ranges=windows;
                [page reload];
            }];
        }
    }];
}
- (void)selectDay:(NSInteger)day animated:(BOOL)animate{
    NSInteger i=worthIndex(series,day),origin=worthIndex(series,range->first);
    if(i<0||origin<0||day>range->last||day<range->first)return;
    NSInteger n=N(series->totals[i]),delta=n-N(series->totals[origin]);
    dateLabel.text=F(@"%@  ·  %@",worthDate(day),account?accountDisplay(account):F(@"计入 %ld 个账户",(long)N(series->coverage[i])));
    if(animate)rollAmount(number,[self figure:n],day>=selectedDay);
    else{
        [number.layer removeAnimationForKey:@"rz.amount"];
        number.text=[self figure:n];
    }
    number.accessibilityLabel=F(@"%@，%@",dateLabel.text,[self figure:n]);
    change.text=F(@"较期初  %@%@",delta>0?@"+":@"",[self figure:delta]);
    [plot positionDay:day amount:n];selectedDay=day;
}
- (BOOL)moveCursor:(NSInteger)step{
    if(!range||selectedDay+step<range->first||selectedDay+step>range->last)return NO;
    [self selectDay:selectedDay+step animated:YES];return YES;
}
- (void)selectPeriod:(UISegmentedControl *)control{
    BOOL changed=control!=nil;
    if(changed){
        NSInteger index=control.selectedSegmentIndex;
        if(index<0||index>=ranges.count||index==selection)return;
        selection=index;feedback();
    }
    range=ranges[selection];[plot show:range series:series masked:Hidden&&!reveal];
    double x=plot.frame.origin.x+plot.leftEdge,y=left.frame.origin.y;
    double half=(W(plot)-RZSpaceS-plot.leftEdge)*.5;
    left.frame=box(x,y,half-2,26);right.frame=box(x+half+2,y,half-2,26);
    left.text=worthDate(range->first);right.text=worthDate(range->last);
    low.text=[self figure:range->minimum];high.text=[self figure:range->maximum];
    NSInteger day=selectedDay>=range->first&&selectedDay<=range->last?selectedDay:range->last;
    [self selectDay:day animated:changed];
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    UIPanGestureRecognizer *pan=(UIPanGestureRecognizer *)g;
    return reportHorizontalDrag([pan translationInView:plot],[pan velocityInView:plot]);
}
- (void)track:(UIGestureRecognizer *)g{
    if(!range||g.view!=plot)return;
    BOOL tap=[g isKindOfClass:[UITapGestureRecognizer class]];
    if(g.state==1){gripDay=selectedDay;[plot.layer removeAnimationForKey:@"rz.worth"];}
    NSInteger day=g.state>3?gripDay:[plot dayAt:[g locationInView:plot].x];
    if(day==selectedDay)return;
    if(tap||worthIndex(series,day)!=worthIndex(series,selectedDay))feedback();
    [self selectDay:day animated:tap];
}
- (void)draw{
    double y=top+RZSpaceM,w=width-2*RZInset,pad=RZSpaceL,inner=w-2*pad;
    BOOL hiddenCard=account&&walletHidden(account);
    BOOL masked=(Hidden&&!reveal)||hiddenCard;
    if(Hidden&&!hiddenCard){
        UIBarButtonItem *eye=navButton(reveal?@"eye":@"eye.slash",self,@selector(privacy));
        eye.accessibilityLabel=reveal?@"隐藏本页金额":@"临时显示本页金额";
        self.navigationItem.rightBarButtonItem=eye;
    }else self.navigationItem.rightBarButtonItem=nil;
    if(masked){
        request++;[worker cancelAllOperations];sourceBook=nil;series=nil;ranges=nil;range=nil;
        plot=nil;number=change=dateLabel=left=right=low=high=nil;
    }else if(sourceBook!=Book||!EQ(asOf,today()))[self loadSeries:today()];
    if(!masked&&!series){
        UIActivityIndicatorView *spinner=[[UIActivityIndicatorView alloc]initWithActivityIndicatorStyle:100];
        spinner.center=(CGPoint){width*.5,top+RZEmptyHeight*.5};[scroll addSubview:spinner];[spinner startAnimating];
        [self finish:y+RZEmptyHeight];return;
    }
    if(masked||!series->days.count){
        UIView *card=block(scroll,box(RZInset,y,w,RZEmptyHeight),PAPER,RZRadiusCard);
        NSString *hint=hiddenCard?@"请先在钱包显示这张卡片。":masked?@"点右上角的眼睛，临时查看本页金额。":account?@"在账户详情中校准余额后即可查看。":@"请填写余额，并确认有账户计入净资产。";
        emptyState(card,card.bounds,masked?@"eye.slash":@"chart.xyaxis.line",masked?@"金额已隐藏":@"暂无可用余额",
                   hint,@"返回钱包",self,@selector(close));
        [self finish:y+H(card)];return;
    }
    BOOL chart=series->last>series->first;
    if(chart){
        UISegmentedControl *scope=segments(@[@"近30天",@"近90天",@"近365天",@"全部"],@"趋势范围");
        scope.frame=box(RZInset,y,w,36);scope.selectedSegmentIndex=selection;
        [scope addTarget:self action:@selector(selectPeriod:) forControlEvents:changedEvent];[scroll addSubview:scope];
        y+=RZAction+RZSpaceXS;
    }
    double chartHeight=lo(230,hi(152,width*.5)),footer=RZFormRow+RZSpaceS;
    double graphY=116,cardH=chart?graphY+chartHeight+36+footer:108;
    UIView *card=block(scroll,box(RZInset,y,w,cardH),PAPER,RZRadiusCard);
    dateLabel=label(card,box(pad,RZSpaceM,inner,24),@"",RZTypeNote,RZMedium,MUTED,0);
    number=amountLabel(card,box(pad,36,inner,48),@"",RZTypeHero,RZHeavy,INK,0);
    if(!chart){
        dateLabel.text=F(@"%@  ·  %@",asOf,account?accountDisplay(account):@"净资产");
        number.text=[self figure:N(series->totals.lastObject)];
        UIView *emptyCard=block(scroll,box(RZInset,y+cardH+RZSpaceM,w,RZEmptyHeight),PAPER,RZRadiusCard);
        emptyState(emptyCard,emptyCard.bounds,@"calendar",@"目前只有当天余额",@"有更多日期的记录后即可查看变化。",@"返回钱包",self,@selector(close));
        [self finish:y+cardH+RZSpaceM+RZEmptyHeight];return;
    }
    change=amountLabel(card,box(pad,85,inner,23),@"",RZTypeNote,RZMedium,MUTED,0);
    plot=[[RZWorthPlot alloc]initWithFrame:box(pad,graphY,inner,chartHeight)];[card addSubview:plot];
    UIPanGestureRecognizer *pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(track:)];
    pan.maximumNumberOfTouches=1;pan.delegate=self;[plot addGestureRecognizer:pan];
    [scroll.panGestureRecognizer requireGestureRecognizerToFail:pan];
    UITapGestureRecognizer *tap=[[UITapGestureRecognizer alloc]initWithTarget:self action:@selector(track:)];
    [plot addGestureRecognizer:tap];
    __weak RZWorthSheet *weak=self;
    number.accessibilityCustomActions=@[
        [[UIAccessibilityCustomAction alloc]initWithName:@"前一天" actionHandler:^BOOL(UIAccessibilityCustomAction *a){return [weak moveCursor:-1];}],
        [[UIAccessibilityCustomAction alloc]initWithName:@"后一天" actionHandler:^BOOL(UIAccessibilityCustomAction *a){return [weak moveCursor:1];}]];
    double bottomY=graphY+chartHeight,half=inner*.5;
    left=label(card,box(pad,bottomY,half,26),@"",RZTypeCaption,RZRegular,MUTED,0);
    right=label(card,box(pad+half,bottomY,half,26),@"",RZTypeCaption,RZRegular,MUTED,2);
    bottomY+=36;separator(card,pad,bottomY);
    label(card,box(pad,bottomY+5,half,22),@"区间最低",RZTypeCaption,RZRegular,MUTED,0);
    label(card,box(pad+half,bottomY+5,half,22),@"区间最高",RZTypeCaption,RZRegular,MUTED,2);
    low=amountLabel(card,box(pad,bottomY+26,half-4,28),@"",RZTypeLead,RZBold,INK,0);
    high=amountLabel(card,box(pad+half+4,bottomY+26,half-4,28),@"",RZTypeLead,RZBold,INK,2);
    [self selectPeriod:nil];y+=cardH+RZSpaceM;
    NSString *basis=account?@"按实际余额回推，留存在原账户的资金只计算一次。":F(@"按当前账户范围回推，%ld 个未填余额，%ld 个不计入。",(long)series->missing,(long)series->excluded);
    if(account&&creditType(accountKind(account)))basis=@"负数为待还，正数为溢缴，旧版可用额度不参与计算。";
    NSString *note=F(@"轻点或横拖查看每日余额。%@%@",basis,series->future||series->undated?@"已入账的未来或日期异常流水归到今天。":@"");
    UILabel *help=label(scroll,box(RZInset+4,y,w-8,75),note,RZTypeCaption,RZRegular,MUTED,0);
    help.numberOfLines=4;[self finish:y+H(help)];
}
@end
static void openWorthTrend(UIViewController *owner,NSString *key){
    if(owner.presentedViewController)return;
    RZWorthSheet *sheet=[RZWorthSheet new];sheet->account=key;
    showSheet(owner,sheet);
}
