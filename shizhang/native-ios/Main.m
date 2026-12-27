#import "Pages.h"
#import "Home.h"
#import "Inventory.h"
#import "Transfer.h"
#import "CreditReminders.h"
#import "PersonalBalances.h"
#import "CreditDueSheet.h"
#import "PhotoCleanup.h"

// UIKit owns selection, the liquid indicator, tab gestures and accessibility.
// No overlay is placed on the system tab bar.
@interface LedgerTabs:UITabBarController <UITabBarControllerDelegate>{
    BOOL reviewing;
}
- (void)add;
@end
static NSArray *screens;
#import "DayFlight.h"
#import "../tests/interaction.h"

// A quick edit may supersede an in-flight warm-up. Never install results
// into a newer ledger, or replace a cache already needed by the foreground.
enum { RZWarmRowThreshold=512 };
static void warmDisplayIndexes(void){
    static NSOperationQueue *queue;
    static __weak NSArray *scheduled;
    static NSArray *excluded;
    NSArray *list=ROWS,*removed=Book[@"removedAccounts"];
    if(Demo||list.count<RZWarmRowThreshold||(scheduled==list&&excluded==removed))return;
    if(!queue){queue=[NSOperationQueue new];queue.maxConcurrentOperationCount=1;}
    scheduled=list;excluded=removed;
    BOOL needAccounts=accountRows!=list,needCatalog=catalogRows!=list,needSavings=savingsRows!=list;
    [queue cancelAllOperations];
    [queue addOperationWithBlock:^{
        @autoreleasepool{
            NSDictionary *accounts=needAccounts?buildAccountIndex(list):nil;
            NSDictionary *reserves=needSavings?buildSavingsIndex(list):nil;
            NSDictionary *picks=buildEntryHistory(list,arrayOrEmpty(removed));
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(ROWS!=list)return;
                if(accounts&&accountRows!=list){cachedAccounts=accounts;accountRows=list;}
                if(reserves&&savingsRows!=list){cachedSavings=reserves;savingsRows=list;}
                if(removed==Book[@"removedAccounts"]){
                    cachedHistory=picks;historyRows=list;historyRemoved=removed;
                }
            }];
            if(!needCatalog)return;
            NSDictionary *summary=profileRows(list);
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(ROWS==list&&catalogRows!=list){cachedCatalog=summary;catalogRows=list;}
            }];
        }
    }];
}
static void refreshPage(void){
    warmDisplayIndexes();
    if(Tabs.selectedIndex<screens.count&&Tabs.selectedIndex!=RZAddTab){
        LedgerScreen *page=screens[Tabs.selectedIndex];[page reload];
    }
}
static UIColor *barTint(void){return ORANGE;}
@implementation LedgerTabs
- (void)viewDidLoad{
    [super viewDidLoad];self.view.tintColor=barTint();self.tabBar.tintColor=barTint();
}
- (void)traitCollectionDidChange:(UITraitCollection *)old{
    [super traitCollectionDidChange:old];
    if(Tabs==self&&old.userInterfaceStyle!=self.traitCollection.userInterfaceStyle)updateBarColors();
}
- (void)add{[HapticsManager send:RZLight];if(!self.presentedViewController)openEntry(self,nil);}
- (BOOL)tabBarController:(UITabBarController *)controller shouldSelectTab:(UITab *)tab{
    [saveConfirmation expire];
    if(EQ(tab.identifier,@"compose")){[self add];return NO;}
    ledgerTabWillChange([controller.tabs indexOfObject:tab]);
    return YES;
}
- (BOOL)tabBarController:(UITabBarController *)controller shouldSelectViewController:(UIViewController *)vc{
    [saveConfirmation expire];
    NSUInteger index=[screens indexOfObject:vc];
    if(index==RZAddTab){[self add];return NO;}
    if(index<screens.count)ledgerTabWillChange(index);
    return YES;
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(self.selectedIndex==0&&easeOn())[self performSelector:@selector(warmCalendar) withObject:nil afterDelay:1.05];
    if(Demo&&!reviewing){reviewing=YES;[self performSelector:@selector(review) withObject:nil afterDelay:.28];}
}
- (void)warmCalendar{
    LedgerHome *home=screens[0],*month=screens[1];
    if(dayFlight||self.presentedViewController||self.selectedIndex!=0||!home->page.list.window||month->page.list||!easeOn())return;
    UIScrollView *list=home->page.list;
    if(home->trackingReel||home->reelClock||home->paging||home->pageClock||list.tracking||list.dragging||list.decelerating||
       CACurrentMediaTime()-home->lastInteraction<.8){
        [self performSelector:@selector(warmCalendar) withObject:nil afterDelay:.85];
        return;
    }
    prepareLedgerEndpoint(0,Day);
}
- (void)review{
    if(!Demo)return;
    if([Review containsString:@"-report"])[(LedgerReport *)screens[RZReportTab] reviewGraph];
    if([Review containsString:@"-wallet"])[(LedgerWallet *)screens[RZWalletTab] reviewDeck];
    if([Review hasSuffix:@"-reel"])[(LedgerHome *)screens[1] reviewReel];
    if([Review hasSuffix:@"-reelend"])[(LedgerHome *)screens[0] reviewEnd];
    if([Review hasSuffix:@"-daymovie"])[(LedgerHome *)screens[0] reviewDays];
    if([Review hasSuffix:@"-recordmovie"]){
        LedgerList *list=[LedgerList new];list->records=ROWS;list.title=@"流水";
        showSheet(self,list);
        [list performSelector:@selector(reviewRecord) withObject:nil afterDelay:.92];
    }
    if([Review hasSuffix:@"-entry"])[self add];
    if([Review hasSuffix:@"-settings"])openSettings(self);
    if([Review hasSuffix:@"-search"])openList(self,ROWS,@"搜索账单");
    if([Review hasSuffix:@"-data"])openTransfer(self);
    if([Review hasSuffix:@"-detail"])openDetail(self,ROWS.firstObject);
    if([Review hasSuffix:@"-scroll"]){LedgerScreen *s=screens[0];[s->scroll setContentOffset:(CGPoint){0,410} animated:YES];}
    if([Review hasSuffix:@"-test"])[self testTransactions];
}
- (void)testTransactions{
    if(!Demo)return;
    // Run a save / edit / change date / delete round trip on a throwaway ledger.
    NSString *day=Day,*m=prefix(day,7);long initial=sum(ROWS,m).out;
    NSUInteger count=ROWS.count;
    NSMutableDictionary *r=newRow();r[@"from"]=@"现金";r[@"amount"]=@762;
    BOOL ok=saveRow(r,NO)&&ROWS.count==count+1&&sum(ROWS,m).out==initial+762;
    NSMutableDictionary *edit=[r mutableCopy];edit[@"amount"]=@800;
    ok=ok&&saveRow(edit,NO)&&ROWS.count==count+1&&sum(ROWS,m).out==initial+800;
    Day=shift(day,-1,NO);[self setSelectedIndex:1];
    for(NSDictionary *other in rowsFor(Day))if(EQ(other[@"id"],r[@"id"]))ok=NO;
    Day=day;[self setSelectedIndex:0];
    BOOL hit=NO;
    for(NSDictionary *other in rowsFor(day))if(EQ(other[@"id"],edit[@"id"])&&CENTS(other)==800)hit=YES;
    ok=ok&&hit&&saveRow(edit,YES)&&ROWS.count==count&&sum(ROWS,m).out==initial;
    for(NSDictionary *other in ROWS)if(EQ(other[@"id"],r[@"id"]))ok=NO;
    NSMutableDictionary *move=newRow();move[@"type"]=@"转账";move[@"from"]=@"现金";move[@"to"]=@"支付宝";move[@"amount"]=@1300;move[@"fee"]=@1;
    ok=ok&&saveRow(move,NO)&&sum(ROWS,m).out==initial+1&&balanceChange(move,@"支付宝")==1299&&saveRow(move,YES);
    ok=ok&&checkExchange();
    refreshPage();notice(self,ok?@"PASS":@"FAIL",@"记账 · 编辑 · 日期切换 · 删除 · 转账 · 表格往返");
}
@end

