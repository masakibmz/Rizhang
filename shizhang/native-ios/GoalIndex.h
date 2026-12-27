#pragma once
// Goals have no bank account key. A journal reservation changes only the
// portion of an existing balance that can be spent.
static NSArray *savingGoals(void){return arrayOrEmpty(Book[@"savingGoals"]);}
static NSArray *savingPlans(void){return arrayOrEmpty(Book[@"savingPlans"]);}
static NSArray *savingJournal(void){return arrayOrEmpty(Book[@"savingJournal"]);}
static NSDictionary *savingItem(NSArray *list,NSString *uid){
    for(NSDictionary *obj in list)if(EQ(obj[@"id"],uid))return obj;
    return nil;
}
static NSArray *goalEvents;
static NSDictionary *goalCache;
static NSDictionary *goalIndex(void){
    NSArray *events=savingJournal();
    if(goalEvents==events&&goalCache)return goalCache;
    NSMutableDictionary *goals=[NSMutableDictionary new],*at=[NSMutableDictionary new],*pairs=[NSMutableDictionary new];
    NSInteger total=0;
    for(NSDictionary *e in events){
        NSInteger n=N(e[@"delta"]);if(!n)continue;
        NSString *key=e[@"account"],*goal=e[@"goal"];
        addCount(at,key,n);addCount(goals,goal,n);addCount(bucket(pairs,goal),key,n);
        total+=n;
    }
    goalEvents=events;goalCache=@{@"total":@(total),@"goals":goals,@"accounts":at,@"pairs":pairs};
    return goalCache;
}
static NSInteger goalSaved(NSString *uid){return uid.length?N(goalIndex()[@"goals"][uid]):0;}
static NSInteger goalHeld(NSString *key){return key.length?N(goalIndex()[@"accounts"][key]):0;}
static NSInteger goalPair(NSString *uid,NSString *key){return uid.length&&key.length?N(goalIndex()[@"pairs"][uid][key]):0;}
static NSInteger totalInGoals(void){return N(goalIndex()[@"total"]);}
static NSArray *pauseAccountPlans(NSString *key){
    NSMutableArray *plans=[NSMutableArray new];
    for(NSDictionary *p in savingPlans()){
        if(EQ(p[@"account"],key)&&N(p[@"enabled"])){
            NSMutableDictionary *paused=[p mutableCopy];paused[@"enabled"]=@NO;
            paused[@"reason"]=@"来源账户已删除";[plans addObject:paused];
        }else [plans addObject:p];
    }
    return plans;
}
