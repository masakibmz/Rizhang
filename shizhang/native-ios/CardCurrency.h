#pragma once

// displayCurrency remains a presentation preference on existing cards.
// The same ISO picker supplies transaction currencies to ExchangeRate.h.
static NSArray *cardCurrencies(void){
    static NSArray *codes;
    if(!codes){
        NSMutableArray *list=[@[@"CNY",@"USD",@"HKD",@"EUR",@"JPY",@"GBP",@"TWD",@"MOP",
            @"SGD",@"AUD",@"CAD",@"KRW",@"THB",@"MYR",@"CHF",@"NZD"] mutableCopy];
        NSArray *other=[[NSLocale commonISOCurrencyCodes] sortedArrayWithOptions:0 usingComparator:^NSComparisonResult(NSString *a,NSString *b){
            return [a compare:b];
        }];
        for(NSString *code in other)
            if(code.length==3&&!EQ(code,@"XXX")&&!EQ(code,@"XTS")&&![list containsObject:code])[list addObject:code];
        codes=[list copy];
    }
    return codes;
}
static NSString *cardCurrency(NSString *account){
    NSString *code=account.length?text(accountInfo(account)[@"displayCurrency"]):@"";
    return code.length==3&&[cardCurrencies() containsObject:code]?code:@"CNY";
}
static NSString *currencyName(NSString *code){
    static NSDictionary *common;
    if(!common)common=@{@"CNY":@"人民币",@"USD":@"美元",@"HKD":@"港币",@"EUR":@"欧元",@"JPY":@"日元",
        @"GBP":@"英镑",@"TWD":@"新台币",@"MOP":@"澳门元",@"SGD":@"新加坡元",@"AUD":@"澳元",
        @"CAD":@"加拿大元",@"KRW":@"韩元",@"THB":@"泰铢",@"MYR":@"马来西亚林吉特",@"CHF":@"瑞士法郎",@"NZD":@"新西兰元"};
    if(common[code])return common[code];
    static NSLocale *chinese;
    if(!chinese)chinese=[NSLocale localeWithLocaleIdentifier:@"zh_CN"];
#if defined(GNUSTEP)
    return [chinese displayNameForKey:NSLocaleCurrencyCode value:code]?:code;
#else
    return [chinese localizedStringForCurrencyCode:code]?:code;
#endif
}
static NSString *currencySearchText(NSString *code){
    static NSDictionary *aliases;
    if(!aliases)aliases=@{@"CNY":@"rmb 元 人民币",@"USD":@"美金",@"HKD":@"港元 香港",@"TWD":@"台币 台湾",
        @"MOP":@"澳门币 葡币",@"SGD":@"新币 新元",@"AUD":@"澳大利亚元 澳币",@"KRW":@"韩币",
        @"JPY":@"日币 日圆",@"CAD":@"加元 加币",@"MYR":@"马币",@"NZD":@"纽元 纽币"};
    return F(@"%@ %@ %@",code,currencyName(code),text(aliases[code])).lowercaseString;
}
static NSString *cardDigits(NSInteger n){
    return Hidden?@"••••":[money(n) stringByReplacingOccurrencesOfString:@"¥" withString:@""];
}
static NSString *cardBalance(NSString *key){
    if(!knownAccount(key))return fundText(key);
    NSInteger n=currentFunds(key);
    return n>0&&!Hidden&&creditType(accountKind(key))?F(@"溢缴 %@",cardDigits(n)):cardDigits(n);
}
static NSString *cardBalanceWithCode(NSString *key){
    return F(@"%@ %@",cardCurrency(key),cardBalance(key));
}
static NSString *cardIssuer(NSDictionary *spec,NSString *name){
    NSString *issuer=text(spec[@"issuer"]);
    if(!issuer.length)issuer=text(name);
    NSString *badge=standardLabel(issuer);
    long kind=N(spec[@"type"]);
    if(kind!=1&&kind!=2)return badge;
    if(RZLibrary[@"bankCards"][badge])return badge;
    for(NSString *full in RZLibrary[@"bankNames"])if([issuer containsString:full])return full;
    static NSDictionary *aliases;
    if(!aliases)aliases=@{@"招行":@"招商银行",@"建行":@"建设银行",@"中行":@"中国银行",@"工行":@"工商银行",
        @"交行":@"交通银行",@"农行":@"农业银行",@"邮储":@"邮储银行",@"光大":@"光大银行",@"民生":@"民生银行",
        @"浦发":@"浦发银行",@"平安":@"平安银行",@"兴业":@"兴业银行",@"中信":@"中信银行"};
    for(NSString *prefix in aliases)if([issuer hasPrefix:prefix])return aliases[prefix];
    return badge;
}
static NSDictionary *bankArtwork(NSDictionary *spec,NSString *name){
    NSInteger kind=N(spec[@"type"]);
    if(N(spec[@"manual"])||(kind!=1&&kind!=2))return nil;
    NSArray *designs=RZLibrary[@"bankCards"][cardIssuer(spec,name)];
    return designs.count==2?designs[kind==2]:nil;
}
