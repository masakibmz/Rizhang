#pragma once
// No migration pass. Older wallet entries have no participation flags,
// inferred start date, credit limit or recurring cycle settings.
static BOOL validWalletDay(id value){
    NSString *day=text(value);
    return day.length==10&&validLedgerStamp(F(@"%@ 00:00:00",day));
}
static BOOL walletNumber(id value,NSInteger minimum,NSInteger maximum){
    if(![value isKindOfClass:[NSNumber class]])return NO;
    double number=[value doubleValue];
    return number>=minimum&&number<=maximum&&number==(double)N(value);
}
static BOOL validWalletFields(NSDictionary *book){
    NSDictionary *purged=book[@"purgedAccounts"];
    if(purged&&![purged isKindOfClass:[NSDictionary class]])return NO;
    for(NSString *key in purged)if(!text(key).length||!text(purged[key]).length||
        ([book[@"removedAccounts"] isKindOfClass:[NSArray class]]&&[book[@"removedAccounts"] containsObject:key]))return NO;
    for(NSString *field in @[@"hiddenCards",@"worthExcluded"]){
        NSArray *names=book[field];if(!names)continue;
        if(![names isKindOfClass:[NSArray class]])return NO;
        NSMutableDictionary *seen=[NSMutableDictionary new];
        for(id name in names){
            if(!text(name).length||seen[name])return NO;
            seen[name]=@YES;
        }
    }
    NSDictionary *wallet=book[@"wallet"];
    if(wallet&&![wallet isKindOfClass:[NSDictionary class]])return NO;
    for(NSString *key in wallet){
        NSDictionary *info=wallet[key];
        if(![info isKindOfClass:[NSDictionary class]])return NO;
        if(info[@"worthSince"]&&!validWalletDay(info[@"worthSince"]))return NO;
        if(info[@"creditLimit"]&&!walletNumber(info[@"creditLimit"],0,999999999999LL))return NO;
        NSDictionary *rule=info[@"statement"];
        if(![rule isKindOfClass:[NSDictionary class]])continue;
        if(rule[@"automaticSince"]&&!validWalletDay(rule[@"automaticSince"]))return NO;
        if(rule[@"priorDayRows"]){
            if(!rule[@"automaticSince"]||![rule[@"priorDayRows"] isKindOfClass:[NSArray class]])return NO;
            for(id key in rule[@"priorDayRows"])if(!text(key).length)return NO;
        }
        if(!rule[@"automatic"])continue;
        if(!walletNumber(rule[@"automatic"],0,1))return NO;
        if(N(rule[@"automatic"])&&(!walletNumber(rule[@"day"],1,31)||!walletNumber(rule[@"dueDay"],1,31)||
           (rule[@"amount"]&&(!rule[@"automaticSince"]||!walletNumber(rule[@"amount"],0,999999999999LL)||
            (N(rule[@"amount"])>0&&!text(rule[@"id"]).length)))))return NO;
    }
    return YES;
}
