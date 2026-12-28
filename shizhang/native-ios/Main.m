#import "Pages.h"
#import "Home.h"
#import "Inventory.h"
#import "Transfer.h"
#import "CreditReminders.h"
#import "PersonalBalances.h"
#import "CreditDueSheet.h"
#import "PhotoCleanup.h"
#import "CloudPanel.h"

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
static NSOperationQueue *displayQueue;
static __weak NSArray *scheduled;
static NSArray *excluded;
static void warmDisplayIndexes(void){
    long epoch=BookEpoch;
    NSArray *list=ROWS,*removed=Book[@"removedAccounts"];
    if(Demo||list.count<RZWarmRowThreshold||(scheduled==list&&excluded==removed))return;
    if(!displayQueue){displayQueue=[NSOperationQueue new];displayQueue.maxConcurrentOperationCount=1;}
    scheduled=list;excluded=removed;
    NSArray *blocked=unavailableAccountKeys();
    BOOL needAccounts=accountRows!=list,needCatalog=catalogRows!=list,needSavings=savingsRows!=list;
    [displayQueue cancelAllOperations];
    [displayQueue addOperationWithBlock:^{
        @autoreleasepool{
            NSDictionary *accounts=needAccounts?buildAccountIndex(list):nil;
            NSDictionary *reserves=needSavings?buildSavingsIndex(list):nil;
            NSDictionary *picks=buildEntryHistory(list,blocked);
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(epoch!=BookEpoch||ROWS!=list)return;
                if(accounts&&accountRows!=list){cachedAccounts=accounts;accountRows=list;}
                if(reserves&&savingsRows!=list){cachedSavings=reserves;savingsRows=list;}
                if(removed==Book[@"removedAccounts"]){
                    cachedHistory=picks;historyRows=list;historyRemoved=removed;
                }
            }];
            if(!needCatalog)return;
            NSDictionary *summary=profileRows(list);
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(epoch==BookEpoch&&ROWS==list&&catalogRows!=list){cachedCatalog=summary;catalogRows=list;}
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
#import "BookCaches.h"
static LedgerTabs *makeTabs(void);
static void resetBookActivity(void);
static BOOL switchingBook;
static BOOL canChangeBook(void){return !switchingBook&&!archiveReading&&!writingArchive&&!dayFlight;}
static void didPublishLedger(BOOL replaced){
    refreshWidgetSnapshot();
    if(replaced){
        resetCloudProgress();
        // A restored backup may belong to a different sync scope.
        setBackupSetting(@"rz.cloud.enabled",0);
    }
    queueCloudSync(NO);
}
static void didChangeBook(void){
    stopCues();cancelCloudJobs();refreshWidgetSnapshot();
    [displayQueue cancelAllOperations];scheduled=nil;excluded=nil;
    [saveConfirmation expire];lastSavedRecord=nil;pinchDate=nil;
    restoreEpoch++;clearLedgerCaches();resetLedgerImages();
    BOOL loaded=loadPersonalBalances();
    switchingBook=YES;refreshCreditReminders();
    [Tabs dismissViewControllerAnimated:easeOn() completion:^{
        // Inactive screens may still own a wallet detail, a search result,
        // an animated report or a day filter. Release the whole old UI.
        Tabs=makeTabs();AppWindow.rootViewController=Tabs;
        switchingBook=NO;applyMode();refreshPage();resetBookActivity();queueCloudSync(NO);
        if(!loaded||claimNotice)notice(Tabs,@"请核对账本",claimNotice?:@"请在钱包核对初始账户。");
    }];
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
    NSString *checkedDay,*billingDay,*pendingAction;
    NSInteger linkAttempt;
}
@property(strong) UIWindow *window;
@end
static __weak LedgerSceneDelegate *activeScene;
@implementation LedgerSceneDelegate
- (void)bookOpened{
    checkedDay=nil;billingDay=today();pendingAction=nil;
    if(cloudForeground)[self runPlans:@(++activity)];
}
- (void)checkCredit:(NSNumber *)token{
    if(N(token)!=activity||Demo||ReadError)return;
    NSString *day=today();
    NSInteger seen=[[NSUserDefaults standardUserDefaults] integerForKey:bookPreference(duePromptPreference)];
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
    if(!EQ(widgetDay,prefix(now,10)))refreshWidgetSnapshot();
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
- (void)openPendingLink{
    if(!pendingAction||Demo||ReadError||!cloudForeground)return;
    if(!Tabs.view.window||dayFlight||Tabs.presentedViewController){
        // A deep link must never dismiss a draft or a consent prompt.
        if(++linkAttempt<=12)[self performSelector:@selector(openPendingLink) withObject:nil afterDelay:.35];
        else pendingAction=nil;
        return;
    }
    NSString *action=pendingAction;pendingAction=nil;
    [saveConfirmation expire];
    if(EQ(action,@"voice")){openVoice(Tabs,lastEntryUnit(),nil);return;}
    Entry *entry=[Entry new];entry->initialAction=action;showSheet(Tabs,entry);
}
- (void)scene:(id)scene openURLContexts:(NSSet *)contexts{
    UIOpenURLContext *context=contexts.anyObject;
    pendingAction=ledgerURLAction(context.URL.absoluteString);linkAttempt=0;
    [self openPendingLink];
}
- (void)sceneDidBecomeActive:(id)scene{
    cloudForeground=YES;refreshWidgetSnapshot();[self openPendingLink];queueCloudSync(NO);
    activity++;backupForeground=YES;checkedDay=nil;[self runPlans:@(activity)];setCueForeground(YES);
}
- (void)sceneWillResignActive:(id)scene{cloudForeground=NO;[activeVoice cancelCapture];activity++;backupForeground=NO;setCueForeground(NO);}
- (void)scene:(id)scene willConnectToSession:(id)session options:(id)options{
    activeScene=self;ledgerPublished=didPublishLedger;
    ledgerDidSwitch=didChangeBook;ledgerCanSwitch=canChangeBook;
    loadLibrary();loadLedger();loadMotion();if(Demo)seedInteractions();
    BOOL personalized=loadPersonalBalances();warmDisplayIndexes();
    if(!Demo&&!ReadError&&activeLedgerDirectory()){
        NSURL *directory=activeLedgerDirectory();NSDate *start=[NSDate date];
        runLocal(^{@autoreleasepool{collectUnusedPhotos(directory,start);}});
    }
    self.window=[[UIWindow alloc]initWithWindowScene:scene];AppWindow=self.window;
    applyMode();Tabs=makeTabs();
    self.window.rootViewController=Tabs;
    [self.window makeKeyAndVisible];
    UIOpenURLContext *context=((UISceneConnectionOptions *)options).URLContexts.anyObject;
    // Queue this only at scene creation. Resuming, changing books and
    // dismissing a warning must never create a second blank entry.
    BOOL autoEntry=!Demo&&!ReadError&&personalized&&!claimNotice&&
        !((UISceneConnectionOptions *)options).notificationResponse&&entryOnLaunch();
    pendingAction=ledgerLaunchAction(context.URL.absoluteString,autoEntry);linkAttempt=0;
    if(!Demo){billingDay=today();creditScheduleChanged=refreshCreditReminders;refreshCreditReminders();}
    if(ReadError)notice(Tabs,@"已暂停写入",ReadError);
    else if(!personalized){
        NSString *warning=@"部分初始待还金额未能安全匹配或写入。请在钱包中核对账户名称和实际待还。";
        notice(Tabs,@"请核对账户",claimNotice?F(@"%@\n%@",warning,claimNotice):warning);
    }
    else if(claimNotice)notice(Tabs,@"待报销标记",claimNotice);
}
@end
static void resetBookActivity(void){[activeScene bookOpened];}
int main(int argc,char **argv){
    @autoreleasepool{return UIApplicationMain(argc,argv,nil,@"LedgerDelegate");}
}

