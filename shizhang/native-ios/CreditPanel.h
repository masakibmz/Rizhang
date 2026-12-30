#pragma once
// The balance controls credit utilization. The statement controls billing.
// A missing opening balance is never silently converted to a known one.
typedef struct {NSInteger used,left,excess;double fraction;BOOL known,estimated;} RZCreditUsage;
static RZCreditUsage creditUsage(NSInteger limit,BOOL known,NSInteger balance,BOOL automatic,NSInteger billed,NSInteger unbilled){
    RZCreditUsage u={0};
    if(limit<=0||(!known&&!automatic))return u;
    u.known=YES;u.estimated=!known;
    u.used=known?(balance<0?-balance:0):(billed>0?billed:0)+(unbilled>0?unbilled:0);
    u.left=limit>u.used?limit-u.used:0;
    u.excess=u.used>limit?u.used-limit:0;
    u.fraction=lo(1,(double)u.used/limit);
    return u;
}
enum { RZCreditSummaryHeight=138,RZCreditLimitHeight=114,RZCyclePageSize=12 };
static NSString *creditDateRange(NSDictionary *cycle){
    if(N(cycle[@"manual"]))return text(cycle[@"due"]).length?F(@"原手动账单 · %@ 到期",cycle[@"due"]):@"原手动账单";
    return F(@"%@ 至 %@",text(cycle[@"start"]),text(cycle[@"end"]));
}
static NSString *creditDueStatus(NSString *key,NSDictionary *bill,NSInteger rest){
    NSString *due=text(bill[@"due"]),*now=today();
    if(!bill[@"amount"]&&due.length&&[due compare:now]<=0)
        return paymentOnDay(key,due)?@"当日已记还款":@"本期金额待核对";
    if(bill[@"amount"]&&!rest){
        if(N(bill[@"amount"]))return @"本期已还清";
        return N(bill[@"unbilled"])?@"尚有未出账":@"本期无应还";
    }
    return creditDueCaption(bill,now);
}
static void creditMetric(UIView *host,double x,double y,double width,NSString *name,NSString *value,UIColor *ink){
    label(host,box(x,y,width,20),name,RZTypeCaption,RZRegular,MUTED,0);
    amountLabel(host,box(x,y+20,width,28),value,RZTypeLead,RZBold,ink,0);
}
static void creditSummary(UIView *card,NSString *key,NSDictionary *bill,BOOL automatic,BOOL past,BOOL disclosureVisible){
    double w=W(card),pad=RZSpaceL,inner=w-2*pad;
    BOOL known=bill[@"amount"]!=nil;
    NSInteger rest=automatic?N(bill[@"remaining"]):outstandingCredit(key,bill);
    NSInteger paid=automatic?N(bill[@"paid"]):N(bill[@"amount"])-rest;
    NSString *status=creditDueStatus(key,bill,rest);
    BOOL urgent=rest>0&&text(bill[@"due"]).length&&civilDay(bill[@"due"])-civilDay(today())<=3;
    BOOL carried=!past&&N(bill[@"carry"])>0;
    NSString *first=past?@"剩余应还":carried?@"应还含往期":@"本期应还";
    NSString *total=known?money(rest):@"待填写";
    NSString *settled=known?money(paid):@"—";
    NSString *other=past?money(N(bill[@"amount"])):automatic?money(N(bill[@"unbilled"])):@"自动账期可查";
    NSString *second=past?@"账单金额":@"未出账";
    label(card,box(pad,10,86,22),first,RZTypeNote,RZMedium,MUTED,0);
    double icon=disclosureVisible?RZDisclosure+RZSpaceS:0;
    label(card,box(pad+90,10,inner-90-icon,22),status,RZTypeCaption,RZMedium,urgent?semantic(RZNegative):MUTED,2);
    if(disclosureVisible)disclosure(card,box(w-pad-RZDisclosure,10,RZDisclosure,22));
    amountLabel(card,box(pad,31,inner,38),total,known?RZTypeTitle:RZTypeSection,RZHeavy,rest?receiptTint(NO):INK,0);
    separator(card,pad,73);
    double col=(inner-RZSpaceM)*.5;
    creditMetric(card,pad,79,col,carried?@"本期已还":@"已还款",settled,INK);
    creditMetric(card,pad+col+RZSpaceM,79,col,second,other,automatic?INK:MUTED);
    card.accessibilityLabel=F(@"%@ %@，%@，已还款 %@，%@ %@%@",first,total,status,settled,second,other,
        disclosureVisible?@"，查看账期和还款记录":@"");
}
// One repayment can span multiple cycles. The view shows the allocation
// only; opening the untouched record shows the full amount and any fee.
@interface RZAppliedCell:UITableViewCell
@property(strong) RowButton *entry;
@end
@implementation RZAppliedCell @end
@interface RZAppliedList:LedgerScreen<UITableViewDataSource>{
 @public NSString *key,*periodID;
 @private NSDictionary *cycle;
 @private UITableView *table;
}
@end
@implementation RZAppliedList
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"关联还款";
    table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];
    boundScroll(table);table.rowHeight=table.estimatedRowHeight=RZRecordRow;table.separatorStyle=0;
    table.clipsToBounds=YES;table.dataSource=self;
    [self.view addSubview:table];
    if(returnHandler)[table.panGestureRecognizer requireGestureRecognizerToFail:returnHandler->pan];
}
- (void)draw{
    double w=width-2*RZInset;
    NSDictionary *bill=creditStatement(key);
    cycle=periodID?nil:bill;
    if(periodID)for(NSDictionary *item in bill[@"cycles"])
        if(EQ(periodID,item[@"id"])){cycle=item;break;}
    table.hidden=![(NSArray *)cycle[@"payments"] count];
    if(table.hidden){
        emptyState(scroll,box(RZInset,top,w,RZEmptyHeight),@"creditcard",@"暂无关联还款",nil,@"返回账期",self,@selector(close));
        [self finish:top+RZEmptyHeight];return;
    }
    label(scroll,box(RZInset,top,w,26),@"本期已抵扣",RZTypeCaption,RZRegular,MUTED,0);
    amountLabel(scroll,box(RZInset,top+24,w,40),money(N(cycle[@"paid"])),RZTypeTitle,RZHeavy,INK,0);
    label(scroll,box(RZInset,top+67,w,24),@"金额按本期实际抵扣显示，点按查看原还款。",RZTypeCaption,RZRegular,MUTED,0);
    double y=top+100;
    double maxH=hi(RZRecordRow,height-bottom-y-RZSpaceL);
    table.frame=box(RZInset,y,w,lo(maxH,[(NSArray *)cycle[@"payments"] count]*RZRecordRow));
    surfaceStyle(table,RZRadiusCard);[table reloadData];
}
- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section{
    return [(NSArray *)cycle[@"payments"] count];
}
- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path{
    RZAppliedCell *cell=(RZAppliedCell *)[view dequeueReusableCellWithIdentifier:@"applied"];
    if(!cell){
        cell=[[RZAppliedCell alloc]initWithStyle:0 reuseIdentifier:@"applied"];
        cell.selectionStyle=0;cell.backgroundColor=PAPER;
    }
    if(!cell.entry||W(cell.entry)!=W(view)){
        [cell.entry.superview removeFromSuperview];
        UIView *host=block(cell.contentView,box(0,0,W(view),RZRecordRow),CLEAR,0);
        cell.entry=[self newRecordButton:host offset:0];
    }
    NSDictionary *record=cycle[@"payments"][path.row];
    [self bindRecord:record button:cell.entry split:path.row>0];
    NSString *value=money(N(cycle[@"applied"][record[@"id"]]));
    cell.entry.priceLabel.text=value;
    cell.entry.accessibilityLabel=F(@"%@，%@，本期抵扣 %@，原还款 %@",prefix(record[@"date"],10),rowAccounts(record),value,money(CENTS(record)));
    return cell;
}
@end

