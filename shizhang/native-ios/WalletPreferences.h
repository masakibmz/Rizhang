#pragma once
// Presentation, aggregation and removal are independent. Hidden cards
// still work in the entry picker, due reminders and linked payments.
static BOOL walletHidden(NSString *key){
    return key.length&&[arrayOrEmpty(Book[@"hiddenCards"]) containsObject:key];
}
static BOOL excludedFromWorth(NSString *key){
    return key.length&&[arrayOrEmpty(Book[@"worthExcluded"]) containsObject:key];
}
static NSArray *visibleWalletAccounts(void){
    NSArray *all=accounts();
    if(!arrayOrEmpty(Book[@"hiddenCards"]).count)return all;
    NSMutableArray *visible=[NSMutableArray new];
    for(NSString *key in all)if(!walletHidden(key))[visible addObject:key];
    return [visible copy];
}
static NSString *defaultEntryAccount(void){
    NSString *key=text(Book[@"account"]);
    return key.length&&[accounts() containsObject:key]?key:nil;
}
static BOOL setDefaultEntryAccount(NSString *key){
    if(key.length&&![accounts() containsObject:key])return NO;
    if(EQ(text(Book[@"account"]),text(key)))return YES;
    // Changing the default is not a reorder. Freeze the current order even
    // on an older ledger where the last account used decided the first card.
    return commit(@{@"account":text(key),@"cardOrder":allAccountKeys()});
}
static BOOL setWalletFlag(NSString *key,NSString *field,BOOL enabled){
    if(![accounts() containsObject:key]||(!EQ(field,@"hiddenCards")&&!EQ(field,@"worthExcluded")))return NO;
    NSMutableArray *values=[arrayOrEmpty(Book[field]) mutableCopy];
    if(enabled==[values containsObject:key])return YES;
    if(enabled)[values addObject:key];else [values removeObject:key];
    return commit(@{field:[values copy]});
}
// A drag in the visible deck must not drop a hidden or removed account from
// its saved position. Only accept a permutation of the current live subset.
static BOOL setWalletOrder(NSArray *order,BOOL visibleOnly){
    NSArray *expected=visibleOnly?visibleWalletAccounts():accounts();
    if(!order||order.count!=expected.count)return NO;
    NSMutableDictionary *members=[NSMutableDictionary new];
    for(NSString *key in expected)members[key]=@1;
    for(NSString *key in order){
        if(!text(key).length||N(members[key])!=1)return NO;
        members[key]=@2;
    }
    NSMutableArray *merged=[NSMutableArray new];NSUInteger i=0;
    for(NSString *key in allAccountKeys())[merged addObject:members[key]?order[i++]:key];
    if(i!=order.count)return NO;
    return commit(@{@"cardOrder":[merged copy]});
}
static BOOL moveWalletAccount(NSString *key,NSInteger to){
    NSMutableArray *all=[accounts() mutableCopy];
    NSUInteger old=[all indexOfObject:key];
    if(old>=all.count||to<0||(NSUInteger)to>=all.count)return NO;
    if((NSUInteger)to==old)return YES;
    [all removeObjectAtIndex:old];[all insertObject:key atIndex:(NSUInteger)to];
    return setWalletOrder(all,NO);
}
