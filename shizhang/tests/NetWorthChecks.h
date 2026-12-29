#pragma once
static NSDictionary *worthRow(NSString *kind,NSString *from,NSString *to,NSInteger cents,NSString *date){
    NSMutableDictionary *row=newRow();
    [row addEntriesFromDictionary:@{@"type":kind,@"from":from,@"to":to?:@"",@"amount":@(cents),@"date":date}];
    return [row copy];
}
static BOOL worthOn(RZWorthSeries *series,NSString *day,NSInteger expected){
    NSInteger i=worthIndex(series,civilDay(day));
    return i>=0&&N(series->totals[i])==expected;
}
static int checkWorthSampling(void){
    // Ten thousand maximum-sized receipts followed by a one-cent change.
    NSInteger large=10000LL*999999999999LL;
    TEST((double)large==(double)(large+1));
    TEST(worthPlotRatio(large,large,large+1)==1&&worthPlotRatio(large+1,large,large+1)==0);
    TEST(worthPlotRatio(large+1,large,large+2)==.5);
    TEST(worthPlotRatio(-large-1,-large-1,-large)==1&&worthPlotRatio(-large,-large-1,-large)==0);
    TEST(worthPlotRatio(-large-1,-large-2,-large)==.5);
    TEST(worthPlotRatio(0,-75,25)==.25&&worthPlotRatio(0,0,0)==.5);
    TEST(worthPlotRatio(0,NSIntegerMin,NSIntegerMax)==.5);
    TEST(worthPlotRatio(100,-1,1)==0&&worthPlotRatio(-100,-1,1)==1);
    NSInteger bounds[][2]={{0,0},{-100,-100},{0,1},{-1,1},{-1234567,9876543},{-6000,-1000},
        {large,large+1},{-large-2,-large},{NSIntegerMin,NSIntegerMax},{NSIntegerMax-4,NSIntegerMax}};
    for(int j=0;j<sizeof(bounds)/sizeof(*bounds);j++){
        NSInteger low=bounds[j][0],high=bounds[j][1];
        RZWorthAxis axis=worthAxis(low,high);
        TEST(axis.count>=1&&axis.count<=RZWorthTickCount);
        TEST(low==high?(axis.count==1&&axis.values[0]==low):(axis.count>=2&&axis.step>0));
        BOOL foundZero=NO;
        for(int i=0;i<axis.count;i++){
            NSInteger amount=axis.values[i];
            TEST(amount>=low&&amount<=high&&worthTickLabel(amount,axis.step,Hidden).length);
            if(!amount)foundZero=YES;
            if(i){
                TEST(amount>axis.values[i-1]&&amount-axis.values[i-1]==axis.step);
                TEST(!EQ(worthTickLabel(amount,axis.step,Hidden),worthTickLabel(axis.values[i-1],axis.step,Hidden)));
                TEST(worthPlotRatio(amount,low,high)<worthPlotRatio(axis.values[i-1],low,high));
            }
        }
        if(low<=0&&high>=0)TEST(foundZero);
    }
    TEST(EQ(worthTickLabel(-1500000,100000,Hidden),@"−¥1.5万")&&EQ(worthTickLabel(25000000000LL,1000000000,Hidden),@"¥2.5亿"));
    TEST(EQ(worthTickLabel(0,1,Hidden),@"¥0")&&EQ(worthTickLabel(-1,1,Hidden),@"−¥0.01"));
    Hidden=YES;TEST(!worthTickLabel(12345,100,Hidden).length);
    TEST(EQ(worthTickLabel(-1500000,100000,NO),@"−¥1.5万")&&EQ(moneyWithPrivacy(-1234567,NO),@"−¥12,345.67"));
    TEST(EQ(money(-1234567),@"¥ ••••")&&Hidden);Hidden=NO;
    puts("PASS: adaptive net-worth labels, one-cent separation, signed range, zero line, large units and masking.");
    puts("PASS: one-cent changes above 2^53, signed extremes, flat ranges and cursor bounds.");
    NSInteger first=civilDay(@"1999-01-01"),last=first+9999,sum=0,low=0,high=0;
    NSMutableArray *rows=[NSMutableArray new],*expected=[NSMutableArray new];
    for(int i=0;i<10000;i++)@autoreleasepool{
        NSString *date=worthDate(first+i);
        TEST(civilDay(date)==first+i);
        NSInteger amount=i==1001?500000:i==4380?900000:10+i%80;
        sum+=i%2?amount:-amount;
        if(sum<low)low=sum;
        if(sum>high)high=sum;
        [expected addObject:@(sum)];
        [rows addObject:@{@"date":F(@"%@ 18:00:00",date),@"type":i%2?@"收入":@"支出",@"from":@"测试",@"to":@"",@"amount":@(amount)}];
    }
    NSDictionary *source=@{@"funds":@{@"测试":@(sum)},@"rows":rows,@"since":@{},@"today":worthDate(last)};
    RZWorthSeries *series=worthHistory(source);
    TEST(series->days.count==10000&&series->first==first&&series->last==last);
    for(int i=0;i<10000;i++)TEST(N(series->totals[worthIndex(series,first+i)])==N(expected[i]));
    RZWorthRange *range=worthRange(series,0);
    TEST(range->indices.count<=1+3*(RZWorthColumns+1));
    TEST(range->minimum==low&&range->maximum==high);
    BOOL sawLow=NO,sawHigh=NO;
    NSInteger prior=-1;
    for(NSNumber *index in range->indices){
        TEST(N(index)>prior);prior=N(index);
        NSInteger v=N(series->totals[prior]);
        if(v==low)sawLow=YES;
        if(v==high)sawHigh=YES;
    }
    TEST(sawLow&&sawHigh&&prior==9999);
    NSMutableDictionary *mixed=[source mutableCopy];
    mixed[@"today"]=worthDate(last-1);
    mixed[@"rows"]=[rows arrayByAddingObject:@{@"from":@"测试",@"to":@"",@"date":@"2025-02-30 00:00:00",@"amount":@10,@"type":@"收入"}];
    RZWorthSeries *safe=worthHistory(mixed);
    TEST(safe->future&&safe->undated&&safe->last==last-1&&N(safe->totals.lastObject)==sum);
    puts("PASS: 10,000 exact daily lookups, leap dates, both path extrema, future and malformed dates.");
    return 0;
}
static int checkNetWorth(void){
    TEST(Demo);Book=blankBook();
    RZNetWorth empty=netWorth();
    TEST(!empty.known&&empty.missing==accounts().count&&!empty.net);
    TEST(!worthRange(worthHistory(worthSnapshot(nil,today())),30));
    for(NSString *day in @[@"0001-01-01",@"1900-02-28",@"2000-02-29",@"2024-12-31",@"2025-01-01",@"9999-12-31"])
        TEST(EQ(worthDate(civilDay(day)),day));
    TEST(!worthDate(0).length&&!worthDate(worthYears(10000)+1).length);
    NSString *cash=@"合成活期",*card=@"合成信用卡",*deposit=@"合成定存",*old=@"旧版信用卡",*why=nil;
    NSString *todayKey=@"2025-03-31";
    NSDictionary *wallet=@{cash:@{@"type":@1},card:@{@"type":@2},deposit:@{@"type":@5},old:@{@"type":@2}};
    NSDictionary *opening=@{@"balances":@{cash:@100000,deposit:@20000,old:@700000},@"debtBases":@{card:@(-30000)},@"wallet":wallet};
    TEST(commit(opening));
    RZNetWorth start=netWorth();
    TEST(start.assets==120000&&start.liabilities==30000&&start.net==90000&&start.known==3&&!knownAccount(old));
    // Deliberately unsorted legacy input, including two transactions on the same day.
    NSDictionary *spend=worthRow(@"支出",cash,nil,1000,@"2024-02-28 19:00:00");
    NSDictionary *income=worthRow(@"收入",cash,nil,202,@"2024-02-29 21:45:00");
    NSDictionary *moved=worthRow(@"转账",cash,deposit,3000,@"2024-02-29 20:01:00");
    NSMutableDictionary *pay=[worthRow(@"还款",cash,card,5000,@"2024-12-31 11:00:00") mutableCopy];
    pay[@"fee"]=@30;
    TEST(commit((@{@"rows":@[income,pay,spend,moved]})));
    TEST(netWorth().net==89172&&netWorth().liabilities==25030);
    RZWorthSeries *series=worthHistory(worthSnapshot(nil,todayKey));
    TEST(worthOn(series,@"2024-02-28",89000)&&worthOn(series,@"2024-02-29",89202));
    TEST(worthOn(series,@"2024-08-01",89202)&&worthOn(series,@"2025-01-01",89172));
    TEST(worthOn(worthHistory(worthSnapshot(card,todayKey)),todayKey,-25030));
    TEST(worthOn(worthHistory(worthSnapshot(cash,todayKey)),@"2024-02-29",96202));
    TEST(!postAdjustment(Book,cash,@"940.02",NO,@"2025-01-01 10:00:00"));
    TEST(!postAdjustment(Book,cash,@"930.02",NO,@"2025-01-01 11:00:00"));
    TEST(!postAdjustment(Book,card,@"7.55",YES,@"2025-01-02 11:30:00"));
    TEST(netWorth().assets==116757&&!netWorth().liabilities&&netWorth().net==116757);
    series=worthHistory(worthSnapshot(nil,todayKey));
    TEST(worthOn(series,@"2024-12-31",89172)&&worthOn(series,@"2025-01-01",90972));
    TEST(worthOn(series,@"2025-01-02",116757)&&worthOn(series,todayKey,netWorth().net));
    TEST(depositSavings(deposit,@{cash:@3100},NO,NO,@"2025-01-03 00:00:00",&why));
    TEST(saveGoalItem(@"savingGoals",(@{@"id":@"goal",@"name":@"留存",@"target":@0}),NO));
    TEST(saveToGoal(@"goal",@{cash:@2000},NO,@"2025-01-04 00:00:00",&why));
    TEST(actualFunds(cash)==93002&&currentFunds(cash)==87902&&actualFunds(deposit)==23000);
    TEST(netWorth().net==116757&&worthOn(worthHistory(worthSnapshot(cash,todayKey)),todayKey,93002));
    TEST(worthOn(worthHistory(worthSnapshot(deposit,todayKey)),todayKey,23000));
    TEST(setWalletFlag(cash,@"hiddenCards",YES)&&netWorth().net==116757);
    TEST(setWalletFlag(deposit,@"worthExcluded",YES)&&netWorth().net==93757&&netWorth().excluded==1);
    TEST(worthOn(worthHistory(worthSnapshot(deposit,todayKey)),todayKey,23000));
    TEST(worthOn(worthHistory(worthSnapshot(nil,todayKey)),todayKey,93757));
    TEST(setAccountRemoved(card,YES)&&netWorth().net==93002&&setAccountRemoved(card,NO));
    TEST(setWalletFlag(deposit,@"worthExcluded",NO)&&setWalletFlag(cash,@"hiddenCards",NO));
    NSDictionary *frozen=worthSnapshot(nil,todayKey);
    TEST(trashRecord(spend,&why)&&netWorth().net==117757);
    TEST(worthOn(worthHistory(frozen),todayKey,116757));
    TEST(worthOn(worthHistory(worthSnapshot(nil,todayKey)),todayKey,117757));
    TEST(restoreTrashRecord(trashRows().firstObject,&why)&&netWorth().net==116757);
    // A previously unknown card joins only on the day it was first calibrated.
    TEST(!postAdjustment(Book,old,@"40.00",NO,@"2025-02-01 13:00:00"));
    series=worthHistory(worthSnapshot(old,todayKey));
    TEST(worthIndex(series,civilDay(@"2025-01-31"))==-1&&worthOn(series,@"2025-02-01",-4000));
    series=worthHistory(worthSnapshot(nil,todayKey));
    TEST(worthOn(series,@"2025-01-31",116757)&&worthOn(series,@"2025-02-01",112757));
    RZWorthRange *month=worthRange(series,30),*quarter=worthRange(series,90);
    TEST(month->first==civilDay(@"2025-03-02")&&quarter->first==civilDay(@"2025-01-01"));
    TEST(quarter->minimum==90972&&quarter->maximum==116757);
    TEST(!worthHistory(worthSnapshot(nil,@"2025-02-30"))->days.count);
    Book=blankBook();
    TEST(configureAccount(cash,@{@"type":@1},@"100"));
    TEST(EQ(accountInfo(cash)[@"worthSince"],today()));
    series=worthHistory(worthSnapshot(cash,today()));
    TEST(series->first==series->last&&worthIndex(series,series->first-1)<0);
    TEST(worthRange(series,30)->minimum==10000);
    TEST(checkWorthSampling()==0);
    puts("PASS: physical net worth, signed liabilities, fees, same-day changes, corrections, opening dates, flags, trash and frozen history.");
    return 0;
}
