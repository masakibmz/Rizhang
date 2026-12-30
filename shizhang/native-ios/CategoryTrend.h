#pragma once
// A trend can start from a ring selection or a category's searchable list.
// Keep its period and both category keys local to this sheet.
static void openCategoryList(UIViewController *owner,NSArray *rows,NSString *title,NSString *parent,
                             NSString *sub,BOOL income,NSString *period);
@interface RZCategoryTrend:LedgerScreen<UITableViewDataSource>{
 @public NSString *parent,*sub,*year,*query;
    BOOL income;
 @private BOOL annual;
    NSOperationQueue *worker;
    NSArray *sourceRows,*children,*periods;
    RZTrendIndex *index;
    RZTrendSeries *series;
    RZTrendTotal *total;
    UITableView *table;
    double maximum;
}
@end
@implementation RZCategoryTrend
// The period table below the form sizes its rows to the available height.
- (void)layoutPageForWidthChange:(BOOL)newWidth{[self reload];}
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"收支趋势";
    worker=[NSOperationQueue new];worker.maxConcurrentOperationCount=1;
    table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];boundScroll(table);
    table.dataSource=self;table.separatorStyle=0;table.estimatedRowHeight=0;
    table.clipsToBounds=YES;surfaceStyle(table,RZRadiusCard);[self.view addSubview:table];
    if(returnHandler)[table.panGestureRecognizer requireGestureRecognizerToFail:returnHandler->pan];
}
- (void)dealloc{[worker cancelAllOperations];}
- (void)loadHistory{
    NSArray *snapshot=ROWS;BOOL incoming=income;
    sourceRows=snapshot;index=nil;series=nil;periods=nil;total=nil;children=nil;
    [worker cancelAllOperations];
    __weak RZCategoryTrend *owner=self;
    [worker addOperationWithBlock:^{@autoreleasepool{
        RZTrendIndex *history=[[RZTrendIndex alloc]initWithRows:snapshot income:incoming];
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            RZCategoryTrend *page=owner;
            if(!page||page->sourceRows!=snapshot)return;
            if(snapshot==ROWS)page->index=history;
            [page reload];
        }];
    }}];
}
- (void)refreshSelection{
    [self reload];placeScroll(table,0);
}
- (void)selectParent:(NSString *)key{
    if(!index||!index->groups[key]||EQ(parent,key))return;
    parent=key;sub=nil;children=nil;[self refreshSelection];
}
- (void)selectChild:(NSString *)key{
    if((key&&![children containsObject:key])||sub==key||EQ(sub,key))return;
    sub=key;[self refreshSelection];
}
- (void)selectYear:(NSString *)key{
    if(!index||![index->years containsObject:key]||(!annual&&EQ(key,year)))return;
    year=key;annual=NO;[self refreshSelection];feedback();
}
- (void)scopeChanged:(UISegmentedControl *)control{
    BOOL years=control.selectedSegmentIndex==1;
    if(annual==years)return;
    annual=years;[self refreshSelection];feedback();
}
- (void)pickCategory:(UIButton *)sender{
    if(self.presentedViewController||!index||!parent)return;
    if(sourceRows!=ROWS){[self reload];return;}
    BOOL child=sender.tag==1;
    NSString *context=parent;
    RZTrendIndex *snapshot=index;
    RZChooser *picker=[RZChooser new];
    picker.title=child?F(@"%@ · 二级分类",reportTitle(parent,income)):income?@"收入分类":@"支出分类";
    picker->trendChoices=[[RZTrendChoices alloc]initWithKeys:child?children:index->names
        kind:income?@"收入":@"支出" parent:child?parent:nil selected:child?sub:parent];
    __weak RZCategoryTrend *owner=self;
    picker->chooseBlock=^(NSString *key){
        RZCategoryTrend *page=owner;
        if(!page||page->index!=snapshot||!EQ(page->parent,context))return;
        if(page->sourceRows!=ROWS){[page reload];return;}
        if(child)[page selectChild:key];else [page selectParent:key];
    };
    showSheet(self,picker);
}
- (void)filters:(double)y{
    double w=width-2*RZInset,h=66,half=w*.5;
    UIView *card=block(scroll,box(RZInset,y,w,h),PAPER,RZRadiusCard);
    block(card,box(half-.25,14,.5,h-28),hairlineColor(),0);
    for(int i=0;i<2;i++){
        NSString *caption=i?@"二级分类":@"一级分类";
        NSString *name=i?(sub?trendTitle(parent,sub,income):@"全部细项"):reportTitle(parent,income);
        UIButton *b=tap(card,box(i*half,0,half,h),F(@"%@，%@，轻点选择",caption,name),self,@selector(pickCategory:),i);
        double x=RZSpaceM;
        if(!i){tile(b,x,17,32,parent);x+=40;}
        double room=half-x-28;
        label(b,box(x,8,room,19),caption,RZTypeSmall,RZRegular,MUTED,0);
        UILabel *value=label(b,box(x,25,room,38),name,RZTypeBody,RZSemibold,INK,0);
        if([value sizeThatFits:(CGSize){1000,38}].width>room){
            value.font=rzFont(RZTypeNote,RZSemibold);value.numberOfLines=2;
        }
        disclosure(b,box(half-24,19,13,28));
    }
}
- (void)periodControls:(double)y{
    double w=width-2*RZInset,s=lo(158,w*.49);
    UISegmentedControl *scope=segments(@[@"按月",@"按年"],@"分类统计周期");
    scope.frame=box(width-RZInset-s,y+5,s,36);scope.selectedSegmentIndex=annual?1:0;
    [scope addTarget:self action:@selector(scopeChanged:) forControlEvents:changedEvent];[scroll addSubview:scope];
    if(annual){
        label(scroll,box(RZInset+4,y,w-s-10,46),@"全部年份",RZTypeLead,RZSemibold,INK,0);return;
    }
    UIButton *picker=chevronButton(scroll,box(RZInset+4,y,w-s-10,46),F(@"%@年",year),@"chevron.down",ORANGE,RZTypeLead,nil,0,0);
    NSArray *keys=index->years;
    NSMutableArray *options=[NSMutableArray new];
    for(NSString *key in keys)[options addObject:F(@"%@年",key)];
    __weak RZCategoryTrend *owner=self;
    menuChoices(picker,options,[keys indexOfObject:year],^(NSInteger choice){[owner selectYear:keys[choice]];});
}
- (void)openRows:(RZTrendTotal *)part period:(NSString *)period{
    if(!part||!part->rows.count||self.presentedViewController)return;
    if(sourceRows!=ROWS){[self reload];return;}
    NSString *name=reportTitle(parent,income);
    if(sub)name=F(@"%@ / %@",name,trendTitle(parent,sub,income));
    NSString *scope=part==total?(annual?@"":year):period;
    openCategoryList(self,part->rows,F(@"%@ · %@",period,name),parent,sub,income,scope);
}
- (void)showTotal{[self openRows:total period:annual?@"历年":F(@"%@年",year)];}
- (void)showPeriod:(UIButton *)button{
    NSInteger row=button.tag;
    if(row<0||row>=periods.count)return;
    NSString *key=periods[row];
    if(annual){[self selectYear:key];return;}
    [self openRows:series->periods[key] period:key];
}
- (void)draw{
    table.hidden=YES;
    double w=width-2*RZInset,y=top+RZSpaceM;
    if(!index||sourceRows!=ROWS){
        UIActivityIndicatorView *spinner=[[UIActivityIndicatorView alloc]initWithActivityIndicatorStyle:100];
        spinner.center=(CGPoint){width*.5,y+72};[scroll addSubview:spinner];[spinner startAnimating];
        if(sourceRows!=ROWS)[self loadHistory];return;
    }
    if(!parent)parent=index->names.firstObject;
    RZTrendSeries *root=[index series:parent sub:nil];
    if(!root){
        UIView *panel=block(scroll,box(RZInset,y,w,RZEmptyHeight),PAPER,RZRadiusCard);
        emptyState(panel,panel.bounds,@"chart.bar",@"暂无可统计的账单",income?@"有收入记录后可查看趋势。":@"有支出记录后可查看趋势。",
                   @"返回",self,@selector(close));
        [self finish:y+RZEmptyHeight];return;
    }
    if(!children)children=trendKeys(root->children);
    if(query.length&&!sub)sub=trendMatchedChild(children,parent,income,query);
    query=nil;
    if(sub&&![children containsObject:sub])sub=nil;
    series=[index series:parent sub:sub];
    if(!year){
        for(NSString *candidate in index->years)if(series->periods[candidate]){year=candidate;break;}
    }
    periods=annual?index->years:trendMonths(year);
    total=annual?series:series->periods[year];
    [self filters:y];y+=RZSpaceS+66;
    [self periodControls:y];y+=54;
    NSString *kind=income?@"收入":@"净支出";
    NSString *title=F(@"%@%@",annual?@"历年":@"全年",kind);
    NSString *amount=money(total?total->amount:0);
    NSString *count=F(@"共 %lu 笔",total?(unsigned long)total->rows.count:0UL);
    UIButton *summary=tap(scroll,box(RZInset,y,w,80),F(@"%@，%@，%@%@",title,amount,count,total?@"，查看账单":@""),
                          self,@selector(showTotal),0);
    summary.backgroundColor=selectionTint();roundView(summary,RZRadiusCard);
    label(summary,box(16,8,w*.55,22),title,RZTypeNote,RZMedium,MUTED,0);
    label(summary,box(w*.55,8,w*.45-16,22),count,RZTypeCaption,RZMedium,MUTED,2);
    amountLabel(summary,box(16,29,w-56,43),amount,30,RZBold,Hidden?INK:receiptTint(income),0);
    if(total)disclosure(summary,box(w-30,33,16,32));else summary.userInteractionEnabled=NO;
    y+=80+RZSpaceM;
    maximum=1;
    for(NSString *key in periods){
        RZTrendTotal *item=series->periods[key];
        if(item)maximum=hi(maximum,fabs((double)item->amount));
    }
    double room=hi(90,height-bottom-y-RZSpaceM);
    table.rowHeight=hi(RZAction,lo(58,floor(room/12)));
    table.frame=box(RZInset,y,w,lo(room,periods.count*table.rowHeight));
    surfaceStyle(table,RZRadiusCard);table.hidden=NO;[table reloadData];
    [self finish:y];
}
- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section{return periods.count;}
- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path{
    UITableViewCell *cell=[view dequeueReusableCellWithIdentifier:@"period"];
    if(!cell){cell=[[UITableViewCell alloc]initWithStyle:0 reuseIdentifier:@"period"];cell.selectionStyle=0;cell.backgroundColor=PAPER;}
    UIView *host=cell.contentView;empty(host);
    if(path.row<0||path.row>=periods.count)return cell;
    NSString *period=periods[path.row];
    RZTrendTotal *item=series->periods[period];
    NSInteger amount=item?item->amount:0;
    double w=W(view),h=view.rowHeight,pad=RZSpaceL;
    NSString *title=annual?F(@"%@年",period):F(@"%ld月",(long)path.row+1);
    NSString *count=F(@"%lu 笔",item?(unsigned long)item->rows.count:0UL);
    NSString *number=money(amount);
    BOOL link=annual||item;
    UIButton *row=tap(host,box(0,0,w,h),F(@"%@，%@，%@%@",title,count,number,
        annual?@"，查看各月":item?@"，查看明细":@""),self,@selector(showPeriod:),path.row);
    if(!link)row.userInteractionEnabled=NO;
    double stamp=annual?60:40,split=hi(pad+stamp+51,w*.45);
    label(row,box(pad,0,stamp,h-7),title,RZTypeValue,RZSemibold,item?INK:MUTED,0);
    label(row,box(pad+stamp,0,split-pad-stamp-4,h-7),count,RZTypeCaption,RZRegular,MUTED,0);
    amountLabel(row,box(split,0,w-split-34,h-7),number,RZTypeBody,RZSemibold,item?INK:MUTED,2);
    if(link)disclosure(row,box(w-27,0,14,h-7));
    double length=w-2*pad;
    if(!Hidden){
        block(row,box(pad,h-10,length,4),alpha(MUTED,.09),2).userInteractionEnabled=NO;
        if(amount)block(row,box(pad,h-10,hi(2,length*fabs((double)amount)/maximum),4),
                        amount<0?receiptTint(YES):ORANGE,2).userInteractionEnabled=NO;
    }else if(path.row+1<periods.count)separator(row,pad,h-.5);
    return cell;
}
@end

static void openCategoryTrend(UIViewController *owner,NSString *parent,NSString *sub,BOOL income,
                              NSString *period,NSString *query){
    if(owner.presentedViewController)return;
    RZCategoryTrend *page=[RZCategoryTrend new];
    page->parent=parent;page->sub=sub;page->income=income;page->query=query;
    page->year=period.length>=4?prefix(period,4):nil;
    pushPage(owner,page);
}
