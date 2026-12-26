#pragma once
#import "Entry.h"
static void pageHeading(LedgerScreen *vc,NSString *name){
    label(vc->scroll,box(21,vc->top+13,vc->width-160,49),name,26,.58,INK,0);
    addGlassActions(vc->scroll,vc->width-121,vc->top+14,vc,@selector(search),@selector(settings));
}
#import "Report.h"
#import "Wallet.h"

// The full ledger may contain thousands of records. Keep only the visible
// table cells in memory instead of constructing progressively larger view trees.
@interface LedgerList:LedgerScreen <UISearchBarDelegate,UITableViewDataSource>{
@public NSArray *records;
    BOOL searchOnOpen;
    NSArray *filtered,*searchTerms;
    NSDictionary *indexedCategories,*indexedWallet,*indexedExpenses;
    UISearchBar *searchBox;
    UITableView *table;
    UILabel *countLabel;
}
@end
@implementation LedgerList
- (void)viewDidLoad{
    [super viewDidLoad];
    searchBox=[UISearchBar new];searchBox.delegate=self;searchBox.placeholder=@"分类、备注、账户、日期、金额或 ID";searchBox.searchBarStyle=2;
    [self.view addSubview:searchBox];
    countLabel=label(self.view,box(0,0,0,0),@"",14,.12,MUTED,0);
    table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];
    table.rowHeight=69;table.estimatedRowHeight=69;table.separatorStyle=0;
    table.keyboardDismissMode=1;boundScroll(table);
    table.backgroundColor=PAPER;roundView(table,20);table.clipsToBounds=YES;
    table.dataSource=self;[self.view addSubview:table];scroll.hidden=YES;
    if(returnHandler)[table.panGestureRecognizer requireGestureRecognizerToFail:returnHandler->pan];
    filtered=records;
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(searchOnOpen){searchOnOpen=NO;[searchBox becomeFirstResponder];}
}
- (void)draw{
    searchBox.frame=box(10,top+4,width-20,53);
    countLabel.frame=box(22,top+59,width-44,26);
    table.frame=box(14,top+94,width-28,hi(100,height-top-bottom-104));
    if(EQ(searchBox.text,@"待报销")){
        NSInteger total=0;for(NSDictionary *r in filtered)total+=CENTS(r);
        countLabel.text=F(@"待报销 %lu 笔 · 合计 %@",filtered.count,money(total));
    }else countLabel.text=F(@"共 %lu 笔",filtered.count);
    [table reloadData];
}
- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section{
    return filtered.count;
}
- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path{
    UITableViewCell *cell=[view dequeueReusableCellWithIdentifier:@"record"];
    if(!cell){
        cell=[[UITableViewCell alloc]initWithStyle:0 reuseIdentifier:@"record"];
        cell.selectionStyle=0;cell.backgroundColor=PAPER;
    }
    UIView *content=cell.contentView;empty(content);
    UIView *row=block(content,box(0,0,W(view),69),CLEAR,0);
    if((NSUInteger)path.row<filtered.count)[self row:filtered[path.row] inView:row offset:0 split:path.row>0];
    return cell;
}
- (void)searchBar:(UISearchBar *)bar textDidChange:(NSString *)s{
    NSString *q=s.lowercaseString;
    if(indexedCategories!=Book[@"categoryPrefs"]||indexedWallet!=Book[@"wallet"]||indexedExpenses!=Book[@"pendingExpenses"]){
        indexedExpenses=Book[@"pendingExpenses"];
        indexedCategories=Book[@"categoryPrefs"];indexedWallet=Book[@"wallet"];searchTerms=nil;
    }
    BOOL pendingOnly=EQ(q,@"待报销");
    if(q.length&&!pendingOnly&&!searchTerms){
        NSMutableArray *indexed=[NSMutableArray new];
        for(NSDictionary *r in records){
            [indexed addObject:F(@"%@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@",r[@"date"],r[@"type"],r[@"category"],r[@"sub"],r[@"note"],r[@"from"],r[@"to"],r[@"tags"],decimal(CENTS(r)),r[@"id"],r[@"ref"],text(r[@"extra"][@"记账者"]),text(r[@"extra"][@"账本"]),rowCategoryTitle(r,NO),rowCategoryTitle(r,YES),rowAccounts(r)).lowercaseString];
        }
        searchTerms=indexed;
    }
    if(q.length){
        NSMutableArray *list=[NSMutableArray new];
        for(NSUInteger i=0;i<records.count;i++)
            if(pendingOnly?pendingReimbursement(records[i]):[searchTerms[i] containsString:q])[list addObject:records[i]];
        filtered=list;
    }else filtered=records;
    table.contentOffset=(CGPoint){0,0};[self draw];
}
- (void)claimsChanged{
    double old=table.contentOffset.y;
    [self searchBar:searchBox textDidChange:searchBox.text];
    placeScroll(table,old);
}
- (void)searchBarSearchButtonClicked:(UISearchBar *)s{[s resignFirstResponder];}
@end
static void openList(UIViewController *vc,NSArray *list,NSString *title){
    LedgerList *l=[LedgerList new];l->records=list;l.title=title;showSheet(vc,l);
}
static void searchLedger(UIViewController *vc){
    LedgerList *l=[LedgerList new];l->records=ROWS;l.title=@"搜索账单";l->searchOnOpen=YES;showSheet(vc,l);
}
@interface DayPicker:LedgerScreen{UIDatePicker *picker;}@end
@implementation DayPicker
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"选择日期";self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"完成" style:2 target:self action:@selector(done)];
    picker=[UIDatePicker new];picker.datePickerMode=1;picker.preferredDatePickerStyle=3;picker.locale=[NSLocale localeWithLocaleIdentifier:@"zh_CN"];picker.date=toDate(Day)?:[NSDate date];
}
- (void)draw{picker.frame=box(12,top+12,width-24,396);[scroll addSubview:picker];button(scroll,box(20,top+415,width-40,52),@"回到今天",ORANGE,16,self,@selector(todayAction),0);}
- (void)done{Day=dateOf(picker.date);dismissToRoot();}
- (void)todayAction{Day=today();dismissToRoot();}
@end
static void selectDay(UIViewController *vc){showSheet(vc,[DayPicker new]);}
static void budgetPrompt(UIViewController *vc){
    inputText(vc,@"月度预算（元）",N(Book[@"budget"])?decimal(N(Book[@"budget"])):@"",YES,^(NSString *s){
        long n=s.length?parseAmount(s):0;
        if(n<0||!commit(@{@"budget":@(n)})){notice(vc,@"没有保存预算",ReadError?:@"请输入有效金额。");return;}
        refreshPage();if([vc isKindOfClass:[LedgerScreen class]])[(LedgerScreen *)vc reload];
    });
}
@interface LedgerSettings:LedgerScreen {BOOL colorsExpanded;} @end
@implementation LedgerSettings
- (void)viewDidLoad{[super viewDidLoad];self.title=@"设置";}
- (void)draw{
    double y=top+14,w=width-36;
    UIImageView *logo=[[UIImageView alloc]initWithFrame:box(22,y,54,54)];
    logo.image=[UIImage imageNamed:@"AppIcon60x60"];
    logo.layer.cornerCurve=@"continuous";
    roundView(logo,12.5);logo.layer.masksToBounds=YES;
    [scroll addSubview:logo];
    label(scroll,box(88,y+1,width-109,28),appDisplayName(),22,.52,INK,0);
    label(scroll,box(88,y+28,width-109,22),F(@"%@  ·  %lu 笔记录",Demo?@"演示账本":bookTitle(),ROWS.count),14,.08,MUTED,0);
    y+=77;
    if(ROWS.count){
        UIView *summary=block(scroll,box(18,y,w,82),PAPER,21);
        label(summary,box(16,11,w-50,25),F(@"账本概览 · %ld 天有记录",N(catalog()[@"days"])),17,.42,INK,0);
        label(summary,box(16,41,w-45,23),F(@"%lu 个分类   %lu 个二级分类   %lu 个账户",[(NSDictionary *)catalog()[@"categories"] count],[(NSDictionary *)catalog()[@"children"] count],[(NSDictionary *)catalog()[@"names"] count]),14,.06,MUTED,0);
        glyph(summary,box(w-36,23,24,32),@"chevron.right",14,MUTED);
        tap(summary,summary.bounds,@"查看账本概览",self,@selector(profile),0);
        y+=97;
    }
    NSArray *names=@[@"导入与导出",@"月度预算",@"默认账户"];
    NSArray *values=@[@"备份 · 恢复",N(Book[@"budget"])?money(N(Book[@"budget"])):@"未设置",text(Book[@"account"]).length?accountDisplay(Book[@"account"]):@"最近使用"];
    UIView *card=block(scroll,box(18,y,w,174),PAPER,21);
    for(int i=0;i<3;i++){
        if(i)separator(card,62,i*58);
        UIView *ico=block(card,box(15,13+i*58,32,32),i==0?GREEN:i==1?ORANGE:rgb(0x4C8EED),10);
        glyph(ico,ico.bounds,(@[@"arrow.up.arrow.down",@"chart.pie.fill",@"creditcard.fill"])[i],16,WHITE);
        label(card,box(59,i*58,109,58),names[i],16,.2,INK,0);
        label(card,box(170,i*58,w-188,58),F(@"%@  ›",values[i]),15,.07,MUTED,2);
        tap(card,box(0,i*58,w,58),names[i],self,@selector(setting:),i);
    }
    y+=192;
    if(removedAccounts().count){
        UIButton *removed=tap(scroll,box(18,y,w,56),@"已删除账户",self,@selector(recoverAccounts),0);
        removed.backgroundColor=PAPER;roundView(removed,18);
        glyph(removed,box(14,0,34,56),@"arrow.uturn.backward.circle",21,ORANGE);
        label(removed,box(59,0,w-158,56),@"已删除账户",16,.2,INK,0);
        label(removed,box(w-93,0,77,56),F(@"%lu 个  ›",removedAccounts().count),15,.15,MUTED,2);
        y+=70;
    }
    UIView *style=block(scroll,box(18,y,w,71),PAPER,20);
    label(style,box(16,0,56,71),@"外观",16,.25,INK,0);
    UISegmentedControl *m=[[UISegmentedControl alloc]initWithItems:@[@"自动",@"浅色",@"深色"]];m.frame=box(83,18,w-98,35);
    m.selectedSegmentIndex=[@[@"auto",@"light",@"dark"] indexOfObject:Book[@"theme"]];
    [m addTarget:self action:@selector(appearance:) forControlEvents:changedEvent];[style addSubview:m];
    y+=84;
    UIButton *colors=tap(scroll,box(18,y,w,54),@"主题色与收支配色",self,@selector(toggleColors),0);
    colors.backgroundColor=PAPER;roundView(colors,18);
    label(colors,box(16,0,w-90,54),@"主题色与收支配色",16,.2,INK,0);
    block(colors,box(w-65,18,18,18),ORANGE,9).userInteractionEnabled=NO;
    glyph(colors,box(w-40,5,30,44),colorsExpanded?@"chevron.up":@"chevron.down",14,MUTED);
    y+=68;
    if(colorsExpanded){
        label(scroll,box(23,y,w,25),@"主题色",16,.39,INK,0);y+=31;
        UIView *swatches=block(scroll,box(18,y,w,59),PAPER,18);
        double size=lo(30,(w-16)/10);
        for(long i=0;i<=8;i++){
           UIButton *b=button(swatches,box(8+(i+.5)*(w-16)/9-size/2,(59-size)/2,size,size),N(Book[@"tint"])==i?@"✓":i==8?@"+":@"",WHITE,16,self,@selector(tint:),i);
           b.backgroundColor=i==8?[UIColor colorWithHue:N(Book[@"hue"])/360. saturation:.65 brightness:.8 alpha:1]:rgb(accents[i]);
           roundView(b,size/2);b.accessibilityLabel=(@[@"海蓝",@"紫罗兰",@"玫瑰",@"朱红",@"琥珀",@"松绿",@"湖青",@"石墨",@"自定义"])[i];
        }
        y+=70;
        if(N(Book[@"tint"])==8){
           UISlider *hue=[UISlider new];hue.frame=box(30,y,w-24,34);hue.value=N(Book[@"hue"])/360.;hue.continuous=NO;hue.tintColor=ORANGE;
           [hue addTarget:self action:@selector(hue:) forControlEvents:changedEvent];[scroll addSubview:hue];y+=45;
        }
        label(scroll,box(23,y,w,26),@"收支颜色",16,.39,INK,0);y+=33;
        for(long i=0;i<2;i++){
           BOOL selected=i==N(Book[@"greenOut"]);double cw=(w-9)/2;
           UIButton *b=tap(scroll,box(18+i*(cw+9),y,cw,72),i?@"支出绿，收入红":@"支出红，收入绿",self,@selector(swap:),i);
           b.backgroundColor=selected?alpha(ORANGE,.1):PAPER;roundView(b,19);
           if(selected){b.layer.borderWidth=1.3;b.layer.borderColor=ORANGE.CGColor;glyph(b,box(cw-38,21,26,30),@"checkmark.circle.fill",19,ORANGE);}
           label(b,box(13,9,cw-54,25),@"支出  −100",14,.35,receiptTint(selected?NO:YES),0);
           label(b,box(13,37,cw-54,25),@"收入  +100",14,.35,receiptTint(selected?YES:NO),0);
        }
        y+=87;
    }
    UIView *toggles=block(scroll,box(18,y,w,230),PAPER,21);
    for(int i=0;i<4;i++){
       double ty=54*i+(i==3?14:0);
       if(i)separator(toggles,16,ty);
       NSString *name=(@[@"常用分类优先",@"隐藏金额",@"记账成功反馈",@"金额按键轻振"])[i];
       label(toggles,box(16,ty+6,w-104,i==2?29:42),name,16,.19,INK,0);
       if(i==2)label(toggles,box(16,141,w-98,25),@"记账庆祝、存钱进度和触感",13,.06,MUTED,0);
       UISwitch *sw=[UISwitch new];sw.frame=box(w-66,ty+(i==2?18:12),51,31);sw.tag=i;sw.accessibilityLabel=name;
       sw.on=i==3?!N(Book[@"muteKeys"]):i==2?saveFeedbackEnabled():i?Hidden:!N(Book[@"fixedOrder"]);sw.onTintColor=ORANGE;
       [sw addTarget:self action:@selector(toggle:) forControlEvents:changedEvent];[toggles addSubview:sw];
    }
    y+=H(toggles)+19;
    label(scroll,box(24,y,width-48,26),@"账单只保存在本机。换机或卸载前请先备份。",13,.09,MUTED,0);
    NSString *version=[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    label(scroll,box(20,y+53,width-40,24),F(@"%@  ·  %@",appDisplayName(),version),13,.14,MUTED,1);[self finish:y+95];
}
- (void)update:(NSDictionary *)patch{
    if(!commit(patch)){notice(self,@"没有保存",ReadError);return;}
    applyMode();self.navigationController.view.tintColor=ORANGE;
    if(Prominent&&Tabs.tabs.count==5){
       UITab *add=Tabs.tabs.lastObject;add.image=[symbol(@"plus.circle.fill",31) imageWithTintColor:ORANGE renderingMode:1];
    }
    [self reload];refreshPage();feedback();
}
- (void)toggleColors{
    colorsExpanded=!colorsExpanded;[self reload];feedback();
}
- (void)tint:(UIButton *)b{[self update:@{@"tint":@(b.tag)}];}
- (void)swap:(UIButton *)b{[self update:@{@"greenOut":@(b.tag)}];}
- (void)hue:(UISlider *)b{[self update:@{@"hue":@((long)round(b.value*360))}];}
- (void)toggle:(UISwitch *)b{
    if(b.tag==2||b.tag==3){
        NSString *key=b.tag==3?@"muteKeys":@"muteSaveFeedback";
        if(!commit(@{key:@(!b.on)})){b.on=!N(Book[key]);notice(self,@"没有保存",ReadError);}
        else generation=Generation;
    }
    else if(b.tag==1){Hidden=b.on;[self update:@{@"maskAmounts":@(Hidden)}];}
    else [self update:@{@"fixedOrder":@(!b.on)}];
}
- (void)profile{openProfile(self);}
- (void)recoverAccounts{
    choices(self,@"已删除账户",removedAccounts(),@"",YES,^(NSString *key){
        choose(self,F(@"恢复「%@」？",accountDisplay(key)),@[@"恢复账户"],^(NSString *s){
            if(setAccountRemoved(key,NO)){[self reload];refreshPage();feedback();}
            else notice(self,@"未能恢复",ReadError);
        });
    });
}
- (void)appearance:(UISegmentedControl *)s{
    [self update:@{@"theme":(@[@"auto",@"light",@"dark"])[s.selectedSegmentIndex]}];
}
- (void)setting:(UIButton *)b{
    if(!b.tag){openTransfer(self);return;}
    if(b.tag==1){budgetPrompt(self);return;}
    NSMutableArray *opts=[accounts() mutableCopy];[opts insertObject:@"最近使用" atIndex:0];
    choices(self,@"默认账户",opts,text(Book[@"account"]).length?Book[@"account"]:@"最近使用",YES,^(NSString *a){
        if(commit(@{@"account":EQ(a,@"最近使用")?@"":a}))[self reload];else notice(self,@"未保存账户",ReadError);
    });
}
@end
static void openSettings(UIViewController *vc){showSheet(vc,[LedgerSettings new]);}
