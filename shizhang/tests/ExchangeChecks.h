#pragma once
static int checkExchangeRates(void){
    NSString *time=@"2026-07-14 09:41:51";
    NSDictionary *q=fxParse(@"7.2450",time),*small=fxParse(@"0.00000001",time);
    TEST(validFXRate(q)&&N(q[@"rate"])==72450&&N(q[@"scale"])==10000&&EQ(fxText(q),@"7.2450"));
    TEST(!fxParse(@"-7",time)&&!fxParse(@"0",time)&&!fxParse(@"12,3",time)&&!fxParse(@"0.123456789",time));
    TEST(fxConvert(10,q)==72&&fxConvert(100,q)==725&&fxConvert(200,q)==1449);
    TEST(fxConvert(999999999999LL,small)==10000&&fxConvert(999999999999LL,q)==-1);
    TEST(fxConvert(999999999999LL,fxParse(@"1.00000000",time))==999999999999LL);
    TEST(fxConvert(99999999,fxParse(@"9999.99999999",time))==999999989999LL);
    TEST(EQ(fxText(fxProviderQuote(@"0.02491567599",time)),@"0.02491568"));
    TEST(EQ(fxText(fxProviderQuote(@"7.25967e-5",time)),@"0.0000726"));
    TEST(EQ(fxText(fxProviderQuote(@"1e+2",time)),@"100"));
    TEST(!fxProviderQuote(@"1e-24",time)&&!fxProviderQuote(@"-2e2",time));
    // Compare the portable split product with a wide-integer oracle.
    unsigned long long seed=1463;
    for(int i=0;i<5000;i++){
        seed=seed*6364136223846793005ULL+1;
        NSInteger raw=(NSInteger)(seed%1000000000000ULL);
        seed=seed*6364136223846793005ULL+1;
        NSInteger rate=(NSInteger)(seed%(i%3==0?999999999999ULL:100000000ULL))+1;
        NSInteger scale=i%2?100000000:10000;
        NSDictionary *test=@{@"rate":@(rate),@"scale":@(scale),@"updatedAt":time};
        __int128 wide=((__int128)raw*rate+scale/2)/scale;
        TEST(fxConvert(raw,test)==(wide>999999999999LL?-1:(NSInteger)wide));
    }
    NSDictionary *rates=@{@"USD":q};
    TEST(fxFallback(rates,@"USD",nil)==q&&!fxFallback(rates,@"EUR",nil));
    NSData *response=[@"{\"date\":\"2026-07-14\",\"base\":\"USD\",\"quote\":\"CNY\",\"rate\":7.12345}" dataUsingEncoding:4];
    NSDictionary *online=fxResponse(response,@"USD",time);
    TEST(N(online[@"rate"])==712345&&!fxResponse(response,@"GBP",time)&&fxFallback(rates,@"USD",online)==online);
    TEST(!fxResponse([@"null" dataUsingEncoding:4],@"USD",time));
    NSMutableDictionary *draft=newRow();draft[@"fee"]=@10;draft[@"coupon"]=@20;
    NSMutableDictionary *converted=fxPreparedRow(draft,200,@"USD",q);
    TEST(CENTS(converted)==1449&&N(converted[@"fee"])==72&&N(converted[@"coupon"])==145&&validFXRow(converted));
    TEST(N(draft[@"fee"])==10&&CENTS(draft)==0);
    NSMutableDictionary *edit=[converted mutableCopy];
    TEST(entryOriginalAmount(edit)==200&&N(edit[@"fee"])==10);
    TEST([fxPreparedRow(edit,200,@"USD",q) isEqual:converted]&&[fxPreparedRow(edit,200,@"CNY",nil) objectForKey:@"currency"]==nil);
    NSMutableDictionary *legacy=[blankBook() mutableCopy];
    [legacy removeObjectForKey:@"baseCurrency"];[legacy removeObjectForKey:@"fxRates"];
    TEST(validBook(legacy));legacy[@"rows"]=@[converted];legacy[@"fxRates"]=rates;
    TEST(validBook(legacy)&&sum(legacy[@"rows"],nil).out==1449&&balanceChange(converted,@"")==-1449);
    converted[@"amount"]=@1450;TEST(!validBook(legacy));converted[@"amount"]=@1449;
    legacy[@"fxRates"]=@{@"USD":@{@"rate":@1,@"scale":@0}};TEST(!validBook(legacy));
    legacy[@"fxRates"]=rates;
    NSArray *head=@[@"ID",@"时间",@"类型",@"金额",@"手续费",@"优惠券",@"币种",@"汇率"];
    NSArray *line=@[@"fx-demo",time,@"支出",@"2.00",@"0.10",@"0.20",@"usd",@""];
    NSArray *matrix=@[head,line];
    NSDictionary *missing=previewForBook(matrix,blankBook());
    TEST(!canSync(missing)&&[missing[@"missingFX"] containsObject:@"USD"]);
    NSDictionary *plan=previewForBook(matrix,legacy),*r=[plan[@"rows"] firstObject];
    TEST(canSync(plan)&&CENTS(r)==1449&&N(r[@"originalAmount"])==200&&EQ(r[@"source"][@"币种"],@"usd"));
    legacy[@"rows"]=@[r];legacy[@"fxRates"]=@{@"USD":online};
    NSDictionary *again=previewForBook(matrix,legacy);
    TEST(canSync(again)&&N(again[@"repeat"])==1&&![again[@"updates"] count]);
    NSArray *explicit=@[head,@[@"new",time,@"收入",@"100",@"",@"",@"日元",@"0.0473"]];
    plan=previewForBook(explicit,blankBook());
    TEST(canSync(plan)&&CENTS(plan[@"rows"][0])==473&&sum(plan[@"rows"],nil).in==473);
    TEST(!canSync(previewForBook((@[head,@[@"bad",time,@"支出",@"9",@"",@"",@"USD",@"-2"]]),legacy)));
    TEST(validPortableBackup([NSJSONSerialization JSONObjectWithData:portableBackup(legacy) options:0 error:0]));
    puts("FX PASS: CNY compatibility, decimal tokens, half-up rounding, overflow, cache fallback, editor, import locks and backup");
    return 0;
}