@interface RZCreditSheet:LedgerScreen{
 @public NSString *key,*periodID;
 @private BOOL history;
    NSInteger limit;
    NSDictionary *bill,*shown;
    NSArray *periods;
}
@end
@implementation RZCreditSheet
- (void)viewDidLoad{
    [super viewDidLoad];self.title=periodID?@"账期详情":history?@"历史账期":@"账期与还款";
    limit=RZCyclePageSize;
    if(!periodID&&!history)self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"设置" style:0 target:self action:@selector(configure)];
}
- (void)configure{
    if(self.presentedViewController)return;
    __weak RZCreditSheet *weak=self;
    editFunds(self,key,^(NSString *uid){[weak reload];});
}
- (void)showHistory{
    RZCreditSheet *page=[RZCreditSheet new];page->key=key;page->history=YES;
    pushPage(self,page);feedback();
}
- (void)more{
    limit+=RZCyclePageSize;[self reload];
}
- (void)previous:(UIButton *)sender{
    if(self.presentedViewController||sender.tag<0||sender.tag>=periods.count)return;
    RZCreditSheet *page=[RZCreditSheet new];page->key=key;page->periodID=periods[sender.tag][@"id"];
    pushPage(self,page);feedback();
}
- (void)repay{
    if(!periodID&&!self.presentedViewController)openCycleRepayment(self,key,bill);
}
- (void)rowsForCycle:(UIButton *)sender{
    if(self.presentedViewController)return;
    NSArray *rows=nil;
    if(sender.tag==0)rows=shown[@"rows"];
    if(sender.tag==1){
        rows=shown[@"payments"];
        if(!rows&&text(shown[@"id"]).length)rows=matchingRecords(cardPayments(key),@"statementID",shown[@"id"]);
    }
    if(sender.tag==2)rows=shown[@"unbilledRows"];
    if(sender.tag==3)rows=cardPayments(key);
    NSString *title=(@[@"账期明细",@"关联还款",@"未出账明细",@"全部还款记录"])[sender.tag];
    if(!rows.count){
        notice(self,@"暂无记录",sender.tag==1||sender.tag==3?@"实际还款后，可在钱包中登记还款。":@"该时段没有关联流水。");
        return;
    }
    if(sender.tag==1&&shown[@"applied"]){
        RZAppliedList *page=[RZAppliedList new];page->key=key;page->periodID=periodID;
        pushPage(self,page);return;
    }
    openList(self,rows,title);
}
- (double)historyRows:(double)y{
    double w=width-2*RZInset;
    if(!periods.count){
        UIView *panel=block(scroll,box(RZInset,y,w,RZEmptyHeight),PAPER,RZRadiusCard);
        emptyState(panel,panel.bounds,@"calendar",@"还没有已出账的账期",@"出账后可按期核对流水和还款。",@"查看本期",self,@selector(close));
        return y+H(panel);
    }
    NSInteger count=(NSInteger)lo(limit,periods.count);
    UIView *panel=block(scroll,box(RZInset,y,w,count*RZRecordRow),PAPER,RZRadiusCard);
    for(NSInteger i=0;i<count;i++){
        NSDictionary *cycle=periods[i];NSInteger remaining=N(cycle[@"remaining"]);
        NSString *range=creditDateRange(cycle),*state=remaining?@"剩余应还":@"已结清";
        NSString *value=money(remaining?:N(cycle[@"paid"]));
        UIButton *row=tap(panel,box(0,i*RZRecordRow,w,RZRecordRow),F(@"%@，%@，%@",range,state,value),self,@selector(previous:),i);
        if(i)separator(row,RZSpaceL,0);
        double left=RZSpaceL,inner=w-2*left-RZDisclosure-RZSpaceS;
        label(row,box(left,8,inner,24),range,RZTypeValue,RZSemibold,INK,0);
        label(row,box(left,33,74,26),state,RZTypeCaption,RZMedium,MUTED,0);
        amountLabel(row,box(left+76,33,inner-76,26),value,RZTypeValue,RZSemibold,remaining?receiptTint(NO):INK,2);
        disclosure(row,box(w-left-RZDisclosure,0,RZDisclosure,RZRecordRow));
    }
    y+=H(panel);
    if(count<periods.count){
        button(scroll,box(RZInset,y,w,RZAction),@"更多账期",ORANGE,RZTypeValue,self,@selector(more),0);
        y+=RZAction;
    }
    return y;
}
- (void)draw{
    double w=width-2*RZInset,y=top+RZSpaceM;
    if(accountRemoved(key)||!creditType(accountKind(key))){
        emptyState(scroll,box(RZInset,y,w,RZEmptyHeight),@"creditcard",@"账户已变化",nil,@"返回钱包",self,@selector(close));return;
    }
    bill=creditStatement(key);shown=bill;periods=arrayOrEmpty(bill[@"cycles"]);
    BOOL automatic=automaticRule(dictOrEmpty(accountInfo(key)[@"statement"]));
    NSDictionary *latest=periods.firstObject;
    if(latest&&!N(latest[@"manual"])&&!N(latest[@"amount"])&&
       ![(NSArray *)latest[@"rows"] count]&&![(NSArray *)latest[@"payments"] count]){
        periods=[periods subarrayWithRange:(NSRange){1,periods.count-1}];
    }
    if(periodID){
        shown=nil;
        for(NSDictionary *cycle in periods)if(EQ(cycle[@"id"],periodID)){shown=cycle;break;}
        if(!shown){
            emptyState(scroll,box(RZInset,y,w,RZEmptyHeight),@"calendar",@"该账期已变化",nil,@"返回",self,@selector(close));return;
        }
    }else if(history){
        [self finish:[self historyRows:y]];return;
    }
    NSString *date=automatic?creditDateRange(shown):@"手动账期";
    NSString *since=text(accountInfo(key)[@"statement"][@"automaticSince"]);
    if(automatic&&!periodID&&[since compare:shown[@"end"]]>0)date=F(@"%@ 起自动归期",since);
    label(scroll,box(RZPageInset,y,width-2*RZPageInset,26),date,RZTypeLead,RZSemibold,INK,0);
    y+=30;
    UIView *summary=block(scroll,box(RZInset,y,w,RZCreditSummaryHeight),PAPER,RZRadiusCard);
    creditSummary(summary,key,shown,automatic,periodID!=nil,NO);y+=H(summary)+RZSpaceS;
    NSString *due=text(shown[@"due"]);
    if(due.length){
        NSString *line=F(@"还款日 %@",due);
        if(automatic&&!periodID&&N(shown[@"carry"])>0)line=F(@"最早还款日 %@ · 含往期未还 %@",due,money(N(shown[@"carry"])));
        amountLabel(scroll,box(RZPageInset,y,width-2*RZPageInset,24),line,RZTypeCaption,RZRegular,MUTED,0);y+=26;
    }
    if(!periodID&&outstandingCredit(key,bill)>0){
        UIButton *pay=button(scroll,box(RZInset,y+RZSpaceXS,w,RZAction),@"记还款",onAccent(),RZTypeBody,self,@selector(repay),0);
        pay.backgroundColor=ORANGE;roundView(pay,RZRadiusControl);y+=RZAction+RZSpaceM;
    }
    if(!periodID&&!automatic&&!bill[@"amount"]){
        UIButton *setup=valueRow(scroll,box(RZInset,y,w,RZFormRow),@"设置账期",@"填写日期和金额",RZSpaceL,self,@selector(configure),0);
        surfaceStyle(setup,RZRadiusItem);y+=RZFormRow+RZSpaceM;
    }
    if(automatic&&!periodID&&N(shown[@"surplus"])>0&&!Hidden){
        amountLabel(scroll,box(RZPageInset,y,width-2*RZPageInset,24),F(@"账期溢缴 %@",money(N(shown[@"surplus"]))),RZTypeCaption,RZRegular,MUTED,0);
        y+=26;
    }
    NSArray *links=periodID?(N(shown[@"manual"])?@[@1]:@[@0,@1]):automatic?@[@0,@1,@2,@3]:@[@1,@3];
    UIView *actions=block(scroll,box(RZInset,y,w,RZFormRow*links.count),PAPER,RZRadiusCard);
    for(NSInteger i=0;i<links.count;i++){
        NSInteger tag=N(links[i]);
        NSString *title=(@[@"账期明细",@"关联还款",@"未出账明细",@"全部还款记录"])[tag];
        NSArray *list=tag==0?shown[@"rows"]:tag==1?shown[@"payments"]:tag==2?shown[@"unbilledRows"]:nil;
        NSString *caption=list?F(@"%lu 笔",list.count):@"查看";
        valueRow(actions,box(0,RZFormRow*i,w,RZFormRow),title,caption,RZSpaceL,self,@selector(rowsForCycle:),tag);
        if(i)separator(actions,RZSpaceL,i*RZFormRow);
    }
    y+=H(actions)+RZSpaceS;
    if(automatic&&!periodID){
        UIButton *historyLink=valueRow(scroll,box(RZInset,y,w,RZFormRow),@"历史账期",F(@"%lu 期",periods.count),
                                       RZSpaceL,self,@selector(showHistory),0);
        surfaceStyle(historyLink,RZRadiusCard);y+=RZFormRow+RZSpaceS;
    }
    NSString *guide=N(shown[@"manual"])?@"这笔手动账单已保留。此前关联的还款只在这里抵扣一次。":automatic?@"账期按流水计算，不分摊初始余额和余额校准。实际应还请与发卡方账单核对。":
        @"仅显示手动核对后关联到本期的还款。未出账金额可在设置中开启自动账期后查看。";
    UILabel *note=label(scroll,box(RZPageInset,y,width-2*RZPageInset,64),guide,RZTypeCaption,RZRegular,MUTED,0);
    note.numberOfLines=0;
    [self finish:y+H(note)];
}
@end

