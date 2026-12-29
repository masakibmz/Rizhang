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
    TEST(EQ(releaseTitle(err),@"从「旅行」取回 ¥47.00 并记账"));
    for(NSString *part in @[@"¥1,000.00",@"¥961.00",@"¥39.00",@"¥47.00"])TEST([shortfallMessage(err) containsString:part]);
    Hidden=YES;
    TEST(EQ(shortfallMessage(err),@"实际余额 ¥ ••••，已存留存 ¥ ••••\n当前可支配 ¥ ••••，本次还差 ¥ ••••"));
    TEST(EQ(releaseTitle(err),@"从「旅行」取回差额并记账")&&EQ(moneyWithPrivacy(4700,NO),@"¥47.00")&&Hidden);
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
    TEST(err[@"actual"]&&!err[@"deficit"]&&!err[@"sources"]&&[shortfallMessage(err) containsString:@"实际余额"]);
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
    TEST(EQ(releaseTitle(err),@"从存钱取回 ¥47.01 并记账"));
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
static int checkRepeatAndList(void){
    Book=blankBook();
    NSMutableDictionary *seed=newRow();
    [seed addEntriesFromDictionary:@{@"date":@"2024-05-02 10:00:00",@"type":@"退款",@"ref":@"old-parent",
        @"origin":@"qianji",@"category":@"AI 订阅",@"sub":@"Apple One",@"tags":@"年付",@"flag":@"不计预算",
        @"from":@"现金",@"note":@"English\n中文",@"fee":@1,@"coupon":@2,@"image":@"old",
        @"receiptPhotos":@[@"photo"],@"localID":@"imported",@"sent":@"old",@"statementID":@"old"}];
    NSDictionary *original=fxPreparedRow(seed,1234,@"USD",fxParse(@"7.20",seed[@"date"]));
    NSMutableDictionary *copy=repeatEntryDraft(original);
    TEST(validFXRow(copy)&&!EQ(copy[@"id"],original[@"id"])&&!EQ(copy[@"date"],original[@"date"]));
    TEST(EQ(copy[@"origin"],@"local")&&!text(copy[@"ref"]).length&&!text(copy[@"image"]).length);
    TEST(!copy[@"receiptPhotos"]&&!copy[@"localID"]&&!copy[@"sent"]&&!copy[@"statementID"]);
    for(NSString *field in @[@"type",@"amount",@"originalAmount",@"currency",@"fxRate",@"from",@"category",@"sub",@"note",@"tags",@"flag"])
        TEST([copy[field] isEqual:original[field]]);
    TEST(entryOriginalAmount(copy)==1234&&N(copy[@"fee"])==1&&N(copy[@"coupon"])==2);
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
    puts("Repeat and list PASS: fresh FX draft, isolated metadata, query invalidation, changed category, period filter, delete and undo");
    return 0;
}
