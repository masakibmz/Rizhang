#pragma once
// The selected tab and each presented sheet own independent UIKit stacks.
// The compose slot is an action and never supplies a navigation controller.
static UINavigationController *selectedNavigation(void){
    UIViewController *selected=Tabs.selectedViewController;
    return [selected isKindOfClass:[UINavigationController class]]?(UINavigationController *)selected:nil;
}
static UIViewController *visibleNavigationPage(void){
    UIViewController *host=Tabs;
    while(host.presentedViewController)host=host.presentedViewController;
    if(host==Tabs)host=selectedNavigation();
    return [host isKindOfClass:[UINavigationController class]]?((UINavigationController *)host).topViewController:host;
}
static BOOL sheetRoot(UIViewController *page){
    UINavigationController *nav=page.navigationController;
    return [nav isKindOfClass:[RZPageSheet class]]&&nav.viewControllers.count==1&&nav.topViewController==page;
}
static void pushPage(UIViewController *owner,UIViewController *page){
    UINavigationController *nav=owner==Tabs?selectedNavigation():owner.navigationController;
    if(!nav||(owner!=Tabs&&nav.topViewController!=owner)||nav.transitionCoordinator)return;
    endLedgerTransition();
    page.hidesBottomBarWhenPushed=YES;
    [nav pushViewController:page animated:easeOn()];
}
static void dismissOverlays(UIViewController *host,void (^done)(void)){
    UIViewController *overlay=host.presentedViewController;
    // A book can change in the confirmation alert's own dismissal handler.
    // Wait for that transition instead of requesting a second dismissal.
    if(overlay.beingDismissed&&overlay.transitionCoordinator){
        __block BOOL settled=NO;
        void (^finish)(void)=^{if(!settled){settled=YES;if(done)done();}};
        [overlay.transitionCoordinator animateAlongsideTransition:nil
            completion:^(id<UIViewControllerTransitionCoordinatorContext> context){
                if(context.cancelled&&host.presentedViewController)
                    [host dismissViewControllerAnimated:easeOn() completion:finish];
                else finish();
            }];
        return;
    }
    if(overlay&&!overlay.beingDismissed)[host dismissViewControllerAnimated:easeOn() completion:done];
    else if(done)done();
}
static BOOL resultPageVisible(UIViewController *page){
    if(page)return page.view.window&&visibleNavigationPage()==page;
    return !Tabs.presentedViewController&&selectedNavigation().viewControllers.count==1;
}
static UIViewController *entryPresentationHost(UIViewController *list){
    UINavigationController *nav=list.navigationController;
    return [nav isKindOfClass:[RZPageSheet class]]?nav:Tabs;
}
// Inspect only the top of each stack. A list below a trend page should
// never capture an edit launched from the current drill-down.
static UIViewController *activeRecordList(Class records,Class applied){
    UIViewController *list=nil;
    for(UIViewController *host=Tabs;host;host=host.presentedViewController){
        UIViewController *page=host==Tabs?selectedNavigation():host;
        if([page isKindOfClass:[UINavigationController class]])page=((UINavigationController *)page).topViewController;
        if([page isKindOfClass:records]||[page isKindOfClass:applied])list=page;
    }
    return list;
}
