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
static NSString *claimNotice;
static NSArray *personalClaims;
static NSString *matchPersonalClaims(BOOL imported){
    if(!personalClaims.count||Demo||ReadError)return nil;
    NSInteger unresolved=0;
    NSInteger added=applyClaimSeeds(personalClaims,&unresolved);
    if(added<0)return @"标记未保存，原始账单未改动。";
    // Avoid interrupting every launch for a missing or ambiguous row.
    NSUserDefaults *prefs=[NSUserDefaults standardUserDefaults];
    NSString *statusKey=@"RZUnmatchedExpenses";
    NSInteger last=[prefs integerForKey:statusKey];
    if(last!=unresolved)[prefs setInteger:unresolved forKey:statusKey];
    if(!added&&(!unresolved||(!imported&&last==unresolved)))return nil;
    if(unresolved)return F(@"本次新增 %ld 笔待报销，%ld 笔需核对。缺失的原单会在导入后再次匹配。",(long)added,(long)unresolved);
    return F(@"已为 %ld 笔已有支出标记待报销。搜索「待报销」即可查看。",(long)added);
}
// Allow a restore on first launch only if every preinstalled liability
// still matches the shipped seed. Never mistake a manual edit for a preset.
static NSArray *initialAccounts;
static BOOL uneditedPersonalSeed(NSDictionary *snapshot){
    NSDictionary *wallet=snapshot[@"wallet"],*debt=snapshot[@"debtBases"];
    if(!initialAccounts.count||wallet.count!=initialAccounts.count||debt.count!=wallet.count)return NO;
    for(NSDictionary *def in initialAccounts){
        NSString *key=text(def[@"name"]);
        NSDictionary *spec=wallet[key];
        if(!key.length||!spec||!debt[key]||N(debt[key])!=-N(def[@"cents"])||
           N(spec[@"type"])!=N(def[@"type"])||N(spec[@"paint"])!=N(def[@"type"])||
           !EQ(text(spec[@"issuer"]),text(def[@"issuer"])))return NO;
    }
    return YES;
}
static BOOL loadPersonalBalances(void){
    claimNotice=nil;personalClaims=nil;initialAccounts=nil;checkPersonalSeed=uneditedPersonalSeed;
    if(Demo||ReadError||(ActiveBookID&&!EQ(ActiveBookID,@"default")))return YES;
    NSURL *url=[[NSBundle mainBundle] URLForResource:@"RZPersonal" withExtension:@"json" subdirectory:nil];
    if(!url)return YES;
    NSData *bytes=[NSData dataWithContentsOfURL:url];
    NSDictionary *seed=bytes?[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0]:nil;
    if(![seed isKindOfClass:[NSDictionary class]])return NO;
    BOOL debtsOK=applyDebtSeeds(seed);
    if(debtsOK)initialAccounts=arrayOrEmpty(seed[@"accounts"]);
    personalClaims=arrayOrEmpty(seed[@"pendingExpenses"]);
    claimNotice=matchPersonalClaims(NO);
    return debtsOK;
}
