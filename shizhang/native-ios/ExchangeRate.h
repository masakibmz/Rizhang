#pragma once
// Prices are CNY per unit of foreign currency. Amounts on both sides use
// hundredths, even for JPY. No binary floating point is used for conversion.
static BOOL fxCode(NSString *code){
    if(text(code).length!=3||EQ(code,@"XXX")||EQ(code,@"XTS"))return NO;
    for(int i=0;i<3;i++){
        unichar c=[code characterAtIndex:i];if(c<'A'||c>'Z')return NO;
    }
    return YES;
}
static NSString *fxCurrency(NSString *value){
    NSString *s=[text(value) uppercaseString];
    if(!s.length||[@[@"人民币",@"RMB",@"¥",@"￥",@"元"] containsObject:s])return @"CNY";
    if(fxCode(s))return s;
    return (@{@"美元":@"USD",@"美金":@"USD",@"港币":@"HKD",@"港元":@"HKD",@"欧元":@"EUR",
        @"日元":@"JPY",@"英镑":@"GBP",@"新台币":@"TWD",@"韩元":@"KRW",@"澳元":@"AUD",@"新加坡元":@"SGD"})[s];
}
static BOOL fxInteger(id value){
    if(![value isKindOfClass:[NSNumber class]])return NO;
    char type=[value objCType][0];
    return type!='B'&&type!='c'&&type!='C'&&[value doubleValue]>=0&&[value doubleValue]<=999999999999.&&
           [value doubleValue]==(double)N(value);
}
static BOOL validFXRate(NSDictionary *quote){
    if(![quote isKindOfClass:[NSDictionary class]]||!fxInteger(quote[@"rate"])||!fxInteger(quote[@"scale"])||
       !N(quote[@"rate"])||!validLedgerStamp(quote[@"updatedAt"]))return NO;
    NSInteger scale=N(quote[@"scale"]);
    if(scale<1||scale>100000000)return NO;
    while(scale>1&&scale%10==0)scale/=10;
    return scale==1;
}
static NSDictionary *fxParse(NSString *value,NSString *when){
    NSString *s=[text(value) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if(!s.length||s.length>28||!validLedgerStamp(when))return nil;
    NSInteger mantissa=0,scale=1;
    BOOL dot=NO;
    for(NSUInteger i=0;i<s.length;i++){
        unichar c=[s characterAtIndex:i];
        if(!dot&&c=='.'){dot=YES;continue;}
        if(c<'0'||c>'9'||mantissa>99999999999LL||(dot&&scale>=100000000))return nil;
        mantissa=mantissa*10+c-'0';if(dot)scale*=10;
    }
    if(!mantissa)return nil;
    return @{@"rate":@(mantissa),@"scale":@(scale),@"updatedAt":when};
}
static NSString *fxText(NSDictionary *quote){
    if(!validFXRate(quote))return @"";
    NSInteger rate=N(quote[@"rate"]),scale=N(quote[@"scale"]);
    if(scale==1)return F(@"%ld",(long)rate);
    NSString *fraction=F(@"%ld",(long)(scale+rate%scale));
    return F(@"%ld.%@",(long)(rate/scale),[fraction substringFromIndex:1]);
}
static NSInteger fxConvert(NSInteger cents,NSDictionary *quote){
    if(!validFXRate(quote)||cents<0||cents>999999999999LL)return -1;
    long long rate=N(quote[@"rate"]),scale=N(quote[@"scale"]),limit=999999999999LL;
    long long units=cents/scale,tail=cents%scale;
    if(units>limit/rate)return -1;
    // Split both operands so the remainder product is always below 10^16.
    long long result=units*rate+tail*(rate/scale)+(tail*(rate%scale)+scale/2)/scale;
    return result<=limit?(NSInteger)result:-1;
}
static NSDictionary *fxFallback(NSDictionary *rates,NSString *code,NSDictionary *response){
    if(validFXRate(response))return response;
    return validFXRate(rates[code])?rates[code]:nil;
}
static BOOL validFXBook(NSDictionary *book){
    if(book[@"baseCurrency"]&&!EQ(text(book[@"baseCurrency"]),@"CNY"))return NO;
    NSDictionary *cache=book[@"fxRates"];
    if(cache&&![cache isKindOfClass:[NSDictionary class]])return NO;
    for(NSString *code in cache)if(!fxCode(code)||EQ(code,@"CNY")||!validFXRate(cache[code]))return NO;
    return YES;
}
static BOOL validFXRow(NSDictionary *r){
    if(!r[@"currency"]||EQ(text(r[@"currency"]),@"CNY"))
        return !r[@"originalAmount"]&&!r[@"fxRate"]&&!r[@"originalFee"]&&!r[@"originalCoupon"];
    if(!fxCode(r[@"currency"])||!validFXRate(r[@"fxRate"])||!fxInteger(r[@"originalAmount"]))return NO;
    for(NSString *key in @[@"amount",@"fee",@"coupon"]){
        NSString *original=EQ(key,@"amount")?@"originalAmount":EQ(key,@"fee")?@"originalFee":@"originalCoupon";
        if(!r[original]&&!N(r[key]))continue;
        if(!fxInteger(r[original])||!fxInteger(r[key])||fxConvert(N(r[original]),r[@"fxRate"])!=N(r[key]))return NO;
    }
    return YES;
}
// Use a copy so an unsuccessful save cannot convert the same draft twice.
static NSMutableDictionary *fxPreparedRow(NSDictionary *draft,NSInteger original,NSString *code,NSDictionary *quote){
    if(original<0||original>999999999999LL||!fxCode(code))return nil;
    NSMutableDictionary *row=[draft mutableCopy];row[@"amount"]=@(original);
    for(NSString *field in @[@"currency",@"fxRate",@"originalAmount",@"originalFee",@"originalCoupon"])[row removeObjectForKey:field];
    if(EQ(code,@"CNY"))return row;
    if(!validFXRate(quote))return nil;
    row[@"currency"]=code;row[@"fxRate"]=quote;
    for(NSString *key in @[@"amount",@"fee",@"coupon"]){
        NSInteger raw=N(row[key]),converted=fxConvert(raw,quote);
        if(converted<0||(EQ(key,@"amount")&&raw>0&&!converted))return nil;
        if(raw||EQ(key,@"amount"))row[EQ(key,@"amount")?@"originalAmount":EQ(key,@"fee")?@"originalFee":@"originalCoupon"]=@(raw);
        row[key]=@(converted);
    }
    return row;
}
// Some sources publish more than eight decimal places or use an
// exponent. Round the text token once, never via a binary double.
static NSDictionary *fxProviderQuote(NSString *token,NSString *now){
    NSString *s=[token stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if(!s.length||s.length>48||!validLedgerStamp(now))return nil;
    NSDictionary *ordinary=fxParse(s,now);
    if(ordinary)return ordinary;
    NSArray *power=[s.lowercaseString componentsSeparatedByString:@"e"];
    if(power.count>2)return nil;
    NSInteger exponent=0;
    if(power.count==2){
        NSString *raw=power[1];BOOL negative=[raw hasPrefix:@"-"];
        if(negative||[raw hasPrefix:@"+"])raw=[raw substringFromIndex:1];
        if(!raw.length||raw.length>2)return nil;
        for(NSUInteger i=0;i<raw.length;i++){
            unichar c=[raw characterAtIndex:i];if(c<'0'||c>'9')return nil;
            exponent=exponent*10+c-'0';
        }
        if(negative)exponent=-exponent;
    }
    NSArray *parts=[power[0] componentsSeparatedByString:@"."];
    if(parts.count>2||![parts[0] length])return nil;
    NSString *digits=[parts componentsJoinedByString:@""];
    for(NSUInteger i=0;i<digits.length;i++){
        unichar c=[digits characterAtIndex:i];if(c<'0'||c>'9')return nil;
    }
    NSInteger decimalPosition=(NSInteger)[parts[0] length]+exponent;
    if(decimalPosition< -8||decimalPosition>12)return nil;
    NSInteger places=(NSInteger)digits.length-decimalPosition;
    if(places<0)places=0;
    if(places>8)places=8;
    NSInteger count=decimalPosition+places;
    long long rate=0,scale=1;
    for(NSInteger i=0;i<count;i++){
        if(rate>99999999999LL)return nil;
        rate=rate*10+(i<digits.length?[digits characterAtIndex:i]-'0':0);
    }
    if(count<digits.length&&[digits characterAtIndex:count]>='5')rate++;
    for(NSInteger i=0;i<places;i++)scale*=10;
    while(scale>1&&rate%10==0){rate/=10;scale/=10;}
    if(!rate||rate>999999999999LL)return nil;
    return @{@"rate":@((NSInteger)rate),@"scale":@((NSInteger)scale),@"updatedAt":now};
}
static NSDictionary *fxResponse(NSData *data,NSString *code,NSString *now){
    if(!data.length||data.length>4096)return nil;
    NSDictionary *json=[NSJSONSerialization JSONObjectWithData:data options:0 error:0];
    if(![json isKindOfClass:[NSDictionary class]]||!EQ(text(json[@"base"]),code)||!EQ(text(json[@"quote"]),@"CNY")||
       ![json[@"rate"] isKindOfClass:[NSNumber class]]||!validLedgerStamp(F(@"%@ 00:00:00",text(json[@"date"]))))return nil;
    // Read the actual JSON token so the provider's decimal digits survive.
    NSString *body=[[NSString alloc]initWithData:data encoding:4];
    NSArray *parts=[body componentsSeparatedByString:@"\"rate\""];
    if(parts.count!=2)return nil;
    NSString *rest=[parts[1] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if(![rest hasPrefix:@":"])return nil;
    NSString *token=[[[[rest substringFromIndex:1] componentsSeparatedByString:@","] firstObject] componentsSeparatedByString:@"}"][0];
    NSDictionary *quote=fxProviderQuote(token,now);
    if(!quote)return nil;
    NSMutableDictionary *result=[quote mutableCopy];result[@"date"]=json[@"date"];
    return [result copy];
}
