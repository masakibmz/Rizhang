#pragma once
#import "../native-ios/Workbook.h"

static int checkSyncPaymentLinks(void){
    TEST(Demo);Book=blankBook();
    NSString *key=@"合成信用卡",*uid=@"manual-01";
    NSDictionary *bill=@{@"id":uid,@"amount":@10000,@"since":@"2026-05-01",@"due":@"2026-05-28"};
    TEST(configureAccount(key,(@{@"type":@2,@"statement":bill}),@"100"));
    NSMutableDictionary *sent=newRow();
    [sent addEntriesFromDictionary:@{@"type":@"还款",@"amount":@4500,@"date":@"2026-05-04 10:08:23",
        @"category":@"",@"from":@"现金",@"to":key,@"sent":@"2026-05-05",@"statementID":uid}];
    TEST(saveRow(sent,NO));
    NSArray *head=@[@"ID",@"时间",@"类型",@"金额",@"账户1",@"账户2",@"备注"];
    NSArray *file=@[@"9991",@"2026-05-04 10:08:00",@"信用卡还款",@"45.00",@"现金",key,@""];
    NSDictionary *first=planLinkingConfirmedReturns(previewForBook(@[head,file],Book));
    TEST([first[@"links"] count]==1&&commit(mergePatch(first,Book,@"初次关联",YES,NO)));
    TEST(ROWS.count==1&&EQ(ROWS[0][@"localID"],sent[@"id"])&&outstandingCredit(key,bill)==5500);
    NSArray *revised=@[@"9991",@"2026-05-04 10:08:00",@"还款",@"40.00",@"现金",key,@"修订"];
    NSDictionary *plan=previewForBook(@[head,revised],Book);
    TEST([plan[@"conflicts"] count]==1);
    TEST(N(mergePatch(plan,Book,@"保留本机",YES,NO)[@"rows"][0][@"amount"])==4500);
    TEST(commit(mergePatch(plan,Book,@"确认更新",YES,YES)));
    TEST(ROWS.count==1&&EQ(ROWS[0][@"statementID"],uid)&&outstandingCredit(key,bill)==6000);
    TEST(EQ(ROWS[0][@"localID"],sent[@"id"])&&EQ(ROWS[0][@"localTime"],sent[@"date"]));
    TEST(EQ(ROWS[0][@"source"][@"备注"],@"修订")&&!sum(ROWS,nil).out);
    NSDictionary *snapshot=Book;
    for(int i=0;i<4;i++){
        NSMutableArray *changed=[revised mutableCopy];
        if(i==0)changed[1]=@"2026-05-05 09:00:00";
        if(i==1)changed[1]=@"2026-04-30 23:59:59";
        if(i==2)changed[5]=@"另一张卡";
        if(i==3)changed[2]=@"转账";
        NSDictionary *next=previewForBook(@[head,changed],snapshot);
        NSDictionary *row=mergePatch(next,snapshot,@"变更测试",YES,YES)[@"rows"][0];
        TEST(row&&EQ(row[@"localID"],sent[@"id"])&&(i==0?EQ(row[@"statementID"],uid):!row[@"statementID"]));
    }
    NSMutableDictionary *unlinked=[ROWS[0] mutableCopy];[unlinked removeObjectForKey:@"statementID"];
    TEST(commit((@{@"rows":@[unlinked]})));
    NSDictionary *again=previewForBook(@[head,file],Book);
    TEST(commit(mergePatch(again,Book,@"未关联历史",YES,YES)));
    TEST(!ROWS[0][@"statementID"]&&outstandingCredit(key,bill)==10000);
    Book=blankBook();
    puts("PASS: repeated repayment sync preserves identity and explicitly eligible manual links without inventing new ones.");
    return 0;
}
static int checkSyncTrash(void){
    TEST(Demo);Book=blankBook();
    TEST(checkSyncPaymentLinks()==0);
    NSArray *head=@[@"ID",@"时间",@"分类",@"类型",@"金额",@"账户1",@"关联账单"];
    NSArray *first=@[@"1001",@"2026-08-09 11:10:00",@"餐饮",@"支出",@"15.00",@"现金",@""];
    NSArray *second=@[@"1002",@"2026-08-09 11:10:00",@"餐饮",@"支出",@"15.00",@"现金",@""];
    NSArray *third=@[@"1003",@"2026-08-09 11:10:00",@"餐饮",@"支出",@"15.00",@"现金",@""];
    NSArray *alias=@[@"old1001",@"2026-08-09 11:10:00",@"餐饮",@"支出",@"17.00",@"现金",@""];
    NSArray *refund=@[@"2001",@"2026-08-10 12:30:01",@"餐饮",@"退款",@"3.00",@"现金",@"1001"];
    NSArray *other=@[@"2002",@"2026-08-10 13:30:04",@"餐饮",@"退款",@"2.50",@"现金",@"old1001"];
    NSString *when=stamp([NSDate date]);
    NSDictionary *initial=previewTable(@[head,first,second],@[]);
    TEST(canSync(initial)&&[initial[@"rows"] count]==2);
    NSMutableDictionary *removed=[initial[@"rows"][0] mutableCopy];
    removed[@"deletedAt"]=when;removed[@"localID"]=@"old1001";
    NSDictionary *live=initial[@"rows"][1];
    NSDictionary *fixture=@{@"rows":@[live],@"trash":@[[removed copy]]};
    TEST(commit(fixture));
    NSDictionary *plan=previewForBook(@[head,refund,alias,first,other,second,third],Book);
    TEST(canSync(plan)&&N(plan[@"trashSkipped"])==4&&N(plan[@"relatedSkipped"])==2);
    TEST(N(plan[@"total"])==2&&N(plan[@"repeat"])==1&&[plan[@"rows"] count]==1);
    TEST(EQ(plan[@"rows"][0][@"id"],@"1003")&&sum(plan[@"incoming"],nil).out==3000);
    TEST(![plan[@"issues"] count]&&![plan[@"conflicts"] count]);
    NSDictionary *patch=mergePatch(plan,Book,@"测试导入",YES,NO);
    TEST(patch&&[patch[@"rows"] count]==2&&!patch[@"trash"]);
    TEST(N([patch[@"history"] lastObject][@"total"])==2);
    NSDictionary *only=previewForBook(@[head,first,alias,refund],Book);
    TEST(only&&!canSync(only)&&!N(only[@"total"])&&N(only[@"trashSkipped"])==3);
    TEST(!mergePatch(only,Book,@"无变更",YES,NO));
    NSArray *unmatched=@[@"2003",@"2026-08-10 13:30:00",@"餐饮",@"退款",@"2.50",@"现金",@"9999"];
    TEST(!canSync(previewForBook(@[head,first,unmatched],Book)));
    // Identical no-ID purchases consume active, then removed copies, once each.
    for(int count=1;count<=4;count++){
        NSMutableArray *rows=[NSMutableArray new];
        for(int i=0;i<count;i++)[rows addObject:live];
        NSArray *matrix=csvRead([makeCSV(rows) dataUsingEncoding:4]);
        NSDictionary *csv=previewForBook(matrix,Book);
        TEST(canSync(csv)&&N(csv[@"repeat"])==1&&N(csv[@"trashSkipped"])==(count>1));
        TEST([csv[@"rows"] count]==(count>2?count-2:0));
        TEST(sum(csv[@"incoming"],nil).out==1500*(count-(count>1)));
    }
    TEST(commit(patch)&&[trashRows().firstObject isEqual:removed]&&ROWS.count==2);
    // A deleted local refund remains restorable after changing the parent ID.
    Book=blankBook();
    TEST(configureAccount(@"现金",@{@"type":@3},@"1000"));
    NSMutableDictionary *parent=newRow(),*child=newRow();
    [parent addEntriesFromDictionary:@{@"date":@"2026-08-09 11:10:41",@"category":@"餐饮",@"amount":@1500,@"from":@"现金",@"sent":@"2026-08-11"}];
    [child addEntriesFromDictionary:@{@"type":@"退款",@"ref":parent[@"id"],@"from":@"现金",@"amount":@250,
        @"source":@{@"关联账单":parent[@"id"]}}];
    TEST(saveRow(parent,NO)&&saveRow(child,NO));
    NSString *why=nil;
    TEST(trashRecord(catalog()[@"byId"][child[@"id"]],&why));
    NSDictionary *original=trashRows().firstObject;
    NSDictionary *proposal=previewForBook(@[head,first],Book);
    TEST([proposal[@"candidates"] count]==1);
    NSDictionary *linked=planLinkingConfirmedReturns(proposal);
    patch=mergePatch(linked,Book,@"测试回导",YES,NO);
    TEST(patch&&EQ(patch[@"trash"][0][@"ref"],@"1001")&&EQ(original[@"ref"],parent[@"id"]));
    TEST(EQ(patch[@"trash"][0][@"deletedAt"],original[@"deletedAt"]));
    TEST([patch[@"trash"][0][@"source"] isEqual:original[@"source"]]);
    TEST(commit(patch)&&ROWS.count==1&&sum(ROWS,nil).out==1500);
    TEST(restoreTrashRecord(trashRows().firstObject,&why));
    TEST(ROWS.count==2&&sum(ROWS,nil).out==1250&&refundedAmount(catalog()[@"byId"][@"1001"])==250);
    TEST(actualFunds(@"现金")==98750);
    puts("PASS: import omits recycled IDs, aliases and related refunds, preserves template multiplicity and relinks archived refunds.");
    return 0;
}
