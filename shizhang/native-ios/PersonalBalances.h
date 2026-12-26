#pragma once
// An optional resource exists only in a local personal IPA. The standard
// build contains neither account details nor amounts. Apply each revision
// once, in one normal, checked ledger commit, without writing transactions.
static BOOL applyDebtSeeds(NSDictionary *seed){
    NSString *token=text(seed[@"version"]);
    if(!token.length||ReadError)return NO;
    NSMutableArray *used=[arrayOrEmpty(Book[@"debtSeedVersions"]) mutableCopy];
    if([used containsObject:token])return YES;
    NSMutableDictionary *wallet=[dictOrEmpty(Book[@"wallet"]) mutableCopy];
    NSMutableDictionary *bases=[dictOrEmpty(Book[@"debtBases"]) mutableCopy];
    NSArray *keys=allAccountKeys();
    NSMutableArray *assigned=[NSMutableArray new];
    BOOL complete=YES;
    for(NSDictionary *def in arrayOrEmpty(seed[@"accounts"])){
        if(![def isKindOfClass:[NSDictionary class]])return NO;
        NSString *name=text(def[@"name"]),*issuer=text(def[@"issuer"]);
        NSInteger kind=N(def[@"type"]),owed=N(def[@"cents"]);
        if(!name.length||!issuer.length||!creditType(kind)||![def[@"cents"] isKindOfClass:[NSNumber class]]||
           owed<0||owed>999999999999L)return NO;
        NSArray *aliases=[arrayOrEmpty(def[@"aliases"]) arrayByAddingObject:name];
        NSString *candidate=nil;long rank=0,matches=0;
        for(NSString *key in keys){
            NSString *label=accountDisplay(key),*brand=text(accountInfo(key)[@"issuer"]);
            BOOL exact=[aliases containsObject:key]||[aliases containsObject:label];
            long score=exact?3:0;
            if(!score&&creditType(accountKind(key))){
                if(EQ(standardLabel(brand),issuer)||[aliases containsObject:brand])score=2;
                for(NSString *alias in aliases)if(text(alias).length&&([key containsString:alias]||[label containsString:alias]))score=2;
                if(!score&&([key containsString:issuer]||[label containsString:issuer]))score=1;
            }
            if(score>rank){rank=score;candidate=key;matches=1;}
            else if(score&&score==rank)matches++;
        }
        if(matches>1||(candidate&&!creditType(accountKind(candidate)))){complete=NO;continue;}
        NSString *key=candidate?:name;
        if(accountRemoved(key)||[bases[key] isKindOfClass:[NSNumber class]])continue;
        if([assigned containsObject:key])return NO;
        [assigned addObject:key];
        NSMutableDictionary *info=[dictOrEmpty(wallet[key]) mutableCopy];
        if(!info.count){
            info[@"type"]=@(kind);info[@"paint"]=@(kind);info[@"issuer"]=issuer;
        }else if(!text(info[@"issuer"]).length)info[@"issuer"]=issuer;
        wallet[key]=info;
        bases[key]=@(-owed-netFor(key));
    }
    [used addObject:token];
    return commit(@{@"wallet":wallet,@"debtBases":bases,@"debtSeedVersions":used})&&complete;
}
static BOOL loadPersonalBalances(void){
    if(Demo||ReadError)return YES;
    NSURL *url=[[NSBundle mainBundle] URLForResource:@"RZPersonal" withExtension:@"json" subdirectory:nil];
    if(!url)return YES;
    NSData *bytes=[NSData dataWithContentsOfURL:url];
    NSDictionary *seed=bytes?[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0]:nil;
    return [seed isKindOfClass:[NSDictionary class]]&&applyDebtSeeds(seed);
}
