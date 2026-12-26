#pragma once
// Local calendar arithmetic keeps a plan at the selected wall-clock time
// across DST and clamps the 29th/30th/31st only in short months.
enum { GoalOnce, GoalDaily, GoalWeekly, GoalMonthly };
static NSString *goalAddDays(NSString *day,long step){
    long value=N(piece(day,8,2))+step;
    long last=lastDayOfMonth(N(prefix(day,4)),N(piece(day,5,2)));
    return value<=last?monthDate(day,0,value):monthDate(day,1,value-last);
}
static NSString *goalNextTime(NSString *last,NSInteger cycle,long anchor){
    if(!cycle||last.length!=19)return @"";
    NSString *date=cycle==GoalMonthly?monthDate(last,1,anchor):goalAddDays(last,cycle==GoalWeekly?7:1);
    return date.length?F(@"%@ %@",date,piece(last,11,8)):@"";
}
static NSString *goalFirstTime(NSString *first,NSInteger cycle,NSString *now){
    if(first.length!=19||cycle<0||cycle>GoalMonthly)return @"";
    if([first compare:now]>=0)return first;
    if(!cycle)return @"";
    NSString *todayKey=prefix(now,10);
    long anchor=N(piece(first,8,2));
    if(cycle==GoalMonthly)todayKey=monthDate(now,0,anchor);
    if(cycle==GoalWeekly)todayKey=goalAddDays(todayKey,(7-(civilDay(todayKey)-civilDay(first))%7)%7);
    NSString *candidate=F(@"%@ %@",todayKey,piece(first,11,8));
    return [candidate compare:now]<0?goalNextTime(candidate,cycle,anchor):candidate;
}
static BOOL saveGoalItem(NSString *field,NSDictionary *value,BOOL remove){
    NSMutableArray *list=[NSMutableArray new];BOOL found=NO;
    for(NSDictionary *r in arrayOrEmpty(Book[field])){
        if(!EQ(r[@"id"],value[@"id"])){[list addObject:r];continue;}
        if(!remove)[list addObject:[value copy]];
        found=YES;
    }
    if(remove&&!found)return NO;
    if(!found)[list addObject:[value copy]];
    return commit(@{field:list});
}
static BOOL closeSavingGoal(NSString *uid){
    if(goalSaved(uid)||!savingItem(savingGoals(),uid))return NO;
    NSMutableArray *goals=[NSMutableArray new],*plans=[NSMutableArray new];
    for(NSDictionary *g in savingGoals())if(!EQ(g[@"id"],uid))[goals addObject:g];
    for(NSDictionary *p in savingPlans())if(!EQ(p[@"goal"],uid))[plans addObject:p];
    return commit(@{@"savingGoals":goals,@"savingPlans":plans});
}
static NSDictionary *goalEvent(NSString *uid,NSString *key,NSInteger delta,NSString *date,NSString *plan,NSString *reason){
    return @{@"id":[[NSUUID UUID] UUIDString],@"goal":uid,@"account":key,@"delta":@(delta),
             @"date":date,@"plan":plan?:@"",@"reason":reason?:@""};
}
static NSArray *plansAfterGoalProgress(NSArray *plans,NSDictionary *credits){
    NSMutableArray *result=[NSMutableArray new];
    for(NSDictionary *p in plans){
        NSString *uid=p[@"goal"];
        NSInteger target=N(savingItem(savingGoals(),uid)[@"target"]);
        if(N(p[@"enabled"])&&target>0&&goalSaved(uid)+N(credits[uid])>=target){
            NSMutableDictionary *paused=[p mutableCopy];
            paused[@"enabled"]=@NO;paused[@"reason"]=@"目标已达成";[result addObject:paused];
        }else [result addObject:p];
    }
    return result;
}
static NSArray *goalSources(NSString *uid,BOOL take){
    if(!take)return savingsOptions(NO);
    NSMutableArray *keys=[NSMutableArray new];
    for(NSString *key in allAccountKeys())if(goalPair(uid,key)>0)[keys addObject:key];
    return keys;
}
static BOOL saveToGoal(NSString *uid,NSDictionary *parts,BOOL take,NSString *date,NSString **why){
    *why=@"请选择账户并填写金额。";
    if(!parts.count||!savingItem(savingGoals(),uid)||!toDate(date))return NO;
    NSArray *opts=goalSources(uid,take);
    NSMutableArray *events=[NSMutableArray new];
    for(NSString *key in parts){
        if(![opts containsObject:key]||![parts[key] isKindOfClass:[NSNumber class]])return NO;
        if(accountRemoved(key)){*why=@"该来源账户已删除，请先在设置中恢复。";return NO;}
        NSInteger n=N(parts[key]);if(n<=0||n>999999999999L)return NO;
        if(!take&&(!knownAccount(key)||n>payableFunds(key))){
            *why=F(@"「%@」可支配余额不足，当前为 %@。",accountDisplay(key),fundText(key));return NO;
        }
        if(take&&n>goalPair(uid,key)){
            *why=F(@"最多可从「%@」取回 %@。",accountDisplay(key),money(goalPair(uid,key)));return NO;
        }
        [events addObject:goalEvent(uid,key,take?-n:n,date,nil,nil)];
    }
    [events addObjectsFromArray:savingJournal()];
    *why=ReadError?:@"请检查可用存储空间。";
    NSArray *plans=plansAfterGoalProgress(savingPlans(),@{uid:@(take?-savingsTotal(parts):savingsTotal(parts))});
    return commit(@{@"savingJournal":sortedRows(events),@"savingPlans":plans});
}
static NSString *planLabel(NSDictionary *plan){
    NSString *at=text(plan[@"first"]),*h=piece(at,11,5);
    switch(N(plan[@"cycle"])){
        case GoalDaily:return F(@"每天 %@",h);
        case GoalWeekly:return F(@"每%@ %@",weekday(prefix(at,10)),h);
        case GoalMonthly:return F(@"每月 %ld 日 %@",(long)N(piece(at,8,2)),h);
        default:return F(@"仅一次 %@",prefix(at,16));
    }
}
// Calculate overdue occurrences in chronological order. Update both the
// journal and all cursors in a single commit, so a failed write is retryable.
static NSInteger runGoalPlans(NSString *now){
    if(ReadError||!savingPlans().count)return 0;
    BOOL ready=NO;
    for(NSDictionary *plan in savingPlans())if(N(plan[@"enabled"])&&text(plan[@"next"]).length&&[plan[@"next"] compare:now]<=0){ready=YES;break;}
    if(!ready)return 0;
    NSMutableArray *plans=[NSMutableArray new],*events=[NSMutableArray new];
    for(NSDictionary *p in savingPlans())[plans addObject:[p mutableCopy]];
    NSMutableDictionary *credited=[NSMutableDictionary new],*spent=[NSMutableDictionary new];
    NSArray *eligible=savingsOptions(NO);
    NSInteger processed=0;
    while(processed<512){
        NSMutableDictionary *p=nil;
        for(NSMutableDictionary *test in plans){
            NSString *next=text(test[@"next"]);
            if(!N(test[@"enabled"])||!next.length||[next compare:now]>0)continue;
            if(!p||[next compare:p[@"next"]]<0)p=test;
        }
        if(!p)break;
        processed++;
        NSString *key=text(p[@"account"]),*uid=text(p[@"goal"]),*due=text(p[@"next"]),*why=@"";
        NSDictionary *goal=savingItem(savingGoals(),uid);
        NSInteger n=N(p[@"amount"]),limit=N(goal[@"target"]),balance=goalSaved(uid)+N(credited[uid]);
        if(!goal||!key.length||n<=0||n>999999999999L||due.length!=19||!text(p[@"id"]).length){
            p[@"enabled"]=@NO;p[@"reason"]=@"请核对计划";continue;
        }
        if(limit>0&&balance>=limit){
            p[@"enabled"]=@NO;p[@"reason"]=@"目标已达成";continue;
        }
        if(limit>0&&n>limit-balance)n=limit-balance;
        if(![eligible containsObject:key]){
            why=@"来源账户不可用";p[@"enabled"]=@NO;
        }else if(!knownAccount(key)||payableFunds(key)-N(spent[key])<n)why=@"可支配余额不足，本次已跳过";
        if(why.length)n=0;
        else{addCount(credited,uid,n);addCount(spent,key,n);}
        [events addObject:goalEvent(uid,key,n,due,p[@"id"],why)];
        p[@"last"]=due;p[@"reason"]=why;
        NSString *next=goalNextTime(due,N(p[@"cycle"]),N(piece(p[@"first"],8,2)));
        p[@"next"]=next;
        if(!next.length||[next compare:due]<=0)p[@"enabled"]=@NO;
        if(limit>0&&balance+n>=limit){p[@"enabled"]=@NO;p[@"reason"]=@"目标已达成";}
    }
    if(!processed)return 0;
    [events addObjectsFromArray:savingJournal()];
    if(!commit(@{@"savingJournal":sortedRows(events),@"savingPlans":plansAfterGoalProgress(plans,credited)}))return -1;
    return processed;
}
