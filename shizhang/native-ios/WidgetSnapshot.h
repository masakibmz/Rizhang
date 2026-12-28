#pragma once
// Deliberately omit IDs, notes, account names, photos and import metadata.
// Hiding amounts removes them from the shared file, not just from the view.
static NSDictionary *widgetSnapshot(NSDictionary *snapshot,NSString *day,BOOL hidden){
    NSString *month=prefix(day,7);
    NSMutableDictionary *result=[@{@"version":@1,@"day":day,@"month":month,@"masked":@(hidden),
                                   @"currency":@"CNY",@"recent":[NSArray array]} mutableCopy];
    if(hidden)return [result copy];
    NSInteger daily=0,monthly=0,used=0,budget=N(snapshot[@"budget"]);
    NSMutableArray *top=[NSMutableArray new];
    for(NSDictionary *row in snapshot[@"rows"]){
        NSString *date=row[@"date"];
        if([date hasPrefix:month]){
            NSInteger expense=spending(row,NO);
            monthly+=expense;used+=spending(row,YES);
            if([date hasPrefix:day])daily+=expense;
        }
        NSUInteger at=0;
        while(at<top.count&&[date compare:top[at][@"date"]]<=0)at++;
        if(at<3){
            [top insertObject:row atIndex:at];
            if(top.count>3)[top removeObjectAtIndex:3];
        }
    }
    NSMutableArray *recent=[NSMutableArray new];
    for(NSDictionary *row in top){
        [recent addObject:@{@"type":row[@"type"],@"category":prefix(rowLabel(row),32),
                            @"date":prefix(row[@"date"],16),@"amount":row[@"amount"]}];
    }
    [result addEntriesFromDictionary:@{@"todayExpense":@(daily),@"monthExpense":@(monthly),
        @"budget":@(budget),@"budgetSpent":@(used),@"budgetRemaining":@(budget-used),@"recent":[recent copy]}];
    return [result copy];
}
static NSString *const skipLaunchEntryKey=@"RZSkipLaunchEntry";
static BOOL entryOnLaunch(void){
    return ![[NSUserDefaults standardUserDefaults] integerForKey:skipLaunchEntryKey];
}
static NSString *ledgerURLAction(NSString *url){
    NSString *key=text(url).lowercaseString;
    for(NSString *action in @[@"entry",@"ocr",@"voice"]){
        NSString *link=F(@"shizhang://%@",action);
        if(EQ(key,link)||EQ(key,[link stringByAppendingString:@"/"]))return action;
    }
    return nil;
}
static NSString *ledgerLaunchAction(NSString *url,BOOL openEntryOnLaunch){
    // An invalid URL must not fall through to the normal app-icon action.
    if(url)return ledgerURLAction(url);
    return openEntryOnLaunch?@"entry":nil;
}
#ifndef GNUSTEP
// The native Xcode host contains the Swift refresh bridge. The standalone
// app-only build can also report whether the extension survived re-signing.
@interface NSObject (RZWidgetReload)
+ (void)reloadLedgerWidgets;
@end
static BOOL widgetInstalled(void){
    NSURL *plugins=[NSBundle mainBundle].builtInPlugInsURL;
    if(!plugins)return NO;
    NSURL *bundle=[plugins URLByAppendingPathComponent:@"RizhangWidget.appex"];
    NSFileManager *fs=[NSFileManager defaultManager];
    return [fs fileExistsAtPath:[bundle URLByAppendingPathComponent:@"RizhangWidget"].path]&&
           [fs fileExistsAtPath:[bundle URLByAppendingPathComponent:@"Info.plist"].path];
}
static NSURL *widgetGroupURL(void){
    NSString *group=text([[NSBundle mainBundle] objectForInfoDictionaryKey:@"RZAppGroup"]);
    if(![group hasPrefix:@"group."])return nil;
    @try{return [[NSFileManager defaultManager] containerURLForSecurityApplicationGroupIdentifier:group];}
    @catch(...){return nil;}
}
static NSString *widgetInstallStatus(void){
    if(!widgetInstalled())return @"未安装扩展";
    return widgetGroupURL()?@"已安装 · 可共享":@"已安装 · 快捷记账";
}
static NSString *widgetInstructions(void){
    if(!widgetInstalled())return @"当前安装中没有日账小组件。请使用含扩展的 IPA 重新签名，保留 RizhangWidget.appex，覆盖安装后先打开一次日账。";
    NSString *detail=widgetGroupURL()?@"共享目录可用，组件将显示支出与预算。隐藏金额时不会共享金额或最近流水。":
        @"当前签名未提供共享目录，组件提供快捷记账。显示金额需要主应用和扩展拥有相同的 App Group 权限。";
    return F(@"长按桌面空白处，进入编辑并添加小组件，搜索「日账」。锁屏可在自定界面中添加。\n\n%@",detail);
}
static NSString *widgetDay;
static void refreshWidgetSnapshot(void){
    if(Demo)return;
    widgetDay=today();
    NSURL *shared=widgetGroupURL();
    if(!shared)return;
    @try{
        NSFileManager *files=[NSFileManager defaultManager];
        NSURL *url=[shared URLByAppendingPathComponent:@"widget-snapshot.json"];
        NSDictionary *data=widgetSnapshot(Book,widgetDay,ReadError||Hidden||amountsHidden(Book));
        if([readBookJSON(url) isEqual:data])return;
        if(!writeBookJSON(data,url))[files removeItemAtURL:url error:0];
        Class bridge=NSClassFromString(@"RZWidgetBridge");
        if([bridge respondsToSelector:@selector(reloadLedgerWidgets)])[bridge reloadLedgerWidgets];
    }@catch(...){/* A missing entitlement cannot roll back a local save. */}
}
#endif
