#pragma once
static int checkEntryFunding(void){
    TEST(Demo);Book=blankBook();Hidden=NO;
    NSString *a=@"日常卡",*b=@"零钱",*legacy=@"定存",*why=nil,*date=@"2025-02-01 12:00:00";
    TEST(configureAccount(a,@{@"type":@1},@"1000")&&configureAccount(b,@{@"type":@0},@"200"));
    TEST(configureAccount(legacy,@{@"type":@5},@"0"));
    TEST(saveGoalItem(@"savingGoals",@{@"id":@"g",@"name":@"旅行",@"target":@96100},NO));
    TEST(saveGoalItem(@"savingGoals",@{@"id":@"h",@"name":@"备用",@"target":@0},NO));
    NSDictionary *empty=Book;
    TEST(saveToGoal(@"g",@{a:@96100},NO,date,&why));
    NSMutableDictionary *cost=newRow();
    [cost addEntriesFromDictionary:@{@"from":a,@"note":@"A\n午餐", @"category":@"餐饮",@"sub":@"简餐",
                                     @"flag":@"不计预算",@"tags":@"外卖",@"amount":@8600}];
    NSDictionary *base=Book,*draft=[cost copy],*err=shortfall(nil,cost);
    NSArray *sources=err[@"sources"];
    TEST(sources.count==1&&EQ(sources[0][@"goal"],@"g")&&N(sources[0][@"amount"])==96100);
    TEST(N(err[@"actual"])==100000&&N(err[@"held"])==96100&&N(err[@"payable"])==3900&&N(err[@"deficit"])==4700);
    TEST(EQ(releaseTitle(err,Hidden),@"从「旅行」取回 ¥47.00 并记账"));
    for(NSString *part in @[@"¥1,000.00",@"¥961.00",@"¥39.00",@"¥47.00"])TEST([shortfallMessage(err,Hidden) containsString:part]);
    Hidden=YES;
    TEST(EQ(shortfallMessage(err,Hidden),@"实际余额 ¥ ••••，已存留存 ¥ ••••\n当前可支配 ¥ ••••，本次还差 ¥ ••••"));
    TEST(EQ(releaseTitle(err,Hidden),@"从「旅行」取回差额并记账")&&EQ(moneyWithPrivacy(4700,NO),@"¥47.00")&&Hidden);
    Hidden=NO;
    TEST(Book==base&&[cost isEqual:draft]&&!saveFundedEntry(base,cost,@[],nil)&&Book==base);
    NSDictionary *choice=@{a:sources};
    TEST(!saveFundedEntry(empty,cost,@[],choice)&&Book==base);
    const unsigned char bytes[]={255,216,255,217};
    NSData *photo=[NSData dataWithBytes:bytes length:sizeof(bytes)];
    NSUInteger fileCount=demoCardFiles.count;
    TEST(!saveFundedEntry(base,cost,(@[photo,[NSData data]]),choice)&&Book==base&&demoCardFiles.count==fileCount);
    TEST(saveFundedEntry(base,cost,@[photo],choice)&&validBook(Book));
    NSDictionary *saved=Book,*posted=catalog()[@"byId"][cost[@"id"]];
    TEST(N(Book[@"revision"])==N(base[@"revision"])+1&&ROWS.count==1&&savingJournal().count==2);
    TEST(actualFunds(a)==91400&&!payableFunds(a)&&goalPair(@"g",a)==91400&&[cost isEqual:draft]);
    TEST([readCardImage(posted[@"receiptPhotos"][0]) isEqual:photo]);
    for(NSString *key in @[@"amount",@"type",@"category",@"sub",@"from",@"note",@"tags",@"flag"])TEST([posted[key] isEqual:cost[key]]);
    TEST(undoSavedEntry(base,saved)&&!ROWS.count&&payableFunds(a)==3900&&actualFunds(a)==100000);
    TEST([savingJournal() isEqual:base[@"savingJournal"]]&&!undoSavedEntry(base,saved));
    discardNewPhoto(posted[@"receiptPhotos"][0]);
    cost[@"amount"]=@100001;err=shortfall(nil,cost);
    TEST(err[@"actual"]&&!err[@"deficit"]&&!err[@"sources"]&&[shortfallMessage(err,Hidden) containsString:@"实际余额"]);
    TEST(!saveFundedEntry(Book,cost,@[],choice));
    cost[@"amount"]=@3900;TEST(!shortfall(nil,cost));
    cost[@"amount"]=@3901;TEST(N(shortfall(nil,cost)[@"deficit"])==1);
    cost[@"from"]=@"未设置";TEST(!shortfall(nil,cost)[@"actual"]);cost[@"from"]=a;
    // The draft uses the same account as the original expense. Only the
    // increase needs to be covered, even when the original was imported.
    cost[@"amount"]=@2500;TEST(saveRow(cost,NO));base=Book;
    NSMutableDictionary *edit=[cost mutableCopy];edit[@"amount"]=@8600;
    err=shortfall(cost,edit);TEST(N(err[@"need"])==6100&&N(err[@"deficit"])==4700);
    TEST(saveFundedEntry(base,edit,@[],@{a:err[@"sources"]})&&ROWS.count==1&&!payableFunds(a));
    TEST(undoSavedEntry(base,Book)&&[ROWS isEqual:base[@"rows"]]&&goalSaved(@"g")==96100);

    Book=empty;cost[@"amount"]=@8601;
    TEST(saveToGoal(@"g",(@{a:@1000,b:@8000}),NO,date,&why)&&saveToGoal(@"h",@{a:@3000},NO,date,&why));
    TEST(depositSavings(legacy,@{a:@92100},NO,NO,date,&why));base=Book;
    TEST(([allSavingsParts(@[a,b],@"g",nil) isEqual:@{a:@1000,b:@8000}]));
    TEST(([allSavingsParts(@[a,b],nil,legacy) isEqual:@{a:@92100}]));
    err=shortfall(nil,cost);sources=err[@"sources"];
    TEST(sources.count==3&&N(err[@"deficit"])==4701&&EQ(sources[2][@"target"],legacy));
    TEST(EQ(releaseTitle(err,Hidden),@"从存钱取回 ¥47.01 并记账"));
    TEST(!saveFundedEntry(base,cost,@[],@{a:@[sources[0]]})&&Book==base);
    TEST(!saveFundedEntry(base,cost,@[],(@{a:@[sources[1],sources[1]]}))&&Book==base);
    TEST(saveFundedEntry(base,cost,@[],@{a:@[sources[2]]})&&ROWS.count==3);
    TEST(goalPair(@"g",a)==1000&&goalPair(@"h",a)==3000&&savedPair(a,legacy)==87399);
    TEST(!payableFunds(a)&&actualFunds(a)==91399&&!actualFunds(legacy)&&sum(ROWS,nil).out==8601);
    TEST(undoSavedEntry(base,Book)&&savedPair(a,legacy)==92100&&payableFunds(a)==3900);
    base=Book;
    cost[@"amount"]=@6400;
    TEST(saveFundedEntry(base,cost,@[],@{a:@[sources[1]]})&&goalPair(@"h",a)==500&&goalPair(@"g",a)==1000);
    TEST(undoSavedEntry(base,Book)&&goalPair(@"h",a)==3000);
    cost[@"amount"]=@8601;base=Book;
    TEST(saveFundedEntry(base,cost,@[],@{a:sources})&&validBook(Book));
    TEST(N(Book[@"revision"])==N(base[@"revision"])+1&&ROWS.count==3&&!payableFunds(a));
    TEST(!goalPair(@"g",a)&&!goalPair(@"h",a)&&goalPair(@"g",b)==8000&&savedPair(a,legacy)==91399);
    TEST(actualFunds(a)==91399&&actualFunds(b)==20000&&payableFunds(b)==12000&&sum(ROWS,nil).out==8601);
    TEST(undoSavedEntry(base,Book)&&[ROWS isEqual:base[@"rows"]]&&[savingJournal() isEqual:base[@"savingJournal"]]);
    TEST(payableFunds(a)==3900&&actualFunds(a)==100000&&savedAt(a)==96100&&validBook(Book));
    // Auto-allocation stops partway through the second goal without
    // touching the legacy deposit. No additional transfer is generated.
    base=Book;cost[@"amount"]=@6400;
    TEST(saveFundedEntry(base,cost,@[],@{a:sources})&&ROWS.count==2);
    TEST(!goalPair(@"g",a)&&goalPair(@"h",a)==1500&&savedPair(a,legacy)==92100);
    TEST(undoSavedEntry(base,Book)&&[ROWS isEqual:base[@"rows"]]);
    // Converting an income in B to an expense in A can affect both cards.
    // Stopping after the first prompt must leave both balances untouched.
    Book=empty;
    NSMutableDictionary *income=newRow();income[@"type"]=@"收入";income[@"from"]=b;income[@"amount"]=@5000;
    TEST(saveRow(income,NO)&&saveToGoal(@"g",(@{a:@96100,b:@22000}),NO,date,&why));
    base=Book;cost[@"id"]=income[@"id"];cost[@"amount"]=@8600;
    NSArray *issues=entryShortfalls(income,cost);
    TEST(issues.count==2&&N(issues[0][@"deficit"])==4700&&N(issues[1][@"deficit"])==2000);
    TEST(!saveFundedEntry(base,cost,@[],@{a:issues[0][@"sources"]})&&base==Book);
    TEST(saveFundedEntry(base,cost,@[],(@{a:issues[0][@"sources"],b:issues[1][@"sources"]})));
    TEST(ROWS.count==1&&!payableFunds(a)&&!payableFunds(b)&&actualFunds(a)==91400&&actualFunds(b)==20000);
    TEST(undoSavedEntry(base,Book)&&[ROWS isEqual:base[@"rows"]]&&[savingJournal() isEqual:base[@"savingJournal"]]);
    puts("Entry funding PASS: exact cents, actual vs held, masked alerts, cancel, stale and failed photos, single and mixed releases, edits and joint undo");
    return 0;
}
static int checkDueFunding(void){
    TEST(Demo);Book=blankBook();Hidden=NO;
    NSString *card=@"到期卡",*bank=@"还款账户",*deposit=@"旧存款",*day=@"2026-12-19",*now=@"2026-12-19 10:00:00";
    NSDictionary *bill=@{@"due":day,@"amount":@8600,@"id":@"test-cycle",@"since":@"2026-12-02"};
    TEST(configureAccount(card,(@{@"type":@2,@"statement":bill}),@"86"));
    TEST(configureAccount(bank,@{@"type":@1},@"1000")&&configureAccount(deposit,@{@"type":@5},@"0"));
    TEST(saveGoalItem(@"savingGoals",@{@"id":@"reserve",@"name":@"旅行",@"target":@0},NO));
    NSString *why=nil,*posted=nil;
    TEST(saveToGoal(@"reserve",@{bank:@96100},NO,now,&why));
    NSDictionary *before=Book,*preview=nil;
    TEST(!prepareDuePayment(before,day,card,bank,8600,now,&preview));
    NSDictionary *issue=entryShortfalls(nil,preview).firstObject;
    NSArray *options=issue[@"sources"];
    TEST(options.count==1&&N(issue[@"deficit"])==4700&&EQ(preview[@"statementID"],bill[@"id"]));
    TEST(postDuePayment(before,day,card,bank,8600,now,&posted)&&!posted&&Book==before);
    TEST(postDuePaymentWithSources(before,day,card,bank,8601,now,options,&posted)&&!posted&&Book==before);
    TEST(postDuePaymentWithSources(before,day,card,bank,8600,@"2026-12-20 00:00:01",options,&posted)&&Book==before);
    TEST(!postDuePaymentWithSources(before,day,card,bank,8600,now,options,&posted));
    TEST(ROWS.count==1&&EQ(ROWS[0][@"id"],posted)&&EQ(ROWS[0][@"statementID"],bill[@"id"]));
    TEST(N(Book[@"revision"])==N(before[@"revision"])+1&&goalPair(@"reserve",bank)==91400);
    TEST(actualFunds(bank)==91400&&!payableFunds(bank)&&!currentFunds(card)&&!creditDueOn(card,day));
    TEST(!sum(ROWS,nil).out&&!sum(ROWS,nil).in&&!budgetSpent(ROWS));
    NSDictionary *saved=Book;
    TEST(postDuePaymentWithSources(before,day,card,bank,8600,now,options,&posted)&&!posted&&Book==saved);
    TEST(undoSavedEntry(before,saved)&&!cardPayments(card).count&&outstandingCredit(card,bill)==8600);
    TEST(creditDueOn(card,day)&&currentFunds(card)==-8600&&payableFunds(bank)==3900&&goalSaved(@"reserve")==96100);
    // Mixed release, partial payment, duplicate confirmation, then joint undo.
    TEST(saveToGoal(@"reserve",@{bank:@95100},YES,now,&why)&&depositSavings(deposit,@{bank:@95100},NO,NO,now,&why));
    before=Book;
    TEST(!prepareDuePayment(before,day,card,bank,7000,now,&preview));
    options=shortfall(nil,preview)[@"sources"];
    TEST(options.count==2&&[options isEqual:releaseSources(bank,nil,nil)]);
    TEST(postDuePaymentWithSources(before,day,card,bank,7000,now,@[options[0]],&posted)&&Book==before);
    TEST(!postDuePaymentWithSources(before,day,card,bank,7000,now,options,&posted));
    TEST(outstandingCredit(card,bill)==1600&&!goalSaved(@"reserve")&&savedPair(bank,deposit)==93000);
    TEST(actualFunds(bank)==93000&&!actualFunds(deposit)&&!payableFunds(bank)&&cardPayments(card).count==1);
    TEST(undoSavedEntry(before,Book)&&[ROWS isEqual:before[@"rows"]]&&[savingJournal() isEqual:before[@"savingJournal"]]);
    TEST(saveToGoal(@"reserve",@{bank:@100},YES,now,&why));
    saved=Book;
    TEST(postDuePaymentWithSources(before,day,card,bank,7000,now,options,&posted)&&Book==saved);
    TEST(configureAccount(@"小额",@{@"type":@1},@"5")&&prepareDuePayment(Book,day,card,@"小额",8600,now,&preview)&&!preview);
    puts("Due funding PASS: protected balance, exact and partial repayments, statement link, stale/duplicate/date checks, mixed sources and one undo");
    return 0;
}
static int checkRepeatAndList(void){
    Book=blankBook();
    NSMutableDictionary *seed=newRow();
    [seed addEntriesFromDictionary:@{@"date":@"2024-05-02 10:00:00",@"type":@"退款",@"ref":@"old-parent",
        @"origin":@"qianji",@"category":@"AI 订阅",@"sub":@"Apple One",@"tags":@"年付",@"flag":@"不计预算",
        @"from":@"现金",@"note":@"English\n中文",@"fee":@1,@"coupon":@2,@"image":@"old",
        @"receiptPhotos":@[@"photo"],@"localID":@"imported",@"sent":@"old",@"statementID":@"old"}];
    NSDictionary *original=fxPreparedRow(seed,1234,@"USD",fxParse(@"7.20",seed[@"date"]));
    NSMutableDictionary *copy=repeatEntryDraft(original);
    TEST(!copy[@"fxRate"]&&!EQ(copy[@"id"],original[@"id"])&&!EQ(copy[@"date"],original[@"date"]));
    TEST(EQ(copy[@"origin"],@"local")&&!text(copy[@"ref"]).length&&!text(copy[@"image"]).length);
    TEST(!copy[@"receiptPhotos"]&&!copy[@"localID"]&&!copy[@"sent"]&&!copy[@"statementID"]);
    for(NSString *field in @[@"type",@"amount",@"originalAmount",@"currency",@"from",@"category",@"sub",@"note",@"tags",@"flag"])
        TEST([copy[field] isEqual:original[field]]);
    TEST(entryOriginalAmount(copy)==1234&&N(copy[@"fee"])==1&&N(copy[@"coupon"])==2);
    NSDictionary *latest=fxParse(@"7.10",copy[@"date"]),*cached=fxParse(@"7.00",copy[@"date"]);
    NSDictionary *rates=@{@"USD":cached};
    NSDictionary *online=fxPreparedRow(copy,1234,@"USD",fxFallback(rates,@"USD",latest));
    NSDictionary *offline=fxPreparedRow(copy,1234,@"USD",fxFallback(rates,@"USD",nil));
    TEST(validFXRow(online)&&validFXRow(offline)&&CENTS(online)==8761&&CENTS(offline)==8638);
    TEST(!fxPreparedRow(copy,1234,@"USD",nil)&&CENTS(original)==8885&&!copy[@"fxRate"]);
    NSMutableDictionary *r=newRow();r[@"amount"]=@550;r[@"date"]=@"2024-05-01 10:00:00";r[@"note"]=@"午饭";
    TEST(saveRow(r,NO));NSDictionary *before=Book;
    RZSearchIndex *old=[[RZSearchIndex alloc]initWithRows:ROWS book:Book];
    TEST(categoryListRows(ROWS,@"餐饮",@"",NO,nil).count==1&&categoryListRows(ROWS,@"餐饮",nil,NO,@"2024-05").count==1);
    r[@"category"]=@"其他";r[@"note"]=@"晚饭";TEST(saveRow(r,NO)&&![old matches:Book]);
    TEST(!categoryListRows(ROWS,@"餐饮",nil,NO,nil).count&&!categoryListRows(ROWS,@"其他",nil,NO,@"2024-06").count);
    TEST(categoryListRows(ROWS,@"其他",nil,NO,@"2024").count==1);
    RZSearchIndex *current=[[RZSearchIndex alloc]initWithRows:ROWS book:Book];
    RZSearchSummary summary;
    TEST(![current results:@"午饭" summary:&summary].count&&[current results:@"晚饭" summary:&summary].count==1);
    TEST(undoSavedEntry(before,Book)&&[old matches:Book]);
    before=Book;TEST(saveRow(ROWS[0],YES)&&![old matches:Book]&&!categoryListRows(ROWS,@"餐饮",nil,NO,nil).count);
    TEST(undoSavedEntry(before,Book)&&categoryListRows(ROWS,@"餐饮",nil,NO,nil).count==1);
    NSMutableDictionary *repeat=repeatEntryDraft(ROWS[0]);
    repeat[@"date"]=@"2024-05-03 14:30:00";before=Book;
    BOOL (^month)(NSDictionary *)=^BOOL(NSDictionary *row){return matchesListPeriod(row,@"2024-05",nil);};
    TEST(saveRow(repeat,NO)&&filteredListRows(ROWS,month).count==2);
    TEST(EQ(filteredListRows(ROWS,month).firstObject[@"id"],repeat[@"id"]));
    TEST(!matchesListPeriod(repeat,@"2024-05-02",nil)&&matchesListPeriod(repeat,@"2024-05-03",@"支出"));
    TEST(!matchesListPeriod(repeat,@"2024-04",nil)&&!matchesListPeriod(repeat,@"2024-05",@"收入"));
    TEST(undoSavedEntry(before,Book)&&filteredListRows(ROWS,month).count==1);
    puts("Repeat and list PASS: fresh FX draft, isolated metadata, query invalidation, changed category, period filter, delete and undo");
    return 0;
}
