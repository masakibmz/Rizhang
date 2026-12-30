#pragma once
#import "ReportGraph.h"
#import "CategoryTrend.h"

@interface LedgerReport:LedgerScreen<UIGestureRecognizerDelegate>{
    NSDictionary *grouped;
    NSArray *ranking,*records,*months,*window;
    NSString *focus,*period,*monthAnchor,*original,*originalPeriod;
    BOOL income,bars,scrubbed,annual;
    RZGraph *graph;
    UIView *details,*rankPanel,*focusPanel,*retiring;
    UILabel *periodTitle;
    UIImageView *periodCaret;
    NSDictionary *panelSource;
    NSString *panelKey;
    double start;
    UISegmentedControl *chartChoice;
    NSMutableArray *metrics,*captions;
    UILabel *budgetCaption;
    RZRollingAmount *budgetValue;
    UIView *budgetBar,*budgetTrack;
    CGPoint touch;
}
@end
@implementation LedgerReport
- (BOOL)scrollBelowStatusBar{return YES;}
// Chart scrubbing and arrows can move away from the globally selected date.
// Re-open the picker in the displayed month, and honor a return to Day even
// when the user selects exactly the same date that was selected before.
- (NSString *)pickerDate{return reportPickerDate(period,Day);}
- (void)pickDay{
    if(!annual){[super pickDay];return;}
    if(self.presentedViewController)return;
    feedback();
    NSMutableArray *options=[NSMutableArray new];
    for(NSString *year in reportYears(period,today()))[options addObject:F(@"%@年",year)];
    choose(self,@"选择年份",options,^(NSString *value){
        self->period=reportMonthInYear(self->period,N(prefix(value,4)));
        self->window=nil;[self updatePeriod];feedback();
    });
}
- (void)applyPickedDate:(NSString *)value{
    if(!EQ(period,prefix(value,7)))monthAnchor=nil;
    [super applyPickedDate:value];
}
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"统计";
}
- (void)layoutPageForWidthChange:(BOOL)newWidth{
    // Only width affects the graph and row layout. Changes to system bars
    // must not rebuild the report or restart the scroll during deceleration.
    if(newWidth||!graph){[self reload];return;}
    double end=hi(height,start+H(details)+bottom+16);
    if(scroll.contentSize.height!=end)scroll.contentSize=(CGSize){width,end};
}
- (void)draw{
    [self showHeader:RZReportTab title:@"统计"];
    if(!period||!EQ(monthAnchor,Day)){period=prefix(Day,7);months=nil;focus=nil;}
    monthAnchor=Day;window=nil;details=rankPanel=focusPanel=retiring=nil;panelSource=nil;panelKey=nil;
    RZMonthTools layout=monthTools(width);
    UISegmentedControl *scope=segments(@[@"按月",@"按年"],@"统计周期");
    scope.frame=box(layout.scopeX,RZTopCenter-18,layout.scopeWidth,36);scope.selectedSegmentIndex=annual?1:0;
    [scope addTarget:self action:@selector(changeScope:) forControlEvents:changedEvent];[pageHeader addSubview:scope];
    chartChoice=segments(@[symbol(@"chart.pie",16),symbol(@"chart.bar",16)],@"切换环图与柱状图");
    chartChoice.frame=box(layout.chartX,RZTopCenter-18,layout.chartWidth,36);chartChoice.selectedSegmentIndex=bars?1:0;
    [chartChoice addTarget:self action:@selector(chart) forControlEvents:changedEvent];[pageHeader addSubview:chartChoice];

    double h=layout.graphHeight;
    UIView *stage=block(scroll,box(RZInset,RZReportHeading,width-2*RZInset,layout.cardHeight),PAPER,RZRadiusCard);
    UIButton *picker=tap(stage,box(RZInset,3,layout.nav-RZInset-RZSpaceXS,RZAction),@"",self,@selector(pickDay),0);
    periodTitle=label(picker,picker.bounds,@"",RZTypeLead,RZSemibold,INK,0);
    periodCaret=glyph(picker,picker.bounds,@"chevron.down",11,MUTED);
    periodNavigator(stage,layout.nav,3,annual?@"今年":@"本月",self,@selector(prev:),annual);
    graph=[[RZGraph alloc]initWithFrame:box(RZSpaceS,RZReportPeriod+3,layout.graphWidth,h)];
    graph.opaque=NO;graph.backgroundColor=CLEAR;
    graph.tag=RZHorizontalSurface;graph->annual=annual;[stage addSubview:graph];
    [graph switchGraph:bars];
    graph->clear=tap(graph,box(W(graph)-42,h-50,40,40),@"清除选择",self,@selector(reset),0);
    roundView(graph->clear,20);graph->clear.backgroundColor=alpha(MUTED,.10);
    glyph(graph->clear,box(11,11,18,18),@"xmark",13,INK);
    // Vertical pans never have to wait out a long press. A deliberate
    // hold still lets the user trace a ring in any direction.
    UILongPressGestureRecognizer *press=[[UILongPressGestureRecognizer alloc]initWithTarget:self action:@selector(trackRing:)];
    press.minimumPressDuration=.24;press.allowableMovement=8;press.delegate=self;[graph addGestureRecognizer:press];
    UIPanGestureRecognizer *pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(trackChart:)];
    pan.maximumNumberOfTouches=1;pan.delegate=self;[graph addGestureRecognizer:pan];
    [scroll.panGestureRecognizer requireGestureRecognizerToFail:pan];
    UITapGestureRecognizer *click=[[UITapGestureRecognizer alloc]initWithTarget:self action:@selector(point:)];
    click.delegate=self;[click requireGestureRecognizerToFail:press];[graph addGestureRecognizer:click];
    double y=RZReportHeading+layout.cardHeight+RZSpaceM;
    UIView *strip=block(scroll,box(RZInset,y,width-2*RZInset,RZReportSummary),PAPER,RZRadiusCard);
    metrics=[NSMutableArray new];captions=[NSMutableArray new];double w=(W(strip)-10)/3;
    for(int i=0;i<3;i++){
       UIButton *b=tap(strip,box(5+i*w,5,w,RZReportSummary-10),(@[@"支出",@"收入",@"结余"])[i],self,@selector(selectKind:),i);
       [captions addObject:block(b,box(2,7,w-4,20),CLEAR,0)];
       if(i==2)b.accessibilityLabel=annual?@"结余，查看全年明细":@"结余，查看本月明细";
       RZRollingAmount *v=rollingAmount(b,box(4,29,w-8,28),RZTypeBody,i==2?INK:receiptTint(i),1);
       [metrics addObject:v];roundView(b,RZRadiusItem);
    }
    start=y+RZReportSummary+RZSpaceM;budgetCaption=budgetValue=nil;budgetTrack=budgetBar=nil;
    if(!annual&&N(Book[@"budget"])>0){
        UIView *budget=tap(scroll,box(RZPageInset,start,width-2*RZPageInset,64),@"查看月度预算",self,@selector(budget),0);
        elevatedStyle(budget,RZSectionRadius,RZCardShadow);
        budgetCaption=label(budget,box(14,6,W(budget)*.4,31),@"",14,.25,MUTED,0);
        budgetValue=rollingAmount(budget,box(W(budget)*.41,5,W(budget)*.59-14,32),RZTypeLead,INK,2);
        budgetTrack=block(budget,box(14,44,W(budget)-28,6),alpha(MUTED,.14),3);
        budgetTrack.userInteractionEnabled=NO;
        budgetBar=block(budgetTrack,box(0,0,0,6),ORANGE,3);
        start+=74;
    }
    graph->summaryLabels=budgetValue?[metrics arrayByAddingObject:budgetValue]:metrics;
    [self updatePeriod];
}
- (void)changeScope:(UISegmentedControl *)control{
    BOOL next=control.selectedSegmentIndex==1;
    if(next==annual)return;
    annual=next;months=nil;window=nil;
    // The scope changes the data resolution, not the selected category
    // or the day being browsed in the other tabs.
    [self reload];appear(graph,RZSpaceXS);feedback();
}
- (void)chart{
    BOOL next=chartChoice.selectedSegmentIndex==1;
    if(bars==next)return;
    bars=next;[graph switchGraph:bars];feedback();
}
- (void)prev:(UIButton *)b{
    if(annual){
        period=b.tag?reportMonthInYear(period,N(prefix(period,4))+b.tag):prefix(today(),7);
        window=nil;
    }else{
        period=prefix(b.tag?shift(F(@"%@-01",period),b.tag,YES):today(),7);
        if(!bars)months=nil;
    }
    [self updatePeriod];feedback();
}
- (void)selectKind:(UIButton *)b{
    if(b.tag==2){[self periodDetails];return;}
    if(income!=(b.tag==1))window=nil;
    income=b.tag==1;focus=nil;[self updatePeriod];feedback();
}
- (void)updatePeriod{
    if(annual){
        months=@[prefix(period,4)];
        if(!window)window=@[annualReport(period,income)];
    }else if(![months containsObject:period]){
       NSMutableArray *dates=[NSMutableArray new];
       for(long j=-5;j<=0;j++)[dates addObject:prefix(shift(F(@"%@-01",period),j,YES),7)];
       months=dates;window=nil;
    }
    if(!window)window=monthWindow(months,income);
    NSInteger active=annual?0:[months indexOfObject:period];
    NSDictionary *summary=window[active];
    NSString *title=annual?F(@"%@年",prefix(period,4)):F(@"%@年%ld月",prefix(period,4),N(piece(period,5,2)));
    periodTitle.text=title;
    UIView *picker=periodTitle.superview;
    double titleW=lo(W(picker)-20,[periodTitle sizeThatFits:(CGSize){500,RZAction}].width+1);
    periodTitle.frame=box(0,0,titleW,RZAction);periodCaret.frame=box(titleW+4,0,16,RZAction);
    picker.accessibilityLabel=F(@"%@，%@",title,annual?@"选择年份":@"选择月份");
    grouped=summary[@"groups"];records=summary[@"rows"];ranking=summary[@"ranking"];
    if(budgetCaption){
        long cap=N(Book[@"budget"]),spent=budgetSpent(records),left=cap-spent;
        BOOL over=!Hidden&&left<0;
        budgetCaption.text=over?@"超出月度预算":@"本月预算剩余";
        long amount=over?-left:left;
        [budgetValue moveTo:amount];
        budgetValue.textColor=over?semantic(RZNegative):INK;
        budgetTrack.hidden=Hidden;
        budgetBar.backgroundColor=over?semantic(RZNegative):ORANGE;
        double length=W(budgetTrack)*hi(0,lo(1,(double)spent/hi(1,cap)));
        rzAnimate(details&&easeOn()?MotionSpec.settle:0,0,^{self->budgetBar.frame=box(0,0,length,6);},nil);
        budgetCaption.superview.accessibilityLabel=F(@"%@ %@，预算 %@",budgetCaption.text,money(amount),money(cap));
    }
    long n[]={N(summary[@"expense"]),N(summary[@"income"]),N(summary[@"income"])-N(summary[@"expense"])};
    RZPeriodChange delta=periodChange(annual?prefix(period,4):period,(Totals){n[1],n[0]},records.count>0);
    for(int k=0;k<3;k++){
       RZRollingAmount *l=metrics[k];[l moveTo:n[k]];
       BOOL selected=k==(income?1:0);
       selectionStyle(l.superview,selected,CLEAR,RZRadiusItem);
       NSString *name=(@[@"支出",@"收入",@"结余"])[k];
       long change=k?delta.in:delta.out;
       if(k==2){
           UIView *heading=captions[k];empty(heading);heading.userInteractionEnabled=NO;
           UILabel *textView=label(heading,heading.bounds,name,RZTypeCaption,RZMedium,MUTED,1);
           fitChevron(textView,glyph(heading,heading.bounds,@"chevron.right",11,MUTED));
       }else metricCaption(captions[k],name,change,delta.available,annual,YES);
       if(k<2){
           NSString *comparison=delta.available?F(@"，较%@%@%@",annual?@"上年":@"上月",change>0?@"增加":change<0?@"减少":@"",differenceText(change)):@"";
           l.superview.accessibilityLabel=F(@"%@，%@%@%@",name,money(n[k]),comparison,selected?@"，已选中":@"");
       }else l.superview.accessibilityLabel=F(@"结余，%@，查看%@明细",money(n[k]),annual?@"全年":@"本月");
    }
    graph->data=window;graph->dates=months;graph->active=active;graph->income=income;
    graph->yearMonth=N(piece(period,5,2))-1;
    [graph retarget:focus duration:details?MotionSpec.period:0];[self updateRows];
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)finger{
    if([graph switching]||scroll.dragging||[finger.view isDescendantOfView:graph->clear])return NO;
    if([g isKindOfClass:[UITapGestureRecognizer class]])return YES;
    if(bars)return [g isKindOfClass:[UIPanGestureRecognizer class]];
    return [graph sectorAt:[finger locationInView:graph] inner:70]!=nil;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    if([graph switching]||scroll.dragging)return NO;
    if(![g isKindOfClass:[UIPanGestureRecognizer class]])return YES;
    UIPanGestureRecognizer *pan=(UIPanGestureRecognizer *)g;
    return reportHorizontalDrag([pan translationInView:graph],[pan velocityInView:graph]);
}
- (void)chooseFocus:(NSString *)key{
    if(key==focus||EQ(key,focus))return;
    focus=key;[graph retarget:focus duration:MotionSpec.focus];[self updateRows];feedback();
}
- (void)trackRing:(UIGestureRecognizer *)g{
    CGPoint p=[g locationInView:graph];
    if(g.state==1){
        original=focus;touch=p;scrubbed=[g isKindOfClass:[UIPanGestureRecognizer class]];
        NSString *key=[graph sectorAt:p inner:scrubbed?48:70];
        if(key)[self chooseFocus:key];
    }else if(g.state==2){
        if(fabs(p.x-touch.x)>6||fabs(p.y-touch.y)>6)scrubbed=YES;
        NSString *key=[graph sectorAt:p inner:48];
        if(key&&scrubbed)[self chooseFocus:key];
    }else{
        if(g.state!=3)[self chooseFocus:original];
        else if(!scrubbed&&EQ(focus,original))[self chooseFocus:nil];
        original=nil;
    }
}
- (void)column:(long)index key:(NSString *)key{
    if(annual){
       if(index<0||index>=RZChartMonths)return;
       if(index==graph->yearMonth){
           if(key)[self chooseFocus:EQ(key,focus)?nil:key];
           return;
       }
       period=F(@"%@-%02ld",prefix(period,4),index+1);
       [graph selectYearMonth:index];feedback();return;
    }
    if(!EQ(period,months[index])){
       period=months[index];if(!focus)focus=key;[self updatePeriod];feedback();
    }else if(key)[self chooseFocus:EQ(key,focus)?nil:key];
}
- (void)trackChart:(UIPanGestureRecognizer *)g{
    if(!bars){[self trackRing:g];return;}
    if(g.state==1)originalPeriod=period;
    if(g.state<=3)[self column:[graph columnAt:[g locationInView:graph]] key:nil];
    else if(originalPeriod&&!EQ(period,originalPeriod)){
        period=originalPeriod;
        if(annual)[graph selectYearMonth:N(piece(period,5,2))-1];
        else [self updatePeriod];
    }
    if(g.state>=3)originalPeriod=nil;
}
- (void)point:(UIGestureRecognizer *)g{
    if([graph switching])return;
    CGPoint p=[g locationInView:graph];
    if(bars){[self column:[graph columnAt:p] key:[graph barPartAt:p]];return;}
    double x=p.x-W(graph)*.5,y=p.y-H(graph)*.5;
    if(x*x+y*y<H(graph)*H(graph)*.065){
        if(focus)[self full];
        else{
           NSArray *items=window[graph->active][@"included"];
           if(items.count){
               NSString *scope=annual?prefix(period,4):period;BOOL incoming=income;
               NSString *title=annual?F(@"%@年%@",scope,income?@"收入":@"支出"):income?@"本月收入":@"本月支出";
               openFilteredList(self,items,title,^BOOL(NSDictionary *row){
                   return [row[@"date"] hasPrefix:scope]&&reportValue(row,incoming)!=0;
               });
           }
        }
        return;
    }
    NSString *key=[graph sectorAt:p inner:70];if(key)[self chooseFocus:EQ(key,focus)?nil:key];
}
- (void)pick:(UIButton *)btn{
    if(btn.tag<0||btn.tag>=ranking.count)return;
    [self chooseFocus:ranking[btn.tag]];
    double target=reportDetailsOffset(start);
    if(scroll.contentOffset.y>target)[scroll setContentOffset:(CGPoint){0,lo(scrollLimit(scroll),target)} animated:easeOn()];
}
- (void)reset{[self chooseFocus:nil];}
- (void)periodDetails{
    NSString *scope=annual?prefix(period,4):period;
    openFilteredList(self,records,annual?F(@"%@年明细",scope):F(@"%@ 明细",scope),^BOOL(NSDictionary *row){
        return [row[@"date"] hasPrefix:scope];
    });
}
- (void)trends{
    openCategoryTrend(self,focus?:ranking.firstObject,nil,income,period,nil);
}
- (void)full{
    if(!focus)return;
    NSString *scope=annual?F(@"%@年",prefix(period,4)):period;
    openCategoryList(self,graph->selection[@"rows"],F(@"%@ · %@",scope,reportTitle(focus,income)),focus,nil,income,annual?prefix(period,4):period);
}
- (void)categoryHeading:(NSDictionary *)section{
    double cardW=W(details);
    NSString *name=F(@"%@明细",reportTitle(focus,income));
    NSString *total=money(N(section[@"v"]));
    UIView *line=block(details,box(0,4,cardW-RZPageInset-RZAction,44),CLEAR,0);
    UILabel *caption=sectionTitle(line,RZPageInset,0,100,name);
    UILabel *amount=amountLabel(line,box(0,0,100,RZAction),total,RZTypeLead,RZBold,receiptTint(income),0);
    amount.minimumScaleFactor=.48;
    amount.accessibilityLabel=F(@"%@合计，%@",annual?@"全年":@"本月",total);
    RZDetailHeading size=reportHeading(cardW,[caption sizeThatFits:(CGSize){1200,44}].width+1,
                                       [amount sizeThatFits:(CGSize){1200,44}].width+2);
    caption.frame=box(RZPageInset,0,size.title,44);amount.frame=box(size.x,0,size.amount,44);
}
- (void)buildRows{
   double cardW=width-2*RZPageInset;
   details=block(scroll,box(RZPageInset,start,cardW,100),PAPER,RZSectionRadius);
   double y=RZSectionHeight;
   if(focus){
     NSDictionary *section=graph->selection;
     [self categoryHeading:section];
     UIButton *trend=tap(details,box(RZInset,y,cardW-2*RZInset,RZAction),@"收支趋势，按月或按年查看此分类和二级分类",
                         self,@selector(trends),0);
     trend.backgroundColor=selectionTint();roundView(trend,RZRadiusItem);
     glyph(trend,box(12,0,22,RZAction),@"chart.bar.fill",16,ORANGE);
     label(trend,box(42,0,W(trend)-176,RZAction),@"收支趋势",RZTypeValue,RZSemibold,ORANGE,0);
     trailingValue(trend,box(W(trend)-125,0,109,RZAction),@"按月 · 按年",RZTypeNote,RZMedium,MUTED);
     y+=RZAction+RZSpaceXS;
     NSArray *rs=section[@"rows"];
     if(!rs.count){
        emptyState(details,box(0,y,cardW,RZEmptyHeight),@"square.grid.2x2",annual?@"该年此分类暂无记录":@"该月此分类暂无记录",
                   @"换一个分类，或切换统计周期",@"查看全部分类",self,@selector(reset));y+=RZEmptyHeight;
     }
     sectionIcon(details,cardW-RZPageInset-RZAction,4,@"square.grid.2x2",@"全部分类",self,@selector(reset),0);
     for(int j=0;j<rs.count&&j<12;j++){
       UIView *base=block(details,box(0,y,cardW,RZRecordRow),CLEAR,0);
       [self row:rs[j] inView:base offset:0 split:j>0];y+=RZRecordRow;
     }
     if(rs.count>12){button(details,box(RZInset,y,cardW-2*RZInset,48),F(@"全部 %lu 笔",rs.count),ORANGE,15,self,@selector(full),0);y+=48;}
   }else{
     sectionTitle(details,RZPageInset,4,cardW-2*RZPageInset-146,@"分类排行");
     button(details,box(cardW-RZPageInset-140,4,88,RZAction),@"收支趋势",ORANGE,RZTypeValue,self,@selector(trends),0);
     sectionIcon(details,cardW-RZPageInset-RZAction,4,@"list.bullet.rectangle",annual?@"全年明细":@"本月明细",self,@selector(periodDetails),0);
     if(!ranking.count){
        NSString *title=F(@"%@还没有%@",annual?@"该年":@"本月",income?@"收入":@"支出");
        emptyState(details,box(0,y,cardW,RZEmptyHeight),@"chart.pie",title,@"可切换统计周期查看已有记录",@"记一笔",self,@selector(startEntry));y+=RZEmptyHeight;
     }
     long j=0;double total=N(window[graph->active][@"total"]);
     for(NSString *c in ranking){
       long value=N(grouped[c][@"v"]);double frac=hi(0,value)/hi(1,total);
       UIButton *b=tap(details,box(RZInset,y,cardW-2*RZInset,RZRankHeight),reportTitle(c,income),self,@selector(pick:),j);
       RZRankColumns col=reportRankColumns(W(b));
       tile(b,0,17,42,c);
       label(b,box(col.textX,10,col.name,26),reportTitle(c,income),RZTypeBody,RZSemibold,INK,0);
       amountLabel(b,box(col.priceX,10,col.price,26),money(value),RZTypeBody,RZBold,receiptTint(income),2);
       label(b,box(col.percentX,39,51,20),F(@"%.1f%%",frac*100),RZTypeCaption,RZMedium,MUTED,2);
       UIView *track=block(b,box(col.textX,47,col.track,4),alpha(MUTED,.11),2);
       track.userInteractionEnabled=NO;
       if(frac>0)block(track,box(0,0,col.track*frac,4),rgb(dialInk(c)),2);
       b.accessibilityLabel=F(@"%@，%@，%.1f%%",reportTitle(c,income),money(value),frac*100);
       disclosure(b,box(W(b)-14,10,14,26));
       y+=RZRankHeight;j++;
     }
   }
   details.frame=box(RZPageInset,start,cardW,y+RZSpaceS);
}
- (void)updateRows{
    // Retain at most the ranking and the most recent detail for this period.
    // Reversing a disclosure retargets those views without delayed row cascades.
    UIView *out=details;
    NSDictionary *source=window[graph->active];
    if(panelSource!=source){
        rankPanel=focusPanel=nil;panelKey=nil;panelSource=source;
    }
    BOOL focused=focus!=nil;
    details=focused?(EQ(panelKey,focus)?focusPanel:nil):rankPanel;
    BOOL fresh=!details;
    if(fresh){
        [self buildRows];
        if(focused){focusPanel=details;panelKey=focus;}
        else rankPanel=details;
    }
    UIView *incoming=details;
    [self finish:start+H(incoming)];
    if(out==incoming)return;
    if(retiring!=incoming)[retiring removeFromSuperview];
    retiring=out;
    BOOL animate=out&&motionLevel()!=RZMotionOff&&self.view.window;
    if(!incoming.superview)[scroll addSubview:incoming];
    [scroll bringSubviewToFront:incoming];
    out.userInteractionEnabled=NO;incoming.userInteractionEnabled=YES;
    double shift=animate&&easeOn()?(focused?RZSpaceM:-RZSpaceM):0;
    if(animate&&fresh){incoming.alpha=.45;incoming.transform=transform(0,1,0,shift);}
    rzAnimate(animate?MotionSpec.focus:0,0,^{
        out.alpha=0;out.transform=transform(0,1,0,-shift);
        incoming.alpha=1;incoming.transform=transform(0,1,0,0);
    },^(BOOL done){
        if(out==self->retiring&&out!=self->details){
            [out removeFromSuperview];self->retiring=nil;
        }
    });
}
@end
