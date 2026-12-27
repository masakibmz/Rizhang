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
static NSString *ledgerURLAction(NSString *url){
    NSString *key=text(url).lowercaseString;
    for(NSString *action in @[@"entry",@"ocr",@"voice"]){
        NSString *link=F(@"shizhang://%@",action);
        if(EQ(key,link)||EQ(key,[link stringByAppendingString:@"/"]))return action;
    }
    return nil;
}
#ifndef GNUSTEP
// The paid host contains a tiny Swift bridge. The standalone zig build
// has no WidgetKit/Swift dependency and no App Group in its Info.plist.
@interface NSObject (RZWidgetReload)
+ (void)reloadLedgerWidgets;
@end
static NSString *widgetDay;
static void refreshWidgetSnapshot(void){
    if(Demo)return;
    widgetDay=today();
    NSString *group=text([[NSBundle mainBundle] objectForInfoDictionaryKey:@"RZAppGroup"]);
    if(![group hasPrefix:@"group."])return;
    @try{
        NSFileManager *files=[NSFileManager defaultManager];
        NSURL *shared=[files containerURLForSecurityApplicationGroupIdentifier:group];
        if(!shared)return;
        NSURL *url=[shared URLByAppendingPathComponent:@"widget-snapshot.json"];
        NSDictionary *data=widgetSnapshot(Book,widgetDay,ReadError||Hidden||N(Book[@"maskAmounts"]));
        if([readBookJSON(url) isEqual:data])return;
        if(!writeBookJSON(data,url))[files removeItemAtURL:url error:0];
        Class bridge=NSClassFromString(@"RZWidgetBridge");
        if([bridge respondsToSelector:@selector(reloadLedgerWidgets)])[bridge reloadLedgerWidgets];
    }@catch(...){/* A missing entitlement cannot roll back a local save. */}
}
#endif
