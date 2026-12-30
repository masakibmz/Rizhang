#pragma once
// Exercise the app's navigation decisions with in-memory controller stacks.
// Gesture handling and appearance transitions still belong to UIKit.
@class UINavigationController;
@protocol UIViewControllerTransitionCoordinatorContext
@property(readonly,getter=isCancelled) BOOL cancelled;
@end
@interface RZTransitionStub:NSObject<UIViewControllerTransitionCoordinatorContext>
@property(getter=isCancelled) BOOL cancelled;
- (BOOL)animateAlongsideTransition:(id)animation completion:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))done;
@end
@implementation RZTransitionStub
- (BOOL)animateAlongsideTransition:(id)animation completion:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))done{
    done(self);return YES;
}
@end
@interface UIViewController:NSObject
@property(strong) id window;
@property(strong) UIViewController *presentedViewController,*selectedViewController;
@property(weak) UINavigationController *navigationController;
@property(strong) RZTransitionStub *transitionCoordinator;
@property BOOL hidesBottomBarWhenPushed,beingDismissed;
@end
@implementation UIViewController
- (instancetype)init{self=[super init];self.window=[NSObject new];return self;}
- (instancetype)view{return self;}
- (void)reload{}
- (void)dismissViewControllerAnimated:(BOOL)flag completion:(void (^)(void))done{
    self.presentedViewController=nil;if(done)done();
}
@end
@interface UINavigationController:UIViewController
@property(copy) NSArray *viewControllers;
@end
@implementation UINavigationController
- (UIViewController *)topViewController{return self.viewControllers.lastObject;}
- (void)pushViewController:(UIViewController *)page animated:(BOOL)flag{
    page.navigationController=self;
    self.viewControllers=[(self.viewControllers?:@[]) arrayByAddingObject:page];
}
@end
@interface RZPageSheet:UINavigationController @end
@implementation RZPageSheet @end
@interface RZTestList:UIViewController @end
@implementation RZTestList @end
@interface RZTestPayments:UIViewController @end
@implementation RZTestPayments @end
static UIViewController *Tabs;
static BOOL easeOn(void){return YES;}
static void endLedgerTransition(void){}
#import "../native-ios/Navigation.h"

static int checkNavigation(void){
    Tabs=[UIViewController new];
    UINavigationController *nav=[UINavigationController new];
    Tabs.selectedViewController=nav;
    UIViewController *root=[UIViewController new],*trend=[UIViewController new];
    [nav pushViewController:root animated:NO];
    TEST(resultPageVisible(nil)&&!sheetRoot(root));
    RZTestList *first=[RZTestList new],*second=[RZTestList new];
    pushPage(root,first);pushPage(first,trend);
    TEST(!activeRecordList([RZTestList class],[RZTestPayments class]));
    pushPage(root,second); // A stale source must never double-push.
    TEST(nav.viewControllers.count==3);
    pushPage(trend,second);
    TEST(first.hidesBottomBarWhenPushed&&trend.hidesBottomBarWhenPushed&&second.hidesBottomBarWhenPushed);
    TEST(!sheetRoot(second)&&resultPageVisible(second)&&!resultPageVisible(first)&&!resultPageVisible(nil));
    Tabs.presentedViewController=[UIViewController new]; // Record flight and nested editor
    Tabs.presentedViewController.presentedViewController=[RZPageSheet new];
    TEST(activeRecordList([RZTestList class],[RZTestPayments class])==second&&!resultPageVisible(second));
    __block int finished=0;
    dismissOverlays(entryPresentationHost(second),^{finished++;});
    TEST(finished==1&&resultPageVisible(second)&&nav.viewControllers.count==4);
    nav.viewControllers=@[root,first];TEST(resultPageVisible(first)&&!resultPageVisible(second));
    nav.viewControllers=@[root];TEST(resultPageVisible(nil)&&!root.hidesBottomBarWhenPushed);
    RZPageSheet *reminder=[RZPageSheet new];
    UIViewController *prompt=[UIViewController new];
    Tabs.presentedViewController=reminder;
    [reminder pushViewController:prompt animated:NO];
    TEST(sheetRoot(prompt));
    RZTestPayments *payments=[RZTestPayments new];
    pushPage(prompt,payments);
    reminder.presentedViewController=[RZPageSheet new];
    TEST(activeRecordList([RZTestList class],[RZTestPayments class])==payments&&!sheetRoot(payments));
    dismissOverlays(entryPresentationHost(payments),^{finished++;});
    TEST(finished==2&&resultPageVisible(payments)&&Tabs.presentedViewController==reminder);
    reminder.beingDismissed=YES;reminder.transitionCoordinator=[RZTransitionStub new];
    dismissOverlays(Tabs,^{finished++;});
    RZTransitionStub *cancelled=[RZTransitionStub new];cancelled.cancelled=YES;
    reminder.beingDismissed=YES;reminder.transitionCoordinator=cancelled;
    dismissOverlays(Tabs,^{finished++;});
    TEST(!Tabs.presentedViewController);
    dismissOverlays(Tabs,^{finished++;});
    TEST(finished==5);
    Tabs.selectedViewController=[UIViewController new];TEST(!selectedNavigation());
    Tabs=nil;
    puts("Navigation mock PASS: nested push, stale source, visible undo scope, modal editor, reminder stack and book reset completion");
    return 0;
}
