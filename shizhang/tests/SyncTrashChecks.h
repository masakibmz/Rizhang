#pragma once
#import "../native-ios/Workbook.h"

static int checkSyncTrash(void){
    TEST(Demo);Book=blankBook();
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
