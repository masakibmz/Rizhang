// Compiled only by simulator_ui.py. SHIZHANG_REVIEW selects an in-memory book.
// Report just the step and assertion, never UI contents or screenshots.
@interface UITab (SimulatorUI)
@property(readonly) NSString *title;
@end

static void uiProgress(NSString *result){
    NSURL *url=[[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:@"rz-ui.txt"];
    [result writeToURL:url atomically:YES encoding:4 error:0];
}
static UIButton *headerButton(UIView *parent,NSString *name){
    if([parent isKindOfClass:[UIButton class]]&&EQ(parent.accessibilityLabel,name))return (UIButton *)parent;
    for(UIView *child in parent.subviews){
        UIButton *found=headerButton(child,name);if(found)return found;
    }
    return nil;
}
static BOOL checkHeader(LedgerScreen *page,NSArray *actions){
    UIView *header=page->pageHeader;
    if(!header.window||header.hidden||W(header)!=page->width)return NO;
    for(NSInteger i=0;i<actions.count;i++){
        UIButton *button=headerButton(header,actions[i]);
        if(!button||!button.configuration.image||button.hidden||!button.enabled)return NO;
        CGPoint center=[button convertPoint:(CGPoint){W(button)*.5,H(button)*.5} toView:header];
        double right=W(header)-RZPageInset-RZAction*.5;
        if(fabs(center.y-RZTopCenter)>1||fabs(center.x-(right-(actions.count-i-1)*RZActionStep))>1)return NO;
        UIView *hit=[AppWindow hitTest:[header convertPoint:center toView:AppWindow] withEvent:nil];
        if(hit!=button&&![hit isDescendantOfView:button])return NO;
    }
    return YES;
}
static NSInteger checkSwitches(UIView *parent){
    NSInteger found=0;
    for(UIView *child in parent.subviews){
        if([child isKindOfClass:[UISwitch class]]){
            if(W(child)<40||H(child)<20||fabs(child.frame.origin.x+W(child)+RZInset-W(parent))>1)return -1;
            found++;
        }else{
            NSInteger count=checkSwitches(child);
            if(count<0)return -1;
            found+=count;
        }
    }
    return found;
}
@implementation LedgerWallet (SimulatorUI)
- (BOOL)turnInProgress{return turnStage!=nil;}
- (BOOL)checkActions{
    NSString *gridAction=expanded&&!opened?@"收起为叠卡":F(@"展开全部 %lu 个账户",names.count);
    return !turnStage&&checkHeader(self,@[Hidden?@"显示金额":@"隐藏金额",gridAction,@"新建账户"]);
}
- (BOOL)checkGridAndOpen{
    if(!expanded||opened||![self checkActions]||scrollLimit(scroll)<45)return NO;
    placeScroll(scroll,45);
    [self tapped:passes[4]];
    return YES;
}
- (BOOL)checkDetail{
    if(!opened||![self checkActions]||scrollLimit(scroll)<20)return NO;
    placeScroll(scroll,20);
    [headerButton(pageHeader,@"隐藏金额") sendActionsForControlEvents:tapEvent];
    [self.view layoutIfNeeded];
    return Hidden&&fabs(scrollY-45)<1&&fabs(scroll.contentOffset.y-20)<1&&[self checkActions];
}
- (BOOL)checkGridReturn{
    return !opened&&expanded&&fabs(scroll.contentOffset.y-45)<1&&[self checkActions];
}
- (void)useGrid{[fold sendActionsForControlEvents:tapEvent];}
@end

#define UI_CHECK(test) do { if(!(test)){uiProgress(F(@"FAIL step %ld, line %d",step,__LINE__));return;} } while(0)
@implementation LedgerTabs (SimulatorUI)
- (void)checkUI:(NSNumber *)index{
    long step=N(index);
    [AppWindow layoutIfNeeded];
    LedgerScreen *page=tabRoot(self.selectedIndex);
    LedgerWallet *wallet=(LedgerWallet *)tabRoot(RZWalletTab);
    // On a cold simulator a push can take longer than the nominal animation
    // duration. UIKit ignores close requests while the transition is active.
    UIViewController *visible=visibleNavigationPage();
    BOOL moving=self.transitionCoordinator||visible.transitionCoordinator||
                visible.navigationController.transitionCoordinator||[wallet turnInProgress]||dayFlight;
    static int waits;
    if(moving&&++waits<200){
        uiProgress(F(@"Waiting for transition at step %ld",step));
        [self performSelector:@selector(checkUI:) withObject:index afterDelay:.10];
        return;
    }
    UI_CHECK(!moving);
    waits=0;
    uiProgress(F(@"Running step %ld",step));
    switch(step){
        case 0:{
            UI_CHECK(Demo&&supportsGlass()&&self.tabs.count==RZTabCount);
            UI_CHECK(isNight()==[Review hasPrefix:@"dark"]);
            for(UITab *tab in self.tabs){UI_CHECK(tab.title.length==2&&tab.image);}
            UI_CHECK(checkHeader(page,(@[@"查看月历",@"搜索"])));
            [headerButton(page->pageHeader,@"查看月历") sendActionsForControlEvents:tapEvent];
            break;
        }
        case 1:
            UI_CHECK(page==billPages[1]&&checkHeader(page,(@[@"按日查看",@"搜索"])));
            [headerButton(page->pageHeader,@"按日查看") sendActionsForControlEvents:tapEvent];
            break;
        case 2:
            UI_CHECK(page==billPages[0]&&checkHeader(page,(@[@"查看月历",@"搜索"])));
            [headerButton(page->pageHeader,@"搜索") sendActionsForControlEvents:tapEvent];
            break;
        case 3:
            UI_CHECK([visible isKindOfClass:[LedgerList class]]);
            UI_CHECK(visible.navigationController==selectedNavigation()&&visible.view.window);
            [(LedgerScreen *)visible close];
            break;
        case 4:
            UI_CHECK(selectedNavigation().topViewController==page);
            UI_CHECK(visible==page);
            UI_CHECK(checkHeader(page,(@[@"查看月历",@"搜索"])));
            self.selectedIndex=RZReportTab;
            break;
        case 5:{
            UI_CHECK([page isKindOfClass:[LedgerReport class]]&&page->pageHeader.window);
            [(LedgerReport *)page reviewSwitch];
            NSMutableDictionary *cards=[NSMutableDictionary new];
            for(long i=0;i<16;i++)cards[F(@"演示卡%ld",i)]=@{@"type":@1,@"issuer":@"建设银行"};
            NSArray *order=@[@"演示卡0",@"演示卡1",@"演示卡2",@"演示卡3",@"招商银行"];
            UI_CHECK(commit((@{@"wallet":cards,@"cardOrder":order})));
            break;
        }
        case 6:self.selectedIndex=RZWalletTab;break;
        case 7:
            UI_CHECK(page==wallet&&[wallet checkActions]);
            [wallet useGrid];break;
        case 8:UI_CHECK([wallet checkGridAndOpen]);break;
        case 9:
            UI_CHECK([wallet checkDetail]);
            [headerButton(page->pageHeader,@"新建账户") sendActionsForControlEvents:tapEvent];break;
        case 10:
            UI_CHECK([visibleNavigationPage() isKindOfClass:[RZAccount class]]);
            [(RZAccount *)visibleNavigationPage() close];break;
        case 11:
            UI_CHECK(visibleNavigationPage()==wallet&&[wallet checkActions]);
            [wallet useGrid];break;
        case 12:
            UI_CHECK([wallet checkGridReturn]);
            [wallet useGrid];break;
        case 13:
            UI_CHECK([wallet checkActions]);
            [wallet reviewOpen];break;
        case 14:
            UI_CHECK([wallet checkActions]);
            [wallet useGrid];break;
        case 15:
            UI_CHECK([wallet checkActions]);
            self.selectedIndex=RZSettingsTab;break;
        case 16:
            UI_CHECK([page isKindOfClass:[LedgerSettings class]]&&checkSwitches(page->scroll)==6);
            [self add];break;
        case 17:{
            Entry *entry=(Entry *)visibleNavigationPage();
            UI_CHECK([entry isKindOfClass:[Entry class]]&&entry->mode.window&&entry->actionKey.window);
            [entry close];break;
        }
        case 18:
            UI_CHECK(self.selectedIndex==RZSettingsTab&&visibleNavigationPage()==page);
            uiProgress(F(@"PASS %.0fx%.0f, %@, day/calendar/search/report/wallet/account/settings/entry",
                         W(AppWindow),H(AppWindow),Review));
            return;
    }
    [self performSelector:@selector(checkUI:) withObject:@(step+1) afterDelay:.95];
}
@end
#undef UI_CHECK
