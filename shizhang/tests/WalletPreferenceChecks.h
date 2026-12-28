#pragma once
static int checkWalletPreferences(void){
    TEST(Demo&&!ReadError);
    Book=blankBook();Hidden=NO;
    NSString *cash=@"现金",*bank=@"演示借记",*card=@"演示信用";
    NSString *todayKey=today();
    NSInteger billDay=N(piece(todayKey,8,2));
    NSDictionary *rule=@{@"automatic":@YES,@"day":@(billDay),@"dueDay":@15};
    NSDictionary *spec=@{@"type":@2,@"statement":rule,@"creditLimit":@320000};
    TEST(configureAccount(cash,@{@"type":@3},@"500.00"));
    TEST(configureAccount(bank,@{@"type":@1},@"1234.56"));
    TEST(configureAccount(card,spec,@"0"));
    TEST(netWorth().assets==173456&&netWorth().net==173456);
    NSMutableDictionary *purchase=newRow();purchase[@"amount"]=@25000;purchase[@"from"]=card;
    TEST(saveRow(purchase,NO)&&netWorth().liabilities==25000);
    TEST(EQ(recentAccount(@"支出",@"餐饮",@""),card));
    NSArray *priorOrder=accounts();
    TEST(setDefaultEntryAccount(bank)&&[accounts() isEqual:priorOrder]);
    TEST(EQ(entryAccount(@"支出",@"餐饮",@""),bank)&&EQ(freshEntry(@"其他")[@"from"],bank));
    TEST(setWalletFlag(cash,@"hiddenCards",YES)&&walletHidden(cash));
    TEST(![visibleWalletAccounts() containsObject:cash]&&[accounts() containsObject:cash]);
    TEST(netWorth().net==148456&&setWalletFlag(cash,@"worthExcluded",YES));
    TEST(netWorth().net==98456&&netWorth().excluded==1);
    NSUInteger slot=[accounts() indexOfObject:cash];
    NSMutableArray *order=[visibleWalletAccounts() mutableCopy];
    [order removeObject:bank];[order insertObject:bank atIndex:0];
    TEST(setWalletOrder(order,YES)&&[visibleWalletAccounts() isEqual:order]);
    TEST([accounts() indexOfObject:cash]==slot);
    NSMutableArray *duplicate=[order mutableCopy];duplicate[1]=duplicate[0];
    NSDictionary *before=Book;
    TEST(!setWalletOrder(duplicate,YES)&&!setWalletOrder(@[],YES)&&before==Book);
    TEST(moveWalletAccount(bank,0)&&EQ(accounts().firstObject,bank)&&EQ(defaultEntryAccount(),bank));
    TEST(setWalletFlag(cash,@"hiddenCards",NO)&&excludedFromWorth(cash));
    TEST(setWalletFlag(cash,@"worthExcluded",NO)&&netWorth().net==148456);
    TEST(setWalletFlag(card,@"hiddenCards",YES)&&netWorth().net==148456);
    TEST(setWalletFlag(bank,@"worthExcluded",YES)&&netWorth().net==25000);
    TEST(setAccountRemoved(bank,YES)&&!defaultEntryAccount()&&!setDefaultEntryAccount(bank));
    TEST(setAccountRemoved(bank,NO)&&excludedFromWorth(bank)&&setDefaultEntryAccount(bank));
    NSDictionary *bill=creditStatement(card);
    TEST(N(bill[@"remaining"])==25000);
    NSMutableDictionary *payment=newRow();
    NSDictionary *ticket=suggestRepayment(payment,card,bill);
    TEST(ticket&&CENTS(payment)==25000&&EQ(payment[@"from"],bank)&&EQ(payment[@"to"],card));
    TEST(currentRepaymentSuggestion(ticket,payment));
    Hidden=YES;
    NSMutableDictionary *privateEntry=newRow();
    TEST(!suggestRepayment(privateEntry,card,bill)&&!CENTS(privateEntry));
    Hidden=NO;
    NSDictionary *snapshot=Book;
    ReadError=@"只读";
    TEST(!setWalletFlag(card,@"hiddenCards",NO)&&!setDefaultEntryAccount(cash)&&Book==snapshot);
    ReadError=nil;
    payment[@"fee"]=@8;
    TEST(!currentRepaymentSuggestion(ticket,payment)&&suggestedDebit(ticket,8,0)==25008);
    payment[@"amount"]=@25008;
    TEST(currentRepaymentSuggestion(ticket,payment)&&balanceChange(payment,card)==25000);
    TEST(!suggestedDebit(ticket,999999999999LL,0));
    payment[@"amount"]=@25000;linkPayment(payment,nil);
    TEST(saveRow(payment,NO)&&!currentRepaymentSuggestion(ticket,payment));
    TEST(N(creditStatement(card)[@"remaining"])==8&&sum(ROWS,nil).out==25008&&budgetSpent(ROWS)==25008);
    TEST(cardPayments(card).count==1);
    TEST(setWalletFlag(bank,@"worthExcluded",NO)&&netWorth().net==148448);
    TEST(setWalletFlag(cash,@"worthExcluded",YES));
    NSDictionary *saved=checkedPortableJSON(portableBackup(Book));
    TEST(saved&&validBook(saved)&&EQ(saved[@"account"],bank));
    NSArray *orderBefore=accounts();
    Book=blankBook();TEST(restorePortableBackup(saved));
    TEST([accounts() isEqual:orderBefore]&&walletHidden(card)&&excludedFromWorth(cash));
    TEST(automaticRule(accountInfo(card)[@"statement"])&&automaticCredit(creditStatementOn(card,todayKey)));
    TEST(N(accountInfo(card)[@"creditLimit"])==320000&&N(creditStatement(card)[@"remaining"])==8);
    TEST(EQ(defaultEntryAccount(),bank)&&netWorth().net==98448);
    NSDictionary *beforeRemoval=Book;
    TEST(setAccountRemoved(bank,YES)&&accountRemoved(bank)&&!defaultEntryAccount());
    NSDictionary *afterRemoval=Book;
    TEST([beforeRemoval[@"rows"] isEqual:ROWS]&&undoSavedEntry(beforeRemoval,afterRemoval));
    TEST(!accountRemoved(bank)&&EQ(defaultEntryAccount(),bank)&&[accounts() isEqual:orderBefore]);
    TEST(!undoSavedEntry(beforeRemoval,afterRemoval)&&netWorth().net==98448);
    for(NSString *key in accounts())TEST(setWalletFlag(key,@"hiddenCards",YES));
    TEST(!visibleWalletAccounts().count&&accounts().count&&setWalletFlag(cash,@"hiddenCards",NO));
    TEST(EQ(visibleWalletAccounts().firstObject,cash));
    for(NSDictionary *bad in @[@{@"hiddenCards":@1},@{@"worthExcluded":@[@""]},@{@"hiddenCards":@[cash,cash]},
         @{@"wallet":@{card:@{@"creditLimit":@(-5)}}},@{@"wallet":@{card:@{@"worthSince":@"2026-02-29"}}},
         @{@"wallet":@{card:@{@"statement":@{@"automatic":@YES,@"day":@32,@"dueDay":@12}}}},
         @{@"wallet":@{card:@{@"statement":@{@"automatic":@YES,@"day":@1,@"dueDay":@10,@"amount":@500,@"automaticSince":todayKey}}}},
         @{@"wallet":@{card:@{@"statement":@{@"priorDayRows":@[@"id"]}}}}]){
        NSDictionary *safe=Book;TEST(!commit(bad)&&Book==safe);
    }
    // A debit account cannot acquire a credit debt from old spending,
    // including a charge recorded on the very day the type was changed.
    Book=blankBook();TEST(configureAccount(bank,@{@"type":@1},@"1000"));
    NSMutableDictionary *debit=newRow();debit[@"from"]=bank;debit[@"amount"]=@35000;
    TEST(saveRow(debit,NO)&&configureAccount(bank,spec,@"0"));
    TEST(!N(creditStatement(bank)[@"remaining"])&&!actualFunds(bank));
    NSMutableDictionary *charge=newRow();charge[@"from"]=bank;charge[@"amount"]=@715;
    TEST(saveRow(charge,NO)&&N(creditStatement(bank)[@"remaining"])==715);
    TEST(configureAccount(bank,accountInfo(bank),@"8.25")&&actualFunds(bank)==-825);
    TEST(N(creditStatement(bank)[@"remaining"])==715&&adjustmentsForAccount(bank).count==1);
    TEST(N(adjustmentsForAccount(bank).firstObject[@"delta"])==-110);
    TEST(checkedPortableJSON(portableBackup(Book)));
    // Removed keys stay attached to old rows, never to their namesakes.
    TEST(setAccountRemoved(bank,YES)&&!accountTitleUsed(bank,nil));
    NSString *fresh=freshAccountKey(bank);
    TEST(!EQ(fresh,bank)&&configureAccount(fresh,(@{@"label":bank,@"type":@1}),@"125"));
    TEST(accountTitleUsed(bank,nil)&&actualFunds(fresh)==12500&&!rowsForAccount(fresh).count);
    TEST(!purgeRemovedAccount(fresh)&&setAccountRemoved(bank,NO));
    TEST(!EQ(accountDisplay(bank),bank)&&EQ(accountDisplay(fresh),bank));
    TEST(setAccountRemoved(bank,YES));
    NSArray *oldRows=ROWS;
    TEST(purgeRemovedAccount(bank)&&![removedAccounts() containsObject:bank]&&accountRemoved(bank));
    TEST(![allAccountKeys() containsObject:bank]&&!Book[@"wallet"][bank]&&!Book[@"debtBases"][bank]);
    TEST(!setAccountRemoved(bank,NO)&&!purgeRemovedAccount(bank)&&!EQ(freshAccountKey(bank),bank));
    TEST([oldRows isEqual:ROWS]&&actualFunds(fresh)==12500&&[accounts() containsObject:fresh]);
    TEST(checkedPortableJSON(portableBackup(Book)));
    Book=blankBook();
    TEST(setAccountRemoved(@"微信支付",YES)&&purgeRemovedAccount(@"微信支付"));
    TEST(![accounts() containsObject:@"微信支付"]&&!EQ(freshAccountKey(@"微信支付"),@"微信支付"));
    NSMutableDictionary *gift=newRow();gift[@"type"]=@"收入";gift[@"amount"]=@315;gift[@"from"]=@"奖金";
    TEST(saveRow(gift,NO));
    NSDictionary *liveBook=Book;
    NSDictionary *trashEdit=trashPatch(liveBook,gift),*staged=preparedLedger(liveBook,trashEdit,NO);
    TEST(Book==liveBook&&staged&&![staged[@"rows"] count]&&[staged[@"trash"] count]==1&&validBook(staged));
    TEST(trashRecord(gift,NULL)&&!ROWS.count&&trashRows().count==1);
    TEST(undoSavedEntry(liveBook,Book)&&ROWS.count==1&&!trashRows().count&&validBook(Book));
    TEST(!commit(@{@"purgedAccounts":@1}));
    Book=blankBook();
    puts("PASS: hidden deck and inclusion independence, stable order, default payer, guarded prefill, backup and debit conversion");
    return 0;
}
