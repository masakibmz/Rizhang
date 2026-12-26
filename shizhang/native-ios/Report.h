#pragma once
#import "ReportGraph.h"

@interface LedgerReport:LedgerScreen<UIGestureRecognizerDelegate,UIScrollViewDelegate>{
    NSDictionary *grouped;
    NSArray *ranking,*records,*months,*window;
    NSString *focus,*period,*monthAnchor,*original;
    BOOL income,bars,scrubbed;
    RZGraph *graph;
    UIView *details,*leaving,*tools,*rule;
    double start;
    UISegmentedControl *chartChoice;
    NSMutableArray *metrics;
    UILabel *budgetCaption,*budgetValue;
    UIView *budgetBar,*budgetTrack;
    CGPoint touch;
}
@end
@implementation LedgerReport
- (BOOL)canSwipeBack{return focus!=nil;}
- (void)swipeBack{[self chooseFocus:nil];}
- (BOOL)scrollBelowStatusBar{return YES;}
// Chart scrubbing and arrows can move away from the globally selected date.
// Re-open the picker in the displayed month, and honor a return to Day even
// when the user selects exactly the same date that was selected before.
- (NSString *)pickerDate{return reportPickerDate(period,Day);}
- (void)applyPickedDate:(NSString *)value{
    if(!EQ(period,prefix(value,7)))monthAnchor=nil;
    [super applyPickedDate:value];
}
- (void)viewDidLoad{
    [super viewDidLoad];
    [self installReturnPan];
    scroll.bounces=YES;
    scroll.delegate=self;
}
- (void)layoutPageForWidthChange:(BOOL)newWidth{
    // Only width affects the graph and row layout. Changes to system bars
    // must not rebuild the report or restart the scroll during deceleration.
    if(newWidth||!graph){[self reload];return;}
    double end=hi(height,start+H(details)+bottom+16);
    if(scroll.contentSize.height!=end)scroll.contentSize=(CGSize){width,end};
    [self scrollViewDidScroll:scroll];
}
- (void)scrollViewDidScroll:(UIScrollView *)v{
    if(!tools)return;
    double y=reportToolsY(v.contentOffset.y);
    if(tools.frame.origin.y!=y)tools.frame=box(0,y,width,RZReportTools);
    BOOL hide=v.contentOffset.y<=0;
    if(rule.hidden!=hide)rule.hidden=hide;
}
- (void)draw{
    [self showHeader:RZReportTab title:nil];
    if(!period||!EQ(monthAnchor,Day)){period=prefix(Day,7);months=nil;focus=nil;}
    monthAnchor=Day;window=nil;details=leaving=nil;
    RZMonthTools layout=monthTools(width);
    tools=block(scroll,box(0,RZReportHeading,width,RZReportTools),pageTint(),0);
    monthNavigator(tools,layout.margin,0,@"本月",self,@selector(prev:));
    chartChoice=[[UISegmentedControl alloc] initWithItems:@[symbol(@"chart.pie",16),symbol(@"chart.bar",16)]];
    chartChoice.frame=box(layout.chartX,4,layout.chartWidth,36);chartChoice.selectedSegmentIndex=bars?1:0;
    chartChoice.accessibilityLabel=@"切换饼图与柱状图";
    [chartChoice addTarget:self action:@selector(chart) forControlEvents:changedEvent];[tools addSubview:chartChoice];
    rule=block(tools,box(20,RZReportTools-.5,width-40,.5),[UIColor separatorColor],0);
    double y=RZReportHeading+RZReportTools;
    double h=lo(300,width*.71);
    graph=[[RZGraph alloc]initWithFrame:box(20,y,width-40,h)];graph.opaque=NO;graph.backgroundColor=CLEAR;
    graph.tag=RZHorizontalSurface;[scroll addSubview:graph];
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
    y+=h+11;
    UIView *strip=block(scroll,box(RZPageInset,y,width-2*RZPageInset,75),selectionTint(),RZSectionRadius);
    metrics=[NSMutableArray new];double w=(W(strip)-10)/3;
    for(int i=0;i<3;i++){
       UIButton *b=tap(strip,box(5+i*w,5,w,65),(@[@"支出",@"收入",@"结余"])[i],self,@selector(selectKind:),i);
       label(b,box(1,7,w-2,20),b.accessibilityLabel,13,.16,MUTED,1);
       if(i==2)b.accessibilityLabel=@"结余，查看本月明细";
       UILabel *v=label(b,box(4,29,w-8,28),@"",16,.44,i==2?INK:receiptTint(i),1);
       [metrics addObject:v];roundView(b,17);
    }
    start=y+88;budgetCaption=budgetValue=nil;budgetTrack=budgetBar=nil;
    if(N(Book[@"budget"])>0){
        UIView *budget=tap(scroll,box(RZPageInset,start,width-2*RZPageInset,64),@"查看月度预算",self,@selector(budget),0);
        budget.backgroundColor=plain();roundView(budget,RZSectionRadius);
        budgetCaption=label(budget,box(14,6,W(budget)*.4,31),@"",14,.25,MUTED,0);
        budgetValue=label(budget,box(W(budget)*.41,5,W(budget)*.59-14,32),@"",18,.48,INK,2);
        budgetTrack=block(budget,box(14,44,W(budget)-28,6),alpha(MUTED,.14),3);
        budgetTrack.userInteractionEnabled=NO;
        budgetBar=block(budgetTrack,box(0,0,0,6),ORANGE,3);
        start+=74;
    }
    [self updateMonth];
    [self scrollViewDidScroll:scroll];
}
- (void)chart{
    BOOL next=chartChoice.selectedSegmentIndex==1;
    if(bars==next)return;
    bars=next;[graph switchGraph:bars];feedback();
}
- (void)prev:(UIButton *)b{
    period=prefix(b.tag?shift(F(@"%@-01",period),b.tag,YES):today(),7);focus=nil;
    if(!bars)months=nil;
    [self updateMonth];feedback();
}
- (void)selectKind:(UIButton *)b{
    if(b.tag==2){[self monthDetails];return;}
    if(income!=(b.tag==1))window=nil;
    income=b.tag==1;focus=nil;[self updateMonth];feedback();
}
- (void)updateMonth{
    if(![months containsObject:period]){
       NSMutableArray *dates=[NSMutableArray new];
       for(long j=-5;j<=0;j++)[dates addObject:prefix(shift(F(@"%@-01",period),j,YES),7)];
       months=dates;window=nil;
    }
    if(!window)window=monthWindow(months,income);
    NSInteger active=[months indexOfObject:period];NSDictionary *month=window[active];
    NSString *monthTitle=F(@"%@年%ld月",prefix(period,4),N(piece(period,5,2)));
    [pageHeader displayTitle:monthTitle];
    grouped=month[@"groups"];records=month[@"rows"];ranking=month[@"ranking"];
    if(budgetCaption){
        long cap=N(Book[@"budget"]),spent=budgetSpent(records),left=cap-spent;
        BOOL over=!Hidden&&left<0;
        budgetCaption.text=over?@"超出月度预算":@"本月预算剩余";
        budgetValue.text=money(over?-left:left);
        budgetValue.textColor=over?[UIColor systemRedColor]:INK;
        budgetTrack.hidden=Hidden;
        budgetBar.backgroundColor=over?[UIColor systemRedColor]:ORANGE;
        budgetBar.frame=box(0,0,W(budgetTrack)*hi(0,lo(1,(double)spent/hi(1,cap))),6);
        budgetCaption.superview.accessibilityLabel=F(@"%@ %@，预算 %@",budgetCaption.text,budgetValue.text,money(cap));
    }
    if(focus&&!grouped[focus]&&!(EQ(focus,remainingKey)&&N(month[@"positive"])>7))focus=nil;
    long n[]={N(month[@"expense"]),N(month[@"income"]),N(month[@"income"])-N(month[@"expense"])};
    for(int k=0;k<3;k++){
       UILabel *l=metrics[k];l.text=money(n[k]);l.superview.backgroundColor=(k==(income?1:0))?plain():CLEAR;
    }
    graph->data=window;graph->dates=months;graph->active=active;graph->income=income;
    [graph retarget:focus duration:details?.515:0];[self updateRows];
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
    focus=key;[graph retarget:focus duration:.235];[self updateRows];feedback();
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
    if(!EQ(period,months[index])){
       period=months[index];focus=key;[self updateMonth];feedback();
    }else if(key)[self chooseFocus:EQ(key,focus)?nil:key];
}
- (void)trackChart:(UIPanGestureRecognizer *)g{
    if(!bars){[self trackRing:g];return;}
    if(g.state<=3)[self column:[graph columnAt:[g locationInView:graph]] key:nil];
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
           if(items.count)openList(self,items,income?@"本月收入":@"本月支出");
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
- (NSDictionary *)section{
    if(!focus)return nil;
    for(NSDictionary *p in graph->parts)if(EQ(p[@"name"],focus))return p;
    return grouped[focus];
}
- (void)monthDetails{openList(self,records,F(@"%@ 明细",period));}
- (void)full{openList(self,[self section][@"rows"],reportTitle(focus,income));}
- (void)updateRows{
   [leaving removeFromSuperview];leaving=details;
   details=block(scroll,box(0,start,width,100),plain(),RZSectionRadius);
   double y=RZSectionHeight;
   sectionTitle(details,RZPageInset,4,width-2*RZPageInset-56,focus?F(@"%@明细",reportTitle(focus,income)):income?@"收入分类":@"支出分类");
   if(focus){
     NSArray *rs=[self section][@"rows"];
     sectionIcon(details,width-RZPageInset-RZAction,4,@"square.grid.2x2",@"全部分类",self,@selector(reset),0);
     for(int j=0;j<rs.count&&j<12;j++){
       UIView *base=block(details,box(6,y,width-12,69),CLEAR,0);
       [self row:rs[j] inView:base offset:0 split:j>0];y+=69;
     }
     if(rs.count>12){button(details,box(18,y,width-36,48),F(@"全部 %lu 笔",rs.count),ORANGE,15,self,@selector(full),0);y+=48;}
   }else{
     sectionIcon(details,width-RZPageInset-RZAction,4,@"list.bullet.rectangle",@"本月明细",self,@selector(monthDetails),0);
     if(!ranking.count){label(details,box(20,y,width-40,50),@"本月暂无记录",15,.12,MUTED,1);y+=50;}
     long j=0;double total=N(window[graph->active][@"total"]);
     for(NSString *c in ranking){
       long value=N(grouped[c][@"v"]);double frac=hi(0,value)/hi(1,total);
       UIButton *b=tap(details,box(18,y,width-36,68),reportTitle(c,income),self,@selector(pick:),j);
       UIColor *color=rgb(dialInk(c));
       tile(b,3,14,39,c);
       label(b,box(55,9,width-212,25),F(@"%@   %.1f%%",reportTitle(c,income),frac*100),15,.3,INK,0);
       block(b,box(55,43,width-218,5),alpha(MUTED,.15),2.5);
       if(frac>0)block(b,box(55,43,(width-218)*frac,5),color,2.5);
       label(b,box(W(b)-115,14,98,36),money(value),16,.4,receiptTint(income),2);
       glyph(b,box(W(b)-15,14,15,36),@"chevron.right",11,MUTED);
       y+=68;j++;
     }
   }
   details.frame=box(0,start,width,hi(48,y));[self finish:start+y];
   [scroll bringSubviewToFront:tools];
   UIView *out=leaving,*incoming=details;out.userInteractionEnabled=NO;
   if(!out||!easeOn()){[out removeFromSuperview];leaving=nil;return;}
   double direction=focus?1:-1;
   [UIView animateWithDuration:.145 animations:^{out.alpha=0;out.transform=transform(0,.987,0,-11*direction);}
        completion:^(BOOL ok){[out removeFromSuperview];if(self->leaving==out)self->leaving=nil;}];
   long i=0;
   for(UIView *v in incoming.subviews){
       if(i>=9)break;
       v.alpha=0;v.transform=transform(0,1,0,19*direction);
       [UIView animateWithDuration:.31 delay:.045+.018*lo(i,5) usingSpringWithDamping:.91 initialSpringVelocity:0 options:6 animations:^{
           v.alpha=1;v.transform=transform(0,1,0,0);
       } completion:nil];i++;
   }
}
@end