@interface RZCreditPanel:UIView{
 @public __weak LedgerScreen *owner;
    NSString *key;
}
@end
@implementation RZCreditPanel
- (void)showCycles{
    if(!owner||owner.presentedViewController)return;
    RZCreditSheet *page=[RZCreditSheet new];page->key=key;
    pushPage(owner,page);[HapticsManager send:RZLight];
}
- (void)configure{if(owner&&!owner.presentedViewController)editFunds(owner,key,nil);}
@end

static double creditPanel(LedgerScreen *owner,UIView *panel,NSString *key,double y,double width){
    NSDictionary *spec=accountInfo(key),*bill=creditStatement(key);
    BOOL automatic=automaticRule(dictOrEmpty(spec[@"statement"]));
    NSInteger limit=N(spec[@"creditLimit"]);
    BOOL known=knownAccount(key);
    RZCreditUsage usage=creditUsage(limit,known,known?actualFunds(key):0,automatic,N(bill[@"remaining"]),N(bill[@"unbilled"]));
    double pad=RZSpaceL,w=width-2*RZInset,inner=w-2*pad;
    BOOL explain=limit&&!usage.known&&!Hidden;
    double top=RZCreditSummaryHeight+RZSpaceS,amountHeight=limit&&usage.known&&!Hidden?RZCreditLimitHeight:explain?RZFormRow+RZSpaceXL:RZFormRow;
    RZCreditPanel *view=[[RZCreditPanel alloc]initWithFrame:box(RZInset,y,w,top+amountHeight)];
    view->owner=owner;view->key=key;[panel addSubview:view];
    UIButton *info=tap(view,box(0,0,w,RZCreditSummaryHeight),@"账期与还款",view,@selector(showCycles),0);
    surfaceStyle(info,RZRadiusCard);
    creditSummary(info,key,bill,automatic,NO,YES);
    NSString *caption=limit?money(limit):@"设置额度";
    UIButton *card=tap(view,box(0,top,w,amountHeight),@"总额度",view,@selector(configure),0);
    surfaceStyle(card,RZRadiusCard);
    double head=amountHeight==RZFormRow?RZFormRow:RZAction;
    label(card,box(pad,0,78,head),@"总额度",RZTypeValue,RZMedium,INK,0);
    amountLabel(card,box(pad+82,0,inner-82-RZDisclosure-RZSpaceS,head),caption,RZTypeValue,RZSemibold,limit?INK:ORANGE,2);
    disclosure(card,box(w-pad-RZDisclosure,0,RZDisclosure,head));
    card.accessibilityLabel=F(@"总额度 %@，编辑额度",caption);
    if(explain){
        NSString *reason=@"填写总待还后显示已用与剩余额度。";
        label(card,box(pad,head,inner,24),reason,RZTypeCaption,RZRegular,MUTED,0);
        card.accessibilityLabel=F(@"总额度 %@，%@",caption,reason);
    }
    if(amountHeight==RZCreditLimitHeight){
        UIColor *ink=usage.excess?semantic(RZNegative):ORANGE;
        UIView *rail=block(card,box(pad,head,inner,6),alpha(MUTED,.14),3);rail.userInteractionEnabled=NO;
        block(rail,box(0,0,inner*usage.fraction,H(rail)),ink,3);
        double col=(inner-RZSpaceM)*.5;
        NSString *used=usage.estimated?@"已用 · 按流水估算":@"已用";
        NSString *right=usage.excess?@"超出额度":@"剩余额度";
        NSString *remaining=money(usage.excess?:usage.left);
        creditMetric(card,pad,head+RZSpaceM,col,used,money(usage.used),INK);
        creditMetric(card,pad+col+RZSpaceM,head+RZSpaceM,col,right,remaining,usage.excess?ink:INK);
        card.accessibilityLabel=F(@"总额度 %@，%@ %@，%@ %@，编辑额度",caption,used,money(usage.used),right,remaining);
    }
    return y+H(view)+RZSpaceM;
}
