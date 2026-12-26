#import "Pages.h"
#import "Home.h"
#import "Inventory.h"
#import "Transfer.h"
#import "CreditReminders.h"
#import "PersonalBalances.h"

// UIKit owns selection, the liquid indicator, tab gestures and accessibility.
// No overlay is placed on the system tab bar.
@interface LedgerTabs:UITabBarController <UITabBarControllerDelegate>{
    UIButton *addButton;
    BOOL reviewing;
}
- (void)add;
@end
static NSArray *screens;
#import "DayFlight.h"
#import "../tests/interaction.h"

static void refreshPage(void){
    if(Tabs.selectedIndex<screens.count){
        LedgerScreen *page=screens[Tabs.selectedIndex];[page reload];
    }
}
static UIColor *barTint(void){return ORANGE;}
@implementation LedgerTabs
- (void)viewDidLoad{
    [super viewDidLoad];self.view.tintColor=barTint();self.tabBar.tintColor=barTint();
    if(!Prominent)addButton=glassButton(self.view,box(0,0,58,58),@"plus",@"记一笔",self,@selector(add),YES);
}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    if(addButton){
        [self.view bringSubviewToFront:addButton];
        double y=self.tabBar.frame.origin.y;
        if(y<=0||y>H(self.view))y=H(self.view)-self.view.safeAreaInsets.bottom-63;
        addButton.frame=box(W(self.view)-78,y-68,58,58);
    }
}
- (void)add{feedback();if(!self.presentedViewController)openEntry(self,nil);}
- (BOOL)tabBarController:(UITabBarController *)controller shouldSelectTab:(UITab *)tab{
    [saveConfirmation expire];
    if(EQ(tab.identifier,@"compose")){[self add];return NO;}
    ledgerTabWillChange([controller.tabs indexOfObject:tab]);
    return YES;
}
- (BOOL)tabBarController:(UITabBarController *)controller shouldSelectViewController:(UIViewController *)vc{
    [saveConfirmation expire];
    NSUInteger index=[screens indexOfObject:vc];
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
    if(dayFlight||self.presentedViewController||self.selectedIndex!=0||!home->list.window||month->list||!easeOn())return;
    UIScrollView *list=home->list;
    if(home->trackingReel||home->reelClock||list.tracking||list.dragging||list.decelerating||
       CACurrentMediaTime()-home->lastInteraction<.8){
        [self performSelector:@selector(warmCalendar) withObject:nil afterDelay:.85];
        return;
    }
    prepareLedgerEndpoint(0,Day);
}
- (void)review{
    if(!Demo)return;
    if([Review containsString:@"-report"])[(LedgerReport *)screens[2] reviewGraph];
    if([Review containsString:@"-wallet"])[(LedgerWallet *)screens[3] reviewDeck];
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
    screens=@[[LedgerHome new],[LedgerCalendar new],[LedgerReport new],[LedgerWallet new]];
    NSArray *titles=@[@"账单",@"月历",@"报告",@"钱包",@"记一笔"];
    NSArray *symbols=@[@"list.bullet.rectangle",@"calendar",@"chart.bar",@"wallet.bifold",@"plus.circle.fill"];
    NSArray *keys=@[@"records",@"calendar",@"report",@"wallet",@"compose"];
    Prominent=[LedgerTabs instancesRespondToSelector:@selector(setProminentTabIdentifier:)];
    LedgerTabs *root;
    if(NSClassFromString(@"UITab")){
        NSMutableArray *tabs=[NSMutableArray new];
        for(int i=0;i<(Prominent?5:4);i++){
            UIImage *image=symbol(symbols[i],i==4?31:21);
            if(i==4)image=[image imageWithTintColor:barTint() renderingMode:1];
            UITab *tab=[[UITab alloc] initWithTitle:titles[i] image:image identifier:keys[i] viewControllerProvider:^UIViewController *(UITab *item){
                return i==4?[UIViewController new]:screens[i];
            }];
            [tabs addObject:tab];
        }
        root=[[LedgerTabs alloc]initWithTabs:tabs];
        if(Prominent)root.prominentTabIdentifier=@"compose";
    }else{
        root=[LedgerTabs new];
        for(int i=0;i<4;i++){
            LedgerScreen *vc=screens[i];vc.tabBarItem=[[UITabBarItem alloc]initWithTitle:titles[i] image:symbol(symbols[i],21) tag:i];
        }
        root.viewControllers=screens;
    }
    root.delegate=root;
    if(Demo){
        if([Review containsString:@"-calendar"]||[Review hasSuffix:@"-reel"])root.selectedIndex=1;
        if([Review containsString:@"-report"])root.selectedIndex=2;
        if([Review containsString:@"-wallet"])root.selectedIndex=3;
    }
    return root;
}
@interface LedgerDelegate : UIResponder <UIApplicationDelegate> @end
@implementation LedgerDelegate @end
@interface LedgerSceneDelegate : UIResponder <UIWindowSceneDelegate>{
    long activity;
}
@property(strong) UIWindow *window;
@end
@implementation LedgerSceneDelegate
- (void)runPlans:(NSNumber *)token{
    if(N(token)!=activity||Demo)return;
    NSString *now=stamp([NSDate date]);
    double delay=hi(1,60-N(piece(now,17,2)));
    if(saveConfirmation)delay=6;
    else if(savingPlans().count){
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
    [self performSelector:@selector(runPlans:) withObject:token afterDelay:delay];
}
- (void)sceneDidBecomeActive:(id)scene{
    activity++;[self runPlans:@(activity)];
}
- (void)sceneWillResignActive:(id)scene{activity++;}
- (void)scene:(id)scene willConnectToSession:(id)session options:(id)options{
    loadLibrary();loadLedger();if(Demo)seedInteractions();Hidden=N(Book[@"maskAmounts"])!=0;
    BOOL personalized=loadPersonalBalances();
    self.window=[[UIWindow alloc]initWithWindowScene:scene];AppWindow=self.window;
    applyMode();Tabs=makeTabs();
    self.window.rootViewController=Tabs;
    [self.window makeKeyAndVisible];
    if(!Demo){creditScheduleChanged=refreshCreditReminders;refreshCreditReminders();}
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

