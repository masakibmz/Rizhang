#pragma once
// Local annotations are keyed by stable transaction ID. No import fields,
// balances, statistics or external CSV content change when a mark changes.
static BOOL pendingIn(NSDictionary *r,NSDictionary *snapshot){
    if(!snapshot||!EQ(r[@"type"],@"支出")||!text(r[@"id"]).length)return NO;
    NSDictionary *marks=dictOrEmpty(snapshot);
    return [marks[r[@"id"]] boolValue]||(text(r[@"localID"]).length&&[marks[r[@"localID"]] boolValue]);
}
static BOOL pendingReimbursement(NSDictionary *r){return pendingIn(r,Book[@"pendingExpenses"]);}
static BOOL setReimbursement(NSDictionary *r,BOOL pending){
    NSString *key=text(r[@"id"]);
    if(!EQ(r[@"type"],@"支出")||!key.length||!catalog()[@"byId"][key])return NO;
    NSMutableDictionary *marks=[dictOrEmpty(Book[@"pendingExpenses"]) mutableCopy];
    if(text(r[@"localID"]).length)[marks removeObjectForKey:r[@"localID"]];
    if(pending)marks[key]=@YES;else [marks removeObjectForKey:key];
    return commit(@{@"pendingExpenses":marks});
}
static BOOL matchesClaim(NSDictionary *r,NSDictionary *query){
    if(!EQ(r[@"type"],@"支出")||CENTS(r)!=N(query[@"cents"])||
       !EQ(prefix(r[@"date"],16),query[@"minute"])||!EQ(r[@"category"],query[@"category"]))return NO;
    NSString *key=text(r[@"from"]),*account=text(query[@"account"]);
    if(!key.length||!account.length)return NO;
    return EQ(standardLabel(key),standardLabel(account))||EQ(standardLabel(accountDisplay(key)),standardLabel(account));
}
static NSInteger applyClaimSeeds(NSArray *queries,NSInteger *unresolved){
    *unresolved=0;
    if(!queries.count)return 0;
    if(ReadError)return -1;
    NSMutableArray *used=[arrayOrEmpty(Book[@"claimSeedKeys"]) mutableCopy];
    NSMutableDictionary *marks=[dictOrEmpty(Book[@"pendingExpenses"]) mutableCopy];
    NSInteger added=0;NSUInteger previous=used.count;
    for(NSDictionary *q in queries){
        if(![q isKindOfClass:[NSDictionary class]]){(*unresolved)++;continue;}
        NSString *token=text(q[@"key"]);
        if(!token.length||text(q[@"minute"]).length!=16||N(q[@"cents"])<=0){(*unresolved)++;continue;}
        if([used containsObject:token])continue;
        NSDictionary *match=nil;BOOL ambiguous=NO;
        for(NSDictionary *r in ROWS)if(matchesClaim(r,q)){
            if(match){ambiguous=YES;break;}
            match=r;
        }
        if(!match||ambiguous){(*unresolved)++;continue;}
        NSString *paid=text(match[@"extra"][@"已报销"]),*uid=match[@"id"];
        BOOL settled=NO;
        for(NSDictionary *r in ROWS)if(EQ(r[@"ref"],uid)&&(EQ(r[@"type"],@"报销")||EQ(r[@"type"],@"退款"))){
            settled=YES;break;
        }
        if(settled||([paid length]&&![@[@"否",@"0",@"0.00",@"未报销"] containsObject:paid])||
           [text(match[@"tags"]) containsString:@"已报销"]){
            (*unresolved)++;continue;
        }
        if(!pendingReimbursement(match)&&![marks[uid] boolValue]){marks[uid]=@YES;added++;}
        [used addObject:token];
    }
    if(used.count!=previous&&!commit(@{@"pendingExpenses":marks,@"claimSeedKeys":used}))return -1;
    return added;
}