static LedgerTabs *makeTabs(void){
    // The center item is an action. Both UIKit delegates intercept it
    // before selection, preserving the page and its scroll position.
    screens=@[[LedgerHome new],[LedgerCalendar new],[UIViewController new],[LedgerReport new],[LedgerWallet new]];
    NSArray *labels=@[@"账单",@"月历",@"记一笔",@"收支统计",@"钱包"];
    NSArray *symbols=@[@"list.bullet.rectangle",@"calendar",@"plus.circle.fill",@"chart.bar",@"wallet.bifold"];
    NSArray *keys=@[@"records",@"calendar",@"compose",@"report",@"wallet"];
    LedgerTabs *root;
    if(NSClassFromString(@"UITab")){
        NSMutableArray *tabs=[NSMutableArray new];
        for(int i=0;i<RZTabCount;i++){
            UIImage *image=i==RZAddTab?addTabIcon():symbol(symbols[i],21);
            UITab *tab=[[UITab alloc] initWithTitle:@"" image:image identifier:keys[i] viewControllerProvider:^UIViewController *(UITab *item){
                return screens[i];
            }];
            tab.accessibilityLabel=labels[i];
            [tabs addObject:tab];
        }
        root=[[LedgerTabs alloc]initWithTabs:tabs];
    }else{
        root=[LedgerTabs new];
        for(int i=0;i<RZTabCount;i++){
            UIViewController *vc=screens[i];
            UIImage *image=i==RZAddTab?addTabIcon():symbol(symbols[i],21);
            vc.tabBarItem=[[UITabBarItem alloc]initWithTitle:nil image:image tag:i];
            vc.tabBarItem.accessibilityLabel=labels[i];
        }
        root.viewControllers=screens;
    }
    root.delegate=root;
    if(Demo){
        if([Review containsString:@"-calendar"]||[Review hasSuffix:@"-reel"])root.selectedIndex=1;
        if([Review containsString:@"-report"])root.selectedIndex=RZReportTab;
        if([Review containsString:@"-wallet"])root.selectedIndex=RZWalletTab;
    }
    return root;
}
@interface LedgerDelegate : UIResponder <UIApplicationDelegate> @end
@implementation LedgerDelegate @end
@interface LedgerSceneDelegate : UIResponder <UIWindowSceneDelegate>{
    long activity;
    NSString *checkedDay,*billingDay;
}
@property(strong) UIWindow *window;
@end
@implementation LedgerSceneDelegate
- (void)checkCredit:(NSNumber *)token{
    if(N(token)!=activity||Demo||ReadError)return;
    NSString *day=today();
    NSInteger seen=[[NSUserDefaults standardUserDefaults] integerForKey:duePromptPreference];
    if(!shouldPresentCredit(day,seen))return;
    // Do not displace launch warnings, an existing editor, an interactive
    // transition, or the opportunity to undo a transaction.
    if(!Tabs.view.window||Tabs.presentedViewController||dayFlight||saveConfirmation){
        [self performSelector:@selector(checkCredit:) withObject:token afterDelay:1.5];return;
    }
    RZTodayCredit *prompt=[RZTodayCredit new];prompt->day=day;
    showSheet(Tabs,prompt);
}
- (void)rollBillingDay:(NSNumber *)token{
    if(N(token)!=activity||Tabs.selectedIndex!=RZWalletTab)return;
    LedgerWallet *wallet=screens[RZWalletTab];
    if(![wallet refreshClosingDate:billingDay]){
        [self performSelector:@selector(rollBillingDay:) withObject:token afterDelay:.5];return;
    }
    UIViewController *shown=Tabs.presentedViewController;
    while(shown){
        if([shown isKindOfClass:[UINavigationController class]]){
            UIViewController *page=((UINavigationController *)shown).topViewController;
            if([page isKindOfClass:[RZCreditSheet class]]||[page isKindOfClass:[RZWorthSheet class]])
                [(LedgerScreen *)page reload];
        }
        shown=shown.presentedViewController;
    }
}
- (void)runPlans:(NSNumber *)token{
    if(N(token)!=activity||Demo)return;
    NSString *now=stamp([NSDate date]);
    if(!EQ(checkedDay,prefix(now,10))){
        checkedDay=prefix(now,10);
        if(!EQ(billingDay,checkedDay)){
            billingDay=checkedDay;refreshCreditReminders();[self rollBillingDay:token];
        }
        [self performSelector:@selector(checkCredit:) withObject:token afterDelay:.45];
    }
    double delay=hi(1,60-N(piece(now,17,2)));
    if(saveConfirmation)delay=6;
    if(!saveConfirmation&&expireTrash(now)){
        UIViewController *shown=Tabs.presentedViewController;
        while(shown.presentedViewController)shown=shown.presentedViewController;
        if([shown isKindOfClass:[UINavigationController class]]){
            UIViewController *page=((UINavigationController *)shown).topViewController;
            if([page isKindOfClass:[RZTrashSheet class]]||[page isKindOfClass:[LedgerSettings class]])
                [(LedgerScreen *)page reload];
        }
    }
    if(!saveConfirmation&&savingPlans().count){
        NSInteger n=runGoalPlans(now);
        if(n>0){
            refreshPage();
            UIViewController *shown=Tabs.presentedViewController;
            while(shown.presentedViewController)shown=shown.presentedViewController;
            if([shown isKindOfClass:[UINavigationController class]]){
                UIViewController *page=((UINavigationController *)shown).topViewController;
                if([page isKindOfClass:[RZGoalCenter class]]||[page isKindOfClass:[RZSavingsSheet class]])
                    [(LedgerScreen *)page reload];
            }
            if(n==512)delay=1;
        }
    }
    if(!dayFlight)checkScheduledBackup();
    [self performSelector:@selector(runPlans:) withObject:token afterDelay:delay];
}
- (void)sceneDidBecomeActive:(id)scene{
    activity++;backupForeground=YES;checkedDay=nil;[self runPlans:@(activity)];setCueForeground(YES);
}
- (void)sceneWillResignActive:(id)scene{activity++;backupForeground=NO;setCueForeground(NO);}
- (void)scene:(id)scene willConnectToSession:(id)session options:(id)options{
    loadLibrary();loadLedger();loadMotion();if(Demo)seedInteractions();Hidden=N(Book[@"maskAmounts"])!=0;
    BOOL personalized=loadPersonalBalances();warmDisplayIndexes();
    if(!Demo&&!ReadError&&LedgerDirectory){
        NSURL *directory=LedgerDirectory;NSDate *start=[NSDate date];
        runLocal(^{@autoreleasepool{collectUnusedPhotos(directory,start);}});
    }
    self.window=[[UIWindow alloc]initWithWindowScene:scene];AppWindow=self.window;
    applyMode();Tabs=makeTabs();
    self.window.rootViewController=Tabs;
    [self.window makeKeyAndVisible];
    if(!Demo){billingDay=today();creditScheduleChanged=refreshCreditReminders;refreshCreditReminders();}
    if(!personalized){
        NSString *warning=@"部分初始待还金额未能安全匹配或写入。请在钱包中核对账户名称和实际待还。";
        notice(Tabs,@"请核对账户",claimNotice?F(@"%@\n%@",warning,claimNotice):warning);
    }
    else if(claimNotice)notice(Tabs,@"待报销标记",claimNotice);
}
@end
int main(int argc,char **argv){
    @autoreleasepool{return UIApplicationMain(argc,argv,nil,@"LedgerDelegate");}
}

