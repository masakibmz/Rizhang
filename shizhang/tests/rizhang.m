// Isolated model checks. Never commit a change to the input ledger.
#import <Foundation/Foundation.h>
@interface NSCalendar (AppleSignatures)
- (NSDate *)dateByAddingUnit:(NSUInteger)u value:(NSInteger)n toDate:(NSDate *)d options:(NSUInteger)o;
@end
@interface NSURL (AppleSignatures)
- (BOOL)setResourceValue:(id)v forKey:(NSString *)key error:(NSError **)err;
@end
#import "../native-ios/Ledger.h"
#import "../native-ios/RZData.h"
#import "../native-ios/PersonalBalances.h"
#import "../native-ios/EntryDraft.h"
#import "../native-ios/PhotoSelection.h"
#import "../native-ios/ReportData.h"
#import "../native-ios/SearchIndex.h"
#include <fcntl.h>
#include <io.h>
#define TEST(x) do { if(!(x)) {fprintf(stderr,"Fail at %d\n",__LINE__);return 2;} }while(0)
#import "SoundChecks.h"
#import "TrashChecks.h"
#import "ReconcileChecks.h"
#import "BackupChecks.h"
#import "ArchiveChecks.h"
#import "ArchiveRetentionChecks.h"
#import "SyncTrashChecks.h"
#import "PhotoCleanupChecks.h"
#import "NetWorthChecks.h"
#import "CreditCycleChecks.h"
#import "WalletPreferenceChecks.h"
#import "CategoryTrendChecks.h"
#import "BookChecks.h"
#import "DisplaySoundChecks.h"
#import "ExchangeChecks.h"
#import "OCRChecks.h"
#import "VoiceChecks.h"
#import "CloudChecks.h"
#import "WidgetChecks.h"
#import "CloudTransportChecks.h"
#import "EntryFundingChecks.h"
static int checkSearchSnapshot(void){
    NSMutableDictionary *row=newRow();
    [row addEntriesFromDictionary:@{@"id":@"claim-a",@"localID":@"draft-a",@"note":@"Lunch",@"amount":@1215,
        @"from":@"现金",@"category":@"餐饮",@"sub":@"午餐",@"extra":@{@"记账者":@"同事"}}];
    NSMutableDictionary *move=newRow();
    [move addEntriesFromDictionary:@{@"type":@"转账",@"id":@"move-b",@"category":@"",@"from":@"现金",@"to":@"银行"}];
    NSArray *list=@[[row copy],[move copy]];
    NSDictionary *snapshot=@{@"categoryPrefs":@{@"支出":@{@"餐饮":@{@"name":@"吃喝"}},
        @"支出/餐饮":@{@"午餐":@{@"name":@"工作餐"}}},@"wallet":@{@"现金":@{@"label":@"零钱"}},
        @"pendingExpenses":@{@"draft-a":@YES}};
    RZSearchIndex *index=[[RZSearchIndex alloc]initWithRows:list book:snapshot];
    Book=blankBook(); // in-flight query must not observe later writes
    RZSearchSummary summary;
    TEST([index matches:snapshot]&&![index matches:Book]);
    TEST([index results:@"待报销" summary:&summary].count==1&&summary.pending==1215);
    TEST([index results:@"零钱" summary:&summary].count==2&&!summary.pending&&summary.flow.out==1215);
    for(NSString *q in @[@"lUnCh",@"吃喝",@"工作餐",@"12.15",@"同事",@"CLAIM-A",@"餐饮",@"午餐"]){
        NSArray *results=[index results:q summary:&summary];
        TEST(results.count==1&&results.firstObject==list[0]&&!summary.pending);
        TEST(summary.hasExpense&&summary.flow.out==1215&&!summary.flow.in);
    }
    TEST([index results:@"零钱 → 银行" summary:&summary].firstObject==list[1]);
    TEST(!summary.hasExpense&&!summary.flow.out&&!summary.flow.in);
    TEST([index results:@"无结果" summary:&summary].count==0&&[index results:@"" summary:&summary]==list);
    RZSearchIndex *empty=[[RZSearchIndex alloc]initWithRows:list book:Book];
    TEST([empty results:@"待报销" summary:&summary].count==0&&!summary.pending);
    TEST([empty results:@"工作餐" summary:&summary].count==0);
    puts("Search PASS: immutable snapshot, aliases, pending, transfer, amounts, empty query and changed preferences");
    return 0;
}
// The four tab summaries read the same ledger, even with a hidden card,
// a single day and a second month. No presentation should change the rows.
static int checkTabSummaries(void){
    Book=blankBook();Hidden=NO;clearLedgerCaches();
    TEST(configureAccount(@"现金",@{@"type":@3},@"500"));
    TEST(configureAccount(@"备用",@{@"type":@1},@"200"));
    TEST(setWalletFlag(@"备用",@"hiddenCards",YES));
    NSString *date=@"2026-01-10 10:00:00";
    for(NSArray *spec in @[@[@"支出",@1200,@"餐饮",date],@[@"收入",@6800,@"工资",date],
                           @[@"支出",@500,@"交通",@"2026-01-11 12:00:00"],
                           @[@"支出",@900,@"其他",@"2026-02-10 08:00:00"]]){
        NSMutableDictionary *r=newRow();
        r[@"type"]=spec[0];r[@"amount"]=spec[1];r[@"category"]=spec[2];r[@"date"]=spec[3];r[@"from"]=@"现金";
        TEST(saveRow(r,NO));
    }
    NSDictionary *snapshot=Book;
    NSArray *day=rowsFor(@"2026-01-10"),*month=rowsFor(@"2026-01");
    TEST(day.count==2&&month.count==3&&ROWS.count==4&&N(catalog()[@"count"])==4);
    TEST(sum(day,nil).in==6800&&sum(day,nil).out==1200);
    TEST(![visibleWalletAccounts() containsObject:@"备用"]&&netWorth().net==74200);
    for(int i=0;i<2;i++){
        NSDictionary *m=reportData(month,i),*y=annualReport(@"2026-01",i);
        TEST(N(m[@"income"])-N(m[@"expense"])==5100&&N(y[@"income"])-N(y[@"expense"])==4200);
        TEST(N(m[@"net"])==(i?6800:1700)&&N(y[@"net"])==(i?6800:2600));
        TEST(EQ([m[@"ranking"] firstObject],i?@"工资":@"餐饮"));
        TEST(N(y[@"series"][@"01"])==N(m[@"net"]));
    }
    Hidden=YES;
    TEST(EQ(money(netWorth().net),money(sum(day,nil).out))&&EQ(money(totalInGoals()),@"¥ ••••"));
    TEST(Book==snapshot&&ROWS.count==4&&netWorth().net==74200);
    Hidden=NO;Book=blankBook();clearLedgerCaches();
    puts("Tabs PASS: day, month, year, ranking, book count, hidden wallet card, privacy and unchanged ledger");
    return 0;
}
static int checkReportSearch(void){
    // A small December group used to vanish on changing selection when
    // there were eight or more categories. Keep every contributing group.
    NSMutableArray *december=[NSMutableArray new];
    for(int i=0;i<14;i++){
        NSMutableDictionary *r=newRow();
        r[@"amount"]=@(100000+i);r[@"category"]=F(@"大分类%d",i);
        [december addObject:[r copy]];
    }
    for(int i=0;i<64;i++){
        NSMutableDictionary *r=newRow();
        r[@"category"]=@"游戏";r[@"sub"]=@"样例甲";r[@"amount"]=@(100+i);
        [december addObject:[r copy]];
    }
    for(NSArray *fields in @[
        @[@"游戏",@"样例乙",@"支出",@1800,@0,@""],
        @[@"游戏",@"样例甲",@"退款",@121,@0,@""],
        @[@"游戏",@"样例甲",@"支出",@10000,@0,@"不计收支"],
        @[@"另一个分类",@"样例甲",@"支出",@700,@0,@""],
        @[@"已全退",@"其他",@"支出",@88,@0,@""],
        @[@"已全退",@"其他",@"退款",@88,@0,@""],
        @[@"净退款",@"其他",@"退款",@200,@0,@""],
        @[@"测试转账",@"样例甲",@"转账",@10000,@15,@""],
        @[@"测试还款",@"样例甲",@"还款",@50000,@0,@""],
        @[@"测试收入",@"样例甲",@"收入",@2700,@0,@""]]){
        NSMutableDictionary *r=newRow();
        r[@"category"]=fields[0];r[@"sub"]=fields[1];r[@"type"]=fields[2];
        r[@"amount"]=fields[3];r[@"fee"]=fields[4];r[@"flag"]=fields[5];
        [december addObject:[r copy]];
    }
    NSDictionary *data=reportData(december,NO);
    NSArray *parts=reportSlices(data);
    TEST(parts.count==17);
    NSInteger represented=0;
    NSMutableSet *seen=[NSMutableSet new];
    for(NSDictionary *group in parts){
        NSString *key=group[@"name"];
        TEST(![seen containsObject:key]&&N(group[@"v"])>0&&[group[@"rows"] count]);
        TEST(reportSection(data,key)==group);
        [seen addObject:key];represented+=N(group[@"v"]);
    }
    TEST(represented==N(data[@"total"])&&[seen containsObject:@"游戏"]);
    TEST(![seen containsObject:@"已全退"]&&![seen containsObject:@"净退款"]&&![seen containsObject:@"测试收入"]);
    TEST(![seen containsObject:@"测试还款"]&&[seen containsObject:@"测试转账"]);
    TEST(N(reportSection(data,@"净退款")[@"v"])==-200&&!N(reportSection(data,@"空分类")[@"v"]));
    NSArray *scoped=reportSection(data,@"游戏")[@"rows"];
    RZSearchIndex *group=[[RZSearchIndex alloc]initWithRows:scoped book:Book];
    RZSearchSummary result;
    NSArray *hits=[group results:@"样例甲" summary:&result];
    TEST(hits.count==65&&result.hasExpense&&result.flow.out==8295&&result.flow.out==sum(hits,nil).out);
    TEST([group results:@"样例乙" summary:&result].count==1&&result.flow.out==1800);
    TEST(![group results:@"未命中" summary:&result].count&&!result.flow.out&&!result.hasExpense);
    RZSearchIndex *all=[[RZSearchIndex alloc]initWithRows:december book:Book];
    hits=[all results:@"样例甲" summary:&result];
    TEST(result.hasExpense&&result.flow.out==9010&&result.flow.in==2700&&result.flow.out==sum(hits,nil).out);
    TEST([all results:@"测试收入" summary:&result].count==1&&!result.hasExpense&&result.flow.in==2700);
    TEST([all results:@"已全退" summary:&result].count==2&&result.hasExpense&&!result.flow.out);
    TEST([all results:@"" summary:&result]==december&&!result.hasExpense&&!result.flow.out&&!result.flow.in);
    puts("PASS: all positive report slices and complete scoped search totals, hidden groups, refunds, transfers, fees, income and clear.");
    return 0;
}
// Compare with the pre-index ordering and fallback rules, including ties,
// absent accountUse, legacy row order, and a removal with no change to rows.
static NSString *linearSuggestion(NSString *kind,NSString *category,NSString *child){
    NSString *exact=nil,*parent=nil;long x=-1,p=-1;
    for(NSDictionary *r in ROWS){
        if(!EQ(kind,r[@"type"])||!EQ(category,r[@"category"])||!text(r[@"from"]).length||accountRemoved(r[@"from"]))continue;
        long order=N(r[@"accountUse"]);
        if(order>p){p=order;parent=r[@"from"];}
        if(child.length&&EQ(child,r[@"sub"])&&order>x){x=order;exact=r[@"from"];}
    }
    return exact?:parent?:accounts().firstObject?:@"";
}
static int checkEntryHistory(void){
    NSMutableArray *list=[NSMutableArray new];
    NSArray *names=@[@"现金",@"银行卡",@"微信支付",@""],*kinds=@[@"收入",@"支出"],*categories=@[@"交通",@"早餐",@"餐饮"];
    NSArray *children=@[@"",@"地铁",@"公交车",@"面包"];
    for(int i=0;i<437;i++){
        NSMutableDictionary *row=newRow();
        row[@"from"]=names[(i/3)%4];row[@"type"]=kinds[i%2];row[@"category"]=categories[(i/5)%3];row[@"sub"]=children[(i/7)%4];
        if(i%4)row[@"accountUse"]=@(i%9-1);
        row[@"date"]=F(@"2026-12-%02d 10:00:00",i%28+1);
        [list addObject:[row copy]];
    }
    for(NSArray *rows in @[list,sortedRows(list)]){
        for(NSArray *removed in @[@[],@[@"微信支付"],@[@"现金",@"银行卡"],@[]]){
            Book=@{@"rows":rows,@"removedAccounts":removed};
            for(NSString *kind in kinds)for(NSString *c in categories){
                for(NSString *sub in [children arrayByAddingObject:@"新分类"]){
                    TEST(EQ(recentAccount(kind,c,sub),linearSuggestion(kind,c,sub)));
                }
                NSArray *rank=frequentOptions(kind,c,subcategoriesFor(kind,c));
                NSDictionary *counts=catalog()[@"nested"][kind][c];
                NSMutableDictionary *dates=[NSMutableDictionary new];
                for(NSDictionary *r in rows)if(EQ(r[@"type"],kind)&&EQ(r[@"category"],c)&&!dates[r[@"sub"]])dates[r[@"sub"]]=r[@"date"];
                for(int i=1;i<rank.count;i++){
                    NSString *a=rank[i-1],*b=rank[i];
                    TEST(N(counts[a])>N(counts[b])||(N(counts[a])==N(counts[b])&&[dates[a] compare:dates[b]]>=0));
                }
            }
        }
    }
    puts("Entry PASS: 240 indexed recommendations match linear selection across ties, removals and legacy order");
    return 0;
}
static int checkWalletTotals(void){
  Book=blankBook();
  RZWalletTotals t=walletTotals(accounts());
  TEST(t.balance.count==t.balance.missing&&t.credit.count==0);
  TEST(creditType(accountKind(@"支付宝花呗"))&&creditType(accountKind(@"微信分付")));
  TEST(creditType(accountKind(@"京东白条"))&&creditType(accountKind(@"美团月付")));
  TEST(!creditType(accountKind(@"支付宝"))&&!creditType(accountKind(@"微信支付")));
  TEST(configureAccount(@"储蓄卡",@{@"type":@1},@"100.50"));
  TEST(configureAccount(@"现金",@{@"type":@3},@"0"));
  TEST(configureAccount(@"卡片",@{@"type":@2},@"900.25"));
  TEST(configureAccount(@"花呗",@{@"type":@4},@"200.00"));
  TEST(configureAccount(@"京东白条",@{@"type":@4},@""));
  t=walletTotals(accounts());
  TEST(t.balance.cents==10050&&t.balance.count-t.balance.missing==2);
  TEST(t.credit.cents==-110025&&t.credit.count==3&&t.credit.missing==1);
  NSMutableDictionary *purchase=newRow(),*payment=newRow();
  purchase[@"from"]=@"花呗";purchase[@"amount"]=@3500;
  TEST(saveRow(purchase,NO));
  t=walletTotals(accounts());
  TEST(t.balance.cents==10050&&t.credit.cents==-113525);
  payment[@"from"]=@"储蓄卡";payment[@"to"]=@"花呗";payment[@"type"]=@"还款";payment[@"amount"]=@1000;
  TEST(saveRow(payment,NO));
  t=walletTotals(accounts());
  TEST(t.balance.cents==9050&&t.credit.cents==-112525&&sum(ROWS,nil).out==3500);
  TEST(saveRow(payment,YES)&&saveRow(purchase,YES));
  TEST(configureAccount(@"花呗",@{@"type":@0},@"200"));
  t=walletTotals(accounts());
  TEST(t.balance.cents==30050&&t.credit.cents==-90025&&t.credit.missing==1);
  puts("PASS: separate balances and negative debts, missing funds, repayment and reclassification.");
  return 0;
}
static NSDictionary *fixturePlan(NSString *uid,NSString *goal,NSString *key,NSInteger n,NSInteger cycle,NSString *date){
    return @{@"id":uid,@"goal":goal,@"account":key,@"amount":@(n),@"cycle":@(cycle),
             @"first":date,@"next":date,@"enabled":@YES};
}
static int checkSavingsLimits(void){
    TEST(Demo);Book=blankBook();
    NSString *a=@"账户 A",*b=@"账户 B",*bank=@"定存",*why=nil,*date=@"2026-12-26 09:00:00";
    TEST(configureAccount(a,@{@"type":@0},@"9000")&&configureAccount(b,@{@"type":@1},@"70000"));
    TEST(configureAccount(bank,@{@"type":@5},@"6000"));
    TEST(saveGoalItem(@"savingGoals",@{@"id":@"g",@"name":@"出游",@"target":@0},NO));
    TEST(saveToGoal(@"g",@{a:@300000},NO,date,&why));
    NSMutableDictionary *draft=[NSMutableDictionary new];
    NSDictionary *prior=Book;
    TEST(actualFunds(a)==900000&&savingsPartLimit(a,@"g",nil,NO,NO,draft)==600000);
    TEST(!setSavingsPart(draft,a,@"60000",@"g",nil,NO,NO,&why)&&why.length&&!draft.count);
    TEST(!setSavingsPart(draft,a,@"6000.01",@"g",nil,NO,NO,&why)&&!draft.count);
    TEST(setSavingsPart(draft,a,@"6000.00",@"g",nil,NO,NO,&why));
    TEST(!setSavingsPart(draft,a,@"60000.00",@"g",nil,NO,NO,&why)&&N(draft[a])==600000);
    TEST(!setSavingsPart(draft,a,@"5.001",@"g",nil,NO,NO,&why)&&N(draft[a])==600000);
    TEST(setSavingsPart(draft,b,@"100",@"g",nil,NO,NO,&why)&&N(draft[b])==10000);
    TEST(Book==prior&&!saveToGoal(@"g",@{a:@6000000,b:@10000},NO,date,&why)&&Book==prior);
    TEST(!depositSavings(bank,@{a:@6000000},NO,YES,date,&why)&&Book==prior);
    TEST(!setSavingsPart(draft,a,@"60000",nil,bank,NO,NO,&why));
    Hidden=YES;
    TEST(!setSavingsPart(draft,a,@"60000",@"g",nil,NO,NO,&why)&&![why containsString:@"6,000"]);
    TEST(EQ(savingsInputText(@"632.10",NO),@"¥ ••••")&&EQ(savingsFillTitle(600000,NO),@"全部"));
    TEST(EQ(savingsInputText(@"632.10",YES),@"¥632.10")&&EQ(savingsFillTitle(600000,YES),@"全部（¥6,000.00）"));
    TEST(Hidden&&Book==prior&&N(draft[a])==600000);
    Hidden=NO;
    TEST(EQ(savingsInputText(@"12.",NO),@"¥12.")&&EQ(savingsInputText(@"",NO),@"¥0.00"));
    TEST(setSavingsPart(draft,a,@"",@"g",nil,NO,NO,&why)&&!draft[a]);
    TEST(setSavingsPart(draft,a,@"5900",nil,bank,YES,YES,&why));
    TEST(!setSavingsPart(draft,a,@"5900.01",nil,bank,YES,YES,&why));
    TEST(!setSavingsPart(draft,a,@"3000.01",@"g",nil,YES,NO,&why));
    TEST(setSavingsPart(draft,a,@"6000",@"g",nil,NO,NO,&why));
    TEST(saveToGoal(@"g",@{a:@1},NO,date,&why));
    prior=Book;
    TEST(!saveToGoal(@"g",draft,NO,date,&why)&&Book==prior&&payableFunds(b)==7000000);
    puts("PASS: 6,000 available rejects 60,000 and 6,000.01, accepts exact amount, preserves drafts, rechecks changed balances.");
    return 0;
}
static int checkGoalPlans(void){
    TEST(Demo);Book=blankBook();
    NSString *a=@"账户一",*b=@"账户二",*why=nil,*time=@"2027-01-20 09:00:00";
    TEST(configureAccount(a,@{@"type":@0},@"9000")&&configureAccount(b,@{@"type":@1},@"5500"));
    NSArray *keys=accounts(),*beforeRows=ROWS;
    NSDictionary *goal=@{@"id":@"g",@"name":@"测试一",@"target":@800000,@"deadline":@"2027-12-31"};
    NSDictionary *second=@{@"id":@"h",@"name":@"测试二",@"target":@0,@"deadline":@""};
    TEST(saveGoalItem(@"savingGoals",goal,NO)&&saveGoalItem(@"savingGoals",second,NO));
    TEST([keys isEqual:accounts()]&&!ROWS.count);
    TEST(EQ(goalNextTime(@"2028-01-31 09:10:00",GoalMonthly,31),@"2028-02-29 09:10:00"));
    TEST(EQ(goalNextTime(@"2028-02-29 09:10:00",GoalMonthly,31),@"2028-03-31 09:10:00"));
    TEST(EQ(goalNextTime(@"2026-12-29 10:10:00",GoalWeekly,29),@"2027-01-05 10:10:00"));
    TEST(EQ(goalFirstTime(time,GoalDaily,@"2027-01-24 12:13:14"),@"2027-01-25 09:00:00"));
    TEST(EQ(goalFirstTime(time,GoalWeekly,@"2027-01-24 12:13:14"),@"2027-01-27 09:00:00"));
    TEST(EQ(goalFirstTime(time,GoalMonthly,@"2027-01-24 12:13:14"),@"2027-02-20 09:00:00"));
    TEST(!goalFirstTime(time,GoalOnce,@"2027-01-24 12:13:14").length);
    NSDictionary *split=@{a:@300000,b:@500000};
    TEST(saveGoalItem(@"savingPlans",fixturePlan(@"first",@"g",a,50000,GoalDaily,time),NO));
    NSDictionary *prior=Book;
    TEST(saveToGoal(@"g",split,NO,time,&why)&&ROWS==beforeRows);
    TEST(actualFunds(a)==900000&&payableFunds(a)==600000&&savedAt(a)==300000);
    TEST(totalInGoals()==800000&&walletTotals(accounts()).balance.cents==650000);
    TEST(N(savingPlans().firstObject[@"enabled"])==0&&!closeSavingGoal(@"g"));
    TEST(undoSavedEntry(prior,Book)&&!totalInGoals()&&N(savingPlans().firstObject[@"enabled"]));
    TEST(saveToGoal(@"g",@{a:@300000},NO,time,&why));
    TEST(configureAccount(a,@{@"type":@0},@"9000")&&currentFunds(a)==600000);
    TEST(!saveToGoal(@"g",@{b:@550001},NO,time,&why));
    TEST(!saveToGoal(@"g",@{a:@300001},YES,time,&why));
    TEST(saveToGoal(@"g",@{a:@250000},YES,time,&why)&&payableFunds(a)==850000);
    TEST(saveGoalItem(@"savingPlans",fixturePlan(@"second",@"g",b,200000,GoalOnce,time),NO));
    TEST(runGoalPlans(@"2027-01-20 08:59:59")==0);
    TEST(runGoalPlans(time)==2&&goalSaved(@"g")==300000);
    TEST(runGoalPlans(time)==0&&payableFunds(b)==350000&&goalPair(@"g",a)==100000);
    TEST(runGoalPlans(@"2027-01-23 09:00:00")==3&&goalSaved(@"g")==450000);
    TEST(runGoalPlans(@"2027-02-10 09:00:00")==7&&goalSaved(@"g")==800000);
    TEST(!N(savingPlans()[0][@"enabled"])&&runGoalPlans(@"2027-02-11 09:00:00")==0);
    TEST(actualFunds(a)==900000&&actualFunds(b)==550000&&!ROWS.count);
    TEST(saveGoalItem(@"savingPlans",fixturePlan(@"tooMuch",@"h",a,800000,GoalOnce,time),NO));
    TEST(runGoalPlans(time)==1&&!goalSaved(@"h")&&[savingPlans()[2][@"reason"] containsString:@"跳过"]);
    TEST(saveGoalItem(@"savingPlans",fixturePlan(@"cap",@"h",b,10000,GoalWeekly,time),NO));
    TEST(setAccountRemoved(b,YES)&&!N(savingPlans()[3][@"enabled"])&&setAccountRemoved(b,NO));
    TEST(!N(savingPlans()[3][@"enabled"]));
    TEST(saveGoalItem(@"savingPlans",fixturePlan(@"left",@"h",b,250000,GoalOnce,time),NO));
    TEST(saveGoalItem(@"savingPlans",fixturePlan(@"right",@"h",b,250000,GoalOnce,time),NO));
    TEST(runGoalPlans(time)==2&&goalSaved(@"h")==250000&&currentFunds(b)==100000);
    NSData *encoded=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    Book=[NSJSONSerialization JSONObjectWithData:encoded options:0 error:0];
    TEST(validBook(Book)&&runGoalPlans(@"2028-01-01 12:00:00")==0&&totalInGoals()==1050000);
    TEST(walletTotals(accounts()).balance.cents==400000&&actualFunds(b)==550000);
    puts("PASS: independent goals, source breakdown, atomic deposits, release, cap, pause, missed schedules, no double counting or duplicate after reload.");
    return 0;
}
static int checkSavings(void){
    TEST(Demo);Book=blankBook();
    NSString *a=@"支付钱包",*b=@"测试银行",*goal=@"存款甲",*other=@"存款乙",*why=nil;
    TEST(configureAccount(a,@{@"type":@0},@"9000")&&configureAccount(b,@{@"type":@1},@"5000"));
    TEST(configureAccount(goal,@{@"type":@5},@"0")&&configureAccount(other,@{@"type":@5},@""));
    TEST(knownAccount(other)&&currentFunds(goal)==0&&currentFunds(other)==0);
    RZWalletTotals t=walletTotals(accounts());TEST(t.balance.cents==1400000&&t.savings.cents==0);
    NSString *day=@"2026-10-22 17:38:14";
    NSDictionary *start=Book;
    NSDictionary *bad=@{a:@600000,b:@500001};
    TEST(!depositSavings(goal,bad,NO,NO,day,&why)&&start==Book&&!ROWS.count);
    TEST(depositSavings(goal,@{a:@300000},NO,NO,day,&why));
    TEST(actualFunds(a)==900000&&savedAt(a)==300000&&currentFunds(a)==600000&&payableFunds(a)==600000);
    TEST(currentFunds(goal)==300000&&payableFunds(goal)==0&&actualFunds(goal)==0);
    TEST(savingsDirection(ROWS[0])==1&&reserveChange(ROWS[0])==300000);
    NSMutableDictionary *cost=newRow();cost[@"from"]=a;cost[@"amount"]=@600001;
    TEST(shortfall(nil,cost)!=nil);cost[@"amount"]=@600000;TEST(!shortfall(nil,cost));
    cost[@"from"]=goal;cost[@"amount"]=@1;TEST(shortfall(nil,cost)!=nil);
    TEST(undoSavedEntry(start,Book)&&!ROWS.count&&currentFunds(a)==900000&&!savedAt(a));
    NSDictionary *batch=@{a:@600000,b:@200000};
    TEST(depositSavings(goal,batch,NO,NO,day,&why));
    t=walletTotals(accounts());
    TEST(ROWS.count==2&&!EQ(ROWS[0][@"id"],ROWS[1][@"id"]));
    TEST(t.balance.cents==600000&&t.savings.cents==800000&&t.savings.count==2);
    TEST(payableFunds(a)==300000&&payableFunds(b)==300000&&currentFunds(goal)==800000);
    TEST(actualFunds(a)==900000&&actualFunds(b)==500000&&savedPair(a,goal)==600000);
    TEST(sum(ROWS,nil).out==0&&sum(ROWS,nil).in==0&&budgetSpent(ROWS)==0);
    NSDictionary *allocation=EQ(ROWS[0][@"from"],a)?ROWS[0]:ROWS[1];
    TEST(!shortfall(allocation,nil)&&!savingsConflict(allocation,nil));
    NSDictionary *afterDeposit=Book;
    TEST(!depositSavings(goal,@{a:@600001},YES,NO,day,&why)&&Book==afterDeposit);
    TEST(!depositSavings(goal,@{b:@1},YES,YES,day,&why)&&Book==afterDeposit);
    TEST(depositSavings(goal,@{a:@150000},YES,NO,day,&why)&&payableFunds(a)==450000);
    TEST(actualFunds(a)==900000&&savedAt(a)==450000&&currentFunds(goal)==650000);
    TEST(savingsConflict(allocation,nil)!=nil);
    TEST(undoSavedEntry(afterDeposit,Book)&&payableFunds(a)==300000&&currentFunds(goal)==800000);
    TEST(configureAccount(a,@{@"type":@0},@"9000")&&currentFunds(a)==300000);
    TEST(!configureAccount(a,@{@"type":@0},@"4000"));
    TEST(!configureAccount(a,@{@"type":@2},@"9000")&&!configureAccount(goal,@{@"type":@0},@"8000"));
    TEST(depositSavings(other,@{a:@100000},NO,YES,day,&why));
    TEST(actualFunds(a)==800000&&payableFunds(a)==200000&&currentFunds(other)==100000&&!savedIn(other));
    TEST(depositSavings(other,@{a:@50000},YES,YES,day,&why));
    TEST(actualFunds(a)==850000&&payableFunds(a)==250000&&payableFunds(other)==50000);
    TEST(depositSavings(other,@{a:@100000},NO,NO,day,&why));
    TEST(savedAt(a)==700000&&savedIn(other)==100000&&payableFunds(a)==150000);
    NSData *encoded=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    Book=[NSJSONSerialization JSONObjectWithData:encoded options:0 error:0];
    TEST(validBook(Book)&&actualFunds(a)==850000&&payableFunds(a)==150000);
    t=walletTotals(accounts());
    TEST(t.balance.cents+t.savings.cents==1400000&&sum(ROWS,nil).out==0);
    puts("PASS: split savings and release, protected custody, actual transfers, failed batch, undo, exact payment limit, backup.");
    return 0;
}
static int checkPersonalSetup(void){
    TEST(Demo);Book=blankBook();
    NSDictionary *card=@{@"name":@"测试银行信用卡",@"issuer":@"测试银行",@"aliases":@[@"测试卡"],@"type":@2,@"cents":@30247};
    NSDictionary *service=@{@"name":@"演示信用支付",@"issuer":@"演示信用支付",@"type":@4,@"cents":@8805};
    NSDictionary *seed=@{@"version":@"fixture",@"accounts":@[card,service]};
    TEST(applyDebtSeeds(seed)&&currentFunds(card[@"name"])==-30247&&currentFunds(service[@"name"])==-8805);
    TEST(!ROWS.count&&walletTotals(accounts()).credit.cents==-39052);
    NSDictionary *first=Book;
    TEST(applyDebtSeeds(seed)&&Book==first);
    // Real first-run predicate with a synthetic Personal resource. A
    // customized amount blocks restore, and a successful import consumes
    // the original setup token without reintroducing either default card.
    initialAccounts=seed[@"accounts"];checkPersonalSeed=uneditedPersonalSeed;
    TEST(canRestorePortableBackup());
    NSMutableDictionary *edited=[first mutableCopy];
    NSMutableDictionary *debt=[first[@"debtBases"] mutableCopy];
    debt[card[@"name"]]=@(-11111);edited[@"debtBases"]=debt;Book=edited;
    TEST(!canRestorePortableBackup()&&!restorePortableBackup(blankBook())&&Book==edited);
    Book=first;
    NSMutableDictionary *archived=[blankBook() mutableCopy];
    archived[@"rows"]=@[[newRow() copy]];
    TEST(restorePortableBackup(archived)&&!Book[@"wallet"]&&!Book[@"debtBases"]);
    NSDictionary *restored=Book;
    TEST(applyDebtSeeds(seed)&&Book==restored&&ROWS.count==1);
    initialAccounts=nil;checkPersonalSeed=0;
    Book=blankBook();
    NSDictionary *old=@{@"wallet":@{@"测试卡":@{@"type":@2,@"label":@"信用账户",@"issuer":@"测试银行"},
                                      @"测试银行":@{@"type":@1}},@"balances":@{@"测试卡":@900000,@"测试银行":@80000}};
    TEST(commit(old));
    NSMutableDictionary *purchase=newRow();purchase[@"amount"]=@2500;purchase[@"from"]=@"测试卡";
    TEST(saveRow(purchase,NO));
    NSArray *originalRows=ROWS;
    TEST(applyDebtSeeds(seed)&&originalRows==ROWS&&currentFunds(@"测试卡")==-30247);
    TEST(![accounts() containsObject:card[@"name"]]&&currentFunds(@"测试银行")==80000);
    TEST([Book[@"balances"] isEqual:old[@"balances"]]&&EQ(accountDisplay(@"测试卡"),@"信用账户"));
    NSMutableDictionary *p=newRow();p[@"type"]=@"还款";p[@"amount"]=@5000;p[@"from"]=@"测试银行";p[@"to"]=@"测试卡";
    TEST(saveRow(p,NO)&&currentFunds(@"测试卡")==-25247);
    TEST(applyDebtSeeds(seed)&&currentFunds(@"测试卡")==-25247);
    TEST(setAccountRemoved(@"测试卡",YES)&&applyDebtSeeds(seed)&&accountRemoved(@"测试卡"));
    Book=blankBook();
    TEST(configureAccount(card[@"name"],card,@"321")&&applyDebtSeeds(seed)&&currentFunds(card[@"name"])==-32100);
    Book=blankBook();
    TEST(configureAccount(@"甲",@{@"type":@2,@"issuer":@"测试银行"},@""));
    TEST(configureAccount(@"乙",@{@"type":@2,@"issuer":@"测试银行"},@""));
    TEST(!applyDebtSeeds(seed)&&!knownAccount(@"甲")&&!knownAccount(@"乙")&&![accounts() containsObject:card[@"name"]]);
    TEST(currentFunds(service[@"name"])==-8805);
    puts("PASS: optional private balances, existing aliases, prior movements, no duplicate or ambiguous match, no repeated initialization.");
    return 0;
}
static int checkWalletChanges(void){
    TEST(Demo);Book=blankBook();
    NSString *a=@"卡一",*b=@"收款账户";
    // A b24 limit is not a receivable or a debt.
    NSDictionary *legacy=@{@"wallet":@{a:@{@"type":@2,@"label":@"生活卡"}},@"balances":@{a:@500000},@"account":a};
    TEST(commit(legacy)&&!knownAccount(a)&&currentFunds(a)==0&&walletTotals(accounts()).credit.missing==1);
    TEST(EQ(creditReminderDate(@"2028-03-02",3),@"2028-02-28"));
    TEST(EQ(creditReminderDate(@"2027-01-01",3),@"2026-12-29"));
    TEST(EQ(upcomingDueDate(@"2027-02-12",31),@"2027-02-28"));
    TEST(EQ(upcomingDueDate(@"2027-12-20",5),@"2028-01-05"));
    TEST(!creditReminderDate(@"2027-02-30",3).length);
    NSDictionary *bill=@{@"day":@5,@"due":@"2027-01-02",@"notify":@YES,@"id":@"s1",@"amount":@50000,@"since":@"2026-12-03"};
    NSDictionary *spec=@{@"type":@2,@"label":@"生活卡",@"statement":bill};
    TEST(configureAccount(a,spec,@"800")&&configureAccount(b,@{@"type":@1},@"1200"));
    TEST(N(Book[@"balances"][a])==500000&&currentFunds(a)==-80000&&[fundText(a) hasPrefix:@"−"]);
    TEST(creditReminderNeeded(a,bill)&&outstandingCredit(a,bill)==50000);
    NSMutableDictionary *expense=newRow();expense[@"from"]=a;expense[@"amount"]=@7500;
    expense[@"date"]=@"2026-12-12 12:00:00";expense[@"accountUse"]=@99;
    NSDictionary *start=Book;
    TEST(!shortfall(nil,expense)&&saveRow(expense,NO)&&currentFunds(a)==-87500);
    TEST(outstandingCredit(a,bill)==50000&&budgetSpent(ROWS)==7500);
    TEST(undoSavedEntry(start,Book)&&currentFunds(a)==-80000&&ROWS.count==0);
    TEST(saveRow(expense,NO));
    NSDictionary *pre=Book;
    NSMutableDictionary *payment=newRow();
    payment[@"type"]=@"还款";payment[@"date"]=@"2026-12-25 12:00:00";
    payment[@"amount"]=@30000;payment[@"from"]=b;payment[@"to"]=a;
    linkPayment(payment,nil);
    TEST(saveRow(payment,NO)&&currentFunds(a)==-57500&&currentFunds(b)==90000);
    TEST(outstandingCredit(a,bill)==20000&&budgetSpent(ROWS)==7500);
    NSDictionary *post=Book;
    TEST(undoSavedEntry(pre,post)&&currentFunds(a)==-87500&&currentFunds(b)==120000);
    TEST(!undoSavedEntry(pre,post)&&outstandingCredit(a,bill)==50000);
    payment[@"amount"]=@50000;
    TEST(saveRow(payment,NO)&&!creditReminderNeeded(a,bill)&&outstandingCredit(a,bill)==0);
    NSDictionary *beforeEdit=Book;
    payment[@"amount"]=@20000;
    TEST(saveRow(payment,NO)&&outstandingCredit(a,bill)==30000);
    TEST(undoSavedEntry(beforeEdit,Book)&&!outstandingCredit(a,bill));
    // The editable dictionary still holds 200.00 after undo restored
    // 500.00. A stale delete must not archive an unintended amount.
    NSDictionary *afterUndo=Book;
    TEST(!saveRow(payment,YES)&&Book==afterUndo);
    NSDictionary *currentPayment=catalog()[@"byId"][payment[@"id"]];
    TEST(CENTS(currentPayment)==50000&&saveRow(currentPayment,YES)&&creditReminderNeeded(a,bill));
    TEST(CENTS(trashRows().firstObject)==50000);
    NSArray *snapshot=ROWS;
    TEST(EQ(recentAccount(@"支出",expense[@"category"],@""),a));
    NSMutableArray *ordered=[accounts() mutableCopy];
    [ordered removeObject:a];[ordered insertObject:a atIndex:1];
    TEST(commit(@{@"cardOrder":ordered})&&[accounts() isEqual:ordered]);
    NSDictionary *unchanged=Book;
    ReadError=@"暂停写入";
    TEST(!setAccountRemoved(a,YES)&&Book==unchanged&&!accountRemoved(a));
    ReadError=nil;
    TEST(setAccountRemoved(a,YES)&&!setAccountRemoved(a,YES));
    TEST(![accounts() containsObject:a]&&[allAccountKeys() containsObject:a]&&!text(Book[@"account"]).length);
    TEST(![repaymentAccounts(YES,b) containsObject:a]&&!soleCreditAccount().length);
    TEST(!EQ(recentAccount(@"支出",expense[@"category"],@""),a)&&!creditReminderNeeded(a,bill));
    TEST(ROWS==snapshot&&walletTotals(accounts()).credit.count==0&&currentFunds(a)==-87500);
    TEST(!configureAccount(a,@{@"type":@1},@"1"));
    NSData *raw=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    Book=[NSJSONSerialization JSONObjectWithData:raw options:0 error:0];
    TEST(validBook(Book)&&accountRemoved(a)&&!undoSavedEntry(pre,post));
    TEST(setAccountRemoved(a,NO)&&[accounts() containsObject:a]&&[ROWS isEqual:snapshot]);
    TEST([accounts() isEqual:ordered]);
    TEST(EQ(accountDisplay(a),@"生活卡")&&currentFunds(a)==-87500&&creditReminderNeeded(a,creditStatement(a)));
    for(NSString *key in accounts())TEST(setAccountRemoved(key,YES));
    TEST(!accounts().count&&EQ(recentAccount(@"支出",@"餐饮",@""),@"")&&[ROWS isEqual:snapshot]);
    TEST(setAccountRemoved(a,NO)&&accounts().count==1);
    Book=blankBook();
    NSMutableDictionary *x=newRow(),*y=newRow(),*z=newRow();
    x[@"category"]=@"通勤";x[@"amount"]=@700;x[@"date"]=@"2026-05-20 13:01:00";x[@"flag"]=@"不计预算";
    y[@"category"]=@"买菜";y[@"amount"]=@900;y[@"date"]=@"2026-05-21 13:01:00";y[@"flag"]=@"不计收支";
    z[@"category"]=@"通勤";z[@"amount"]=@500;z[@"date"]=@"2026-05-05 12:01:00";
    TEST(saveRow(x,NO)&&saveRow(y,NO)&&EQ(groupNames(NO).firstObject,@"买菜"));
    NSDictionary *old=Book;
    TEST(saveRow(z,NO)&&EQ(groupNames(NO).firstObject,@"通勤"));
    TEST(budgetSpent(ROWS)==1400&&sum(ROWS,nil).out==1200);
    TEST(undoSavedEntry(old,Book)&&EQ(groupNames(NO).firstObject,@"买菜")&&budgetSpent(ROWS)==900);
    NSMutableDictionary *refund=newRow();refund[@"type"]=@"退款";refund[@"ref"]=y[@"id"];refund[@"amount"]=@210;
    TEST(saveRow(refund,NO)&&budgetSpent(ROWS)==690);
    TEST(commit(@{@"fixedOrder":@YES})&&EQ(groupNames(NO).firstObject,@"餐饮"));
    puts("PASS: legacy limits, negative debt, cycle dates, alerts, undo/edit, safe removal/restore, budget and frequency.");
    return 0;
}
static int checkRepayment(void){
  Book=blankBook();
  TEST(!soleCreditAccount().length);
  TEST(configureAccount(@"招商银行信用卡",@{@"type":@2,@"label":@"招行信用卡"},@"900"));
  TEST(configureAccount(@"储蓄卡",@{@"type":@1},@"500"));
  TEST(commit(@{@"account":@"储蓄卡"}));
  NSMutableDictionary *item=newRow(),*drafts=[NSMutableDictionary new];
  BOOL picked=NO;
  TEST(entrySwitch(item,drafts,@"还款",@"",&picked));
  TEST(EQ(item[@"from"],@"储蓄卡")&&EQ(item[@"to"],@"招商银行信用卡"));
  TEST(EQ(rowAccounts(item),@"储蓄卡 → 招行信用卡"));
  TEST(!text(item[@"category"]).length&&!text(item[@"sub"]).length);
  TEST(configureAccount(@"花呗",@{@"type":@4},@"250"));
  TEST(!soleCreditAccount().length);
  TEST(commit(@{@"account":@"花呗"}));
  NSMutableDictionary *fresh=newRow(),*state=[NSMutableDictionary new];
  fresh[@"from"]=@"花呗";picked=YES;
  TEST(entrySwitch(fresh,state,@"还款",@"",&picked));
  TEST(EQ(fresh[@"to"],@"花呗")&&!text(fresh[@"from"]).length);
  TEST(entrySwitch(fresh,state,@"支出",@"餐饮",&picked)&&picked&&EQ(fresh[@"from"],@"花呗"));
  prepareRepayment(item,@"",@"");
  TEST(!text(item[@"to"]).length&&!text(item[@"from"]).length);
  prepareRepayment(item,@"招商银行信用卡",@"");
  TEST(!text(item[@"from"]).length&&EQ(item[@"to"],@"招商银行信用卡"));
  NSArray *payers=repaymentAccounts(NO,item[@"to"]),*targets=repaymentAccounts(YES,@"储蓄卡");
  TEST(![payers containsObject:item[@"to"]]&&!creditType(accountKind(payers.firstObject)));
  TEST(![targets containsObject:@"储蓄卡"]&&creditType(accountKind(targets.firstObject)));
  TEST([targets containsObject:@"花呗"]&&[targets containsObject:@"招商银行信用卡"]);
  NSDictionary *snapshot=Book;
  entryChooseAccount(item,@"from",@"储蓄卡");picked=YES;
  item[@"fee"]=@15;item[@"amount"]=@2000;
  TEST(entrySwitch(item,drafts,@"转账",@"",&picked)&&N(item[@"fee"])==15);
  entryChooseAccount(item,@"to",@"现金");item[@"fee"]=@0;
  TEST(entrySwitch(item,drafts,@"还款",@"",&picked));
  TEST(EQ(item[@"to"],@"招商银行信用卡")&&N(item[@"fee"])==15);
  TEST(entrySwitch(item,drafts,@"转账",@"",&picked));
  TEST(EQ(item[@"to"],@"现金")&&!N(item[@"fee"]));
  TEST(Book==snapshot&&!ROWS.count);
  TEST(entrySwitch(item,drafts,@"还款",@"",&picked)&&saveRow(item,NO));
  TEST(currentFunds(@"储蓄卡")==48000&&currentFunds(@"招商银行信用卡")==-88015);
  TEST(sum(ROWS,nil).out==15&&!sum(ROWS,nil).in);
  TEST(saveRow(item,YES)&&currentFunds(@"储蓄卡")==50000&&currentFunds(@"招商银行信用卡")==-90000);
  puts("PASS: repayment shortcuts, eligible accounts, isolated drafts, fees and reversal.");
  return 0;
}
static int checkAnnualReports(void){
    Book=blankBook();Hidden=NO;
    NSMutableArray *entries=[NSMutableArray new];
    void (^add)(NSString *,NSString *,NSString *,NSInteger,NSInteger,NSString *)=
      ^(NSString *date,NSString *type,NSString *category,NSInteger value,NSInteger fee,NSString *flag){
        NSMutableDictionary *r=newRow();
        r[@"type"]=type;r[@"category"]=category;r[@"date"]=date;r[@"amount"]=@(value);
        r[@"fee"]=@(fee);r[@"flag"]=flag;
        [entries addObject:[r copy]];
    };
    add(@"2023-12-31 23:59:59",@"收入",@"外快",600,0,@"");
    add(@"2023-12-31 22:05:12",@"支出",@"餐饮",810,0,@"");
    for(int i=0;i<13;i++)add(@"2024-01-01 00:00:00",@"收入",@"外快",100,0,@"");
    add(@"2024-02-29 09:00:15",@"收入",@"外快",410,0,@"");
    add(@"2024-12-31 23:59:59",@"收入",@"外快",235,0,@"");
    add(@"2024-12-31 23:59:59",@"收入",@"外快",9999,0,@"不计收支");
    add(@"2024-03-20 08:42:11",@"支出",@"餐饮",1350,0,@"");
    add(@"2024-01-13 14:00:00",@"退款",@"餐饮",330,0,@"");
    add(@"2024-02-14 18:00:00",@"支出",@"购物",820,0,@"不计收支");
    add(@"2024-03-02 17:20:11",@"转账",@"",80000,50,@"");
    add(@"2024-05-02 17:20:11",@"还款",@"",50000,25,@"");
    add(@"2025-01-01 00:00:00",@"收入",@"外快",300,0,@"");
    for(int i=0;i<10;i++)add(F(@"2024-%02d-10 12:37:59",i+1),@"收入",F(@"其他分组%d",i),i+1,0,@"");
    TEST(EQ(previousPeriod(@"2024-01"),@"2023-12")&&EQ(previousPeriod(@"2024"),@"2023"));
    TEST(EQ(reportMonthInYear(@"2024-02",2023),@"2023-02"));
    for(int sorted=0;sorted<=1;sorted++){
        TEST(commit(@{@"rows":sorted?sortedRows(entries):[entries copy]}));
        TEST(([reportYears(@"2024-11",@"2026-02") isEqual:@[@"2026",@"2025",@"2024",@"2023"]]));
        NSDictionary *out=annualReport(@"2024-01",NO),*income=annualReport(@"2024-09",YES);
        TEST(N(out[@"expense"])==1095&&N(income[@"income"])==2000);
        TEST(N(out[@"net"])==1095&&N(income[@"net"])==2000&&N(out[@"income"])==2000);
        TEST(N(out[@"series"][@"01"])==-330&&N(out[@"series"][@"03"])==1400);
        TEST(N(out[@"groups"][@"餐饮"][@"v"])==1020);
        NSDictionary *month=reportData(rowsFor(@"2024-01"),YES);
        NSArray *parts=reportSlices(income);
        NSDictionary *yearGroup=reportSection(income,@"外快");
        NSDictionary *monthGroup=reportSection(month,@"外快");
        TEST([monthGroup[@"rows"] count]==13&&N(monthGroup[@"v"])==1300);
        TEST([yearGroup[@"rows"] count]==15&&N(yearGroup[@"v"])==1945);
        TEST(N(yearGroup[@"series"][@"02"])==410&&N(yearGroup[@"series"][@"12"])==235);
        TEST(!reportSection(income,nil));
        for(NSDictionary *g in parts){
            NSDictionary *section=reportSection(income,g[@"name"]);
            long total=0;
            for(NSString *k in section[@"series"])total+=N(section[@"series"][k]);
            TEST(section==g&&N(section[@"v"])==total&&sum(section[@"rows"],nil).in==total);
        }
        TEST(parts.count==11&&[reportSection(income,@"其他分组0")[@"rows"] count]==1);
        NSDictionary *emptyYear=annualReport(@"2022-12",YES);
        TEST(![emptyYear[@"rows"] count]&&!N(reportSection(emptyYear,@"外快")[@"v"]));
        Totals t=sum(rowsFor(@"2024"),nil);
        RZPeriodChange diff=periodChange(@"2024",t,YES);
        TEST(diff.available&&diff.in==1400&&diff.out==285);
        RZPeriodChange jan=periodChange(@"2024-01",sum(rowsFor(@"2024-01"),nil),YES);
        TEST(jan.available&&jan.in==701&&jan.out==-1140);
        TEST(!periodChange(@"2023",t,YES).available&&!periodChange(@"2024",t,NO).available);
        TEST(EQ(differenceText(-1140),@"¥11.40")&&EQ(differenceText(1400),@"¥14")&&EQ(differenceText(0),@"持平"));
        Hidden=YES;
        TEST(!periodChange(@"2024",t,YES).available&&!differenceText(123).length);
        TEST(EQ(money(N(yearGroup[@"v"])),@"¥ ••••"));Hidden=NO;
    }
    Book=blankBook();
    puts("PASS: annual vs monthly category totals beyond 12 rows, leap day, year boundaries, individual series, refunds, fees, period deltas and masking.");
    return 0;
}
static int checkLookupIndexes(void){
    Book=blankBook();
    NSMutableArray *rows=[NSMutableArray new];
    NSArray *dates=@[@"2026-11-01 00:00:00",@"2026-11-01 00:00:00",@"2026-12-01 00:00:00",
                     @"2026-12-03 23:59:59",@"2027-01-01 11:12:13",@"2026-12-01 00:00:00"];
    for(int j=0;j<96;j++){
        NSMutableDictionary *r=newRow();
        r[@"date"]=dates[j%6];r[@"from"]=j%2?@"现金":@"卡";r[@"amount"]=@(100+j);
        if(j%4==1){r[@"type"]=@"转账";r[@"to"]=@"卡";r[@"fee"]=@2;}
        if(j%4==2){r[@"type"]=@"还款";r[@"to"]=@"卡";}
        if(j%4==3)r[@"type"]=@"收入";
        [rows addObject:r];
    }
    for(int ordered=0;ordered<2;ordered++){
        TEST(commit(@{@"rows":ordered?sortedRows(rows):[rows copy]}));
        TEST(descendingDates(ROWS)==ordered);
        for(NSString *match in @[@"2026-10",@"2026-11",@"2026-11-01",@"2026-11-30",@"2026-12",@"2026-12-01",
                                  @"2026-12-03",@"2026-12-04",@"2027-01-01",@"2027-01",@"2027-02",@"2027"]){
            NSMutableArray *slow=[NSMutableArray new];
            for(NSDictionary *r in ROWS)if([r[@"date"] hasPrefix:match])[slow addObject:r];
            TEST([slow isEqual:rowsFor(match)]);
        }
        for(NSString *name in @[@"卡",@"现金",@"空账户"]){
            NSMutableArray *slow=[NSMutableArray new];
            for(NSDictionary *r in ROWS)if(EQ(r[@"from"],name)||EQ(r[@"to"],name))[slow addObject:r];
            TEST([slow isEqual:rowsForAccount(name)]);
        }
        TEST([catalog()[@"names"] isEqual:accountIndex()[@"names"]]);
        TEST([catalog()[@"flows"] isEqual:accountIndex()[@"flows"]]);
        NSArray *a=monthWindow(@[@"2026-11",@"2026-12"],NO);
        NSArray *b=monthWindow(@[@"2026-12",@"2027-01"],NO);
        TEST(a[1]==b[0]&&[a[0] isEqual:reportData(rowsFor(@"2026-11"),NO)]);
        NSArray *income=monthWindow(@[@"2026-12"],YES);
        TEST([income[0] isEqual:reportData(rowsFor(@"2026-12"),YES)]);
    }
    NSDictionary *before=Book;
    NSMutableDictionary *add=newRow();add[@"date"]=@"2027-03-09 18:00:00";add[@"from"]=@"新账户";add[@"amount"]=@123;
    TEST(!rowsFor(@"2027-03").count&&!rowsForAccount(@"新账户").count);
    TEST(saveRow(add,NO)&&rowsFor(@"2027-03-09").count==1&&rowsForAccount(@"新账户").count==1);
    TEST(N(monthWindow(@[@"2027-03"],NO)[0][@"net"])==123);
    TEST(undoSavedEntry(before,Book)&&!rowsFor(@"2027-03").count&&!rowsForAccount(@"新账户").count);
    TEST(!N(monthWindow(@[@"2027-03"],NO)[0][@"net"]));
    Hidden=NO;
    TEST(EQ(calendarFigure(2650,NO),@"−26.50")&&EQ(calendarFigure(1900,YES),@"+19"));
    TEST(EQ(calendarFigure(-300,NO),@"退3")&&EQ(calendarFigure(1230000,YES),@"+1.2万"));
    Hidden=YES;TEST(EQ(calendarFigure(9900,YES),@"•••")&&EQ(calendarFigure(123,NO),@"•••"));Hidden=NO;
    puts("PASS: sorted and legacy date lookups, equal times, refunds, overlapping months, account history, cache invalidation and privacy.");
    return 0;
}
static int checkDueDay(void){
    Book=blankBook();
    NSString *day=@"2026-12-19",*now=@"2026-12-19 08:23:11",*card=@"信用测试",*other=@"测试白条",*payer=@"可用卡";
    NSDictionary *bill=@{@"due":day,@"amount":@26000,@"id":@"cycle-A",@"since":@"2026-12-02",@"notify":@NO};
    NSDictionary *first=@{@"type":@2,@"statement":bill};
    NSDictionary *second=@{@"type":@4,@"statement":@{@"due":day}};
    TEST(configureAccount(card,first,@"430")&&configureAccount(other,second,@"25"));
    TEST(configureAccount(payer,@{@"type":@1},@"300")&&configureAccount(@"小额",@{@"type":@1},@"8"));
    TEST(configureAccount(@"未填",@{@"type":@1},@""));
    TEST(todayCreditKeys(day).count==2&&shouldPresentCredit(day,0));
    TEST(!shouldPresentCredit(day,civilDay(day))&&!shouldPresentCredit(@"2026-12-18",0));
    TEST(!shouldPresentCredit(@"2026-12-27",0)&&!shouldPresentCredit(@"2027-01-19",0));
    TEST(setAccountRemoved(other,YES)&&todayCreditKeys(day).count==1&&setAccountRemoved(other,NO));
    NSDictionary *baseline=Book;
    TEST(postDuePayment(Book,day,card,@"小额",26000,now,NULL)&&postDuePayment(Book,day,card,@"未填",100,now,NULL));
    TEST(postDuePayment(Book,day,card,payer,26001,now,NULL)&&postDuePayment(Book,day,card,other,100,now,NULL));
    TEST(postDuePayment(Book,day,card,payer,100,@"2026-12-20 00:00:00",NULL)&&postDuePayment(Book,day,other,payer,0,now,NULL));
    TEST(baseline==Book&&!ROWS.count&&currentFunds(payer)==30000);
    NSString *posted=nil;
    TEST(!postDuePayment(baseline,day,card,payer,6000,now,&posted)&&EQ(posted,ROWS.firstObject[@"id"]));
    TEST(EQ(ROWS.firstObject[@"date"],now)&&EQ(ROWS.firstObject[@"statementID"],bill[@"id"]));
    TEST(creditDueOn(card,day)&&outstandingCredit(card,bill)==20000);
    TEST(postDuePayment(baseline,day,card,payer,6000,now,NULL)&&ROWS.count==1);
    TEST(!postDuePayment(Book,day,card,payer,20000,now,NULL));
    TEST(!creditDueOn(card,day)&&currentFunds(payer)==4000&&currentFunds(card)==-17000);
    TEST(!outstandingCredit(card,bill)&&cardPayments(card).count==2&&todayCreditKeys(day).count==1);
    TEST(!sum(ROWS,nil).out&&!sum(ROWS,nil).in&&!budgetSpent(ROWS));
    TEST(postDuePayment(Book,day,card,payer,1,now,NULL)&&ROWS.count==2);
    NSDictionary *prior=Book;
    TEST(!postDuePayment(prior,day,other,payer,2500,now,NULL)&&currentFunds(payer)==1500);
    TEST(!todayCreditKeys(day).count&&paymentOnDay(other,day));
    TEST(undoSavedEntry(prior,Book)&&creditDueOn(other,day)&&currentFunds(payer)==4000);
    TEST(currentFunds(card)==-17000&&cardPayments(card).count==2);
    puts("PASS: due-day only, once per day, multi-card, unknown amount, insufficient funds, partial and full repayment, duplicate/stale protection, undo.");
    return 0;
}
// Exercise the exact picker lifecycle without UIKit or the user's library.
@interface TestPhotoBatch:RZPhotoSelection
- (void)deliverFixture;
@end
@implementation TestPhotoBatch
- (void)deliverFixture{[ready addObjectsFromArray:results];[self finishSelection:YES];}
@end
static int checkPickerDismissal(void){
    TestPhotoBatch *photos=[TestPhotoBatch new];
    NSObject *one=[NSObject new],*two=[NSObject new],*three=[NSObject new];
    __block NSUInteger calls=0;__block NSArray *batch=nil;
    RZPicturesChosen done=^(NSArray *items){calls++;batch=items;};
    // Swipe-down without picker completion, followed by a late callback.
    TEST([photos beginPicker:one done:done]&&photos.busy&&![photos beginPicker:two done:done]);
    TEST(![photos beginLoadingAfterDismissal:one]&&!photos.busy&&!calls);
    TEST([photos beginPicker:two done:done]&&![photos receive:@[@"stale"] fromPicker:one]);
    TEST(![photos beginLoadingAfterDismissal:one]&&photos.busy);
    // Explicit cancellation can also arrive after UIKit has closed the sheet.
    TEST([photos receive:@[] fromPicker:two]&&!photos.busy&&![photos beginLoadingAfterDismissal:two]);
    TEST(!photos.busy&&!calls&&[photos beginPicker:three done:done]);
    NSArray *selection=@[@"a",@"b"];
    TEST([photos receive:selection fromPicker:three]&&![photos receive:selection fromPicker:three]);
    TEST([photos beginLoadingAfterDismissal:three]&&photos.busy);
    // The dismissal delegate and completion are allowed to race.
    TEST(![photos beginLoadingAfterDismissal:three]&&photos.busy);
    [photos deliverFixture];
    TEST(calls==1&&[batch isEqual:selection]&&!photos.busy);
    TEST([photos beginPicker:one done:done]&&[photos receive:selection fromPicker:one]);
    TEST([photos beginLoadingAfterDismissal:one]);
    [photos finishSelection:NO]; // provider error
    TEST(!photos.busy&&calls==1&&[photos beginPicker:two done:done]);
    TEST(![photos beginLoadingAfterDismissal:two]&&!photos.busy);
    puts("Picker PASS: swipe-dismiss, delayed cancel, duplicate callbacks, selected batch, error and immediate retry");
    return 0;
}
static int checkCaptureReplacement(void){
    Book=blankBook();NSDictionary *snapshot=Book;
    NSString *now=@"2026-01-01 09:30:20";
    NSDictionary *rate=fxParse(@"7.25",now);
    NSMutableDictionary *item=freshEntry(@"餐饮"),*same=item;
    item[@"tags"]=@"记录";item[@"flag"]=@"不计预算";
    RZEntryAmount *input=[RZEntryAmount new];
    [input pressKey:@"9"];[input pressKey:@"+"];[input pressKey:@"6"];
    NSDictionary *voice=voiceDraftInUnit(@"花了十三美元",now,@"USD",rate);
    NSDictionary *ocr=ocrDraftInUnit(@"实付金额：$12.38",now,@"USD",rate);
    NSDictionary *yuan=voiceDraftInUnit(@"微信买咖啡花了十三块",now,@"CNY",nil);
    TEST(voice&&ocr&&yuan);
    for(NSDictionary *draft in @[voice,ocr,yuan,ocr,voice]){
        TEST(entryCanCapture(NO,nil,item)&&replaceCapturedDraft(item,input,draft));
        TEST(item==same&&entryCanCapture(NO,nil,item)&&Book==snapshot);
        TEST(EQ(item[@"id"],draft[@"id"])&&EQ(item[@"type"],draft[@"type"])&&EQ(item[@"note"],draft[@"note"]));
        TEST(EQ(item[@"tags"],@"记录")&&EQ(item[@"flag"],@"不计预算"));
        TEST(!input->op&&!input->accumulator&&[input result]==CENTS(draft));
        if(draft==yuan)TEST(!item[@"currency"]&&!item[@"fxRate"]&&!item[@"originalAmount"]);
        else TEST(EQ(item[@"currency"],@"USD")&&item[@"fxRate"]==rate);
    }
    NSDictionary *before=[item copy];
    TEST(!replaceCapturedDraft(item,input,nil)&&[item isEqual:before]&&[input result]==1300);
    TEST(!entryCanCapture(YES,nil,item)&&!entryCanCapture(NO,nil,@{@"ref":@"paid"}));
    NSDictionary *suggestion=@{@"remaining":@500};
    item=freshEntry(@"餐饮");item[@"type"]=@"还款";
    TEST(!entryCanCapture(NO,suggestion,item));
    BOOL picked=NO;
    TEST(entrySwitch(item,[NSMutableDictionary new],@"支出",@"餐饮",&picked));
    suggestion=nil;
    TEST(entryCanCapture(NO,suggestion,item)&&Book==snapshot&&!ROWS.count);
    puts("Capture draft PASS: repeated voice/OCR in one editor, FX and CNY, reset arithmetic, protected drafts, cleared repayment and no write");
    return 0;
}
static int checkAmountPad(void){
    NSDictionary *snapshot=Book;
    TEST(([entryAmountKeys() isEqual:@[@"1",@"2",@"3",@"删除",@"4",@"5",@"6",@"+",
                                      @"7",@"8",@"9",@"−",@".",@"0",@"00",@"完成"]]));
    RZEntryAmount *input=[RZEntryAmount new];
    TEST(EQ([input actionTitle],@"完成")&&!input->op&&[input result]==0);
    for(NSString *key in @[@"1",@"2",@".",@"3",@"+",@"0",@".",@"0",@"5"])TEST(![input pressKey:key]);
    TEST(EQ([input actionTitle],@"=")&&input->accumulator==1230&&[input result]==1235);
    TEST(![input pressKey:@"="]&&EQ(input->digits,@"12.35")&&!input->op&&!input->accumulator);
    TEST(EQ([input actionTitle],@"完成")&&snapshot==Book);
    for(NSString *key in @[@"−",@"2",@".",@"4",@"5",@"="])TEST(![input pressKey:key]);
    TEST(EQ(input->digits,@"9.90")&&[input result]==990);
    // Typing a digit after equals starts a new figure. Replacing an
    // operator does not repeat the previous operand.
    for(NSString *key in @[@"2",@"00",@"+",@"−",@"5",@"+",@"1",@"="])TEST(![input pressKey:key]);
    TEST([input result]==19600&&EQ(input->digits,@"196.00"));
    for(NSString *key in @[@"−",@"1",@"删除",@"删除"])TEST(![input pressKey:key]);
    TEST(!input->op&&[input result]==19600&&EQ([input actionTitle],@"完成"));
    for(NSString *key in @[@"+",@"1",@"9",@".",@"3"])TEST(![input pressKey:key]);
    // Long delete and its VoiceOver action send the same clear command.
    TEST(![input pressKey:@"清空"]&&!input->digits.length&&!input->op&&!input->accumulator);
    TEST(EQ([input actionTitle],@"完成")&&![input result]);
    for(NSString *key in @[@".",@"0",@"1",@"−",@".",@"0",@"2"])TEST(![input pressKey:key]);
    TEST([input pressKey:@"="]&&input->op&&EQ(input->digits,@"0.02")&&input->accumulator==1);
    TEST(![input pressKey:@"删除"]&&![input pressKey:@"1"]&&![input pressKey:@"="]&&[input result]==0);
    input->digits=@"9999999999.99";
    TEST(![input pressKey:@"+"]&&![input pressKey:@"1"]&&[input pressKey:@"="]&&input->op);
    TEST(![input pressKey:@"清空"]&&!input->accumulator&&!input->op);
    for(NSString *key in @[@"00",@".",@".",@"3",@"0",@"9",@"+",@".",@"7",@"="])TEST(![input pressKey:key]);
    TEST(EQ(input->digits,@"1.00")&&[input result]==100&&Book==snapshot);
    TEST(EQ(recordNote(@{@"note":@"  午餐\n\tApple One  续费\r\n"}),@"午餐 Apple One 续费"));
    TEST(!recordNote(@{@"note":@" \n "}).length&&!recordNote(@{}).length);
    TEST(EQ(appendAmountDigit(@"1.23",@"0"),@"1.23")&&EQ(appendAmountDigit(@"0",@"00"),@"0"));
    puts("Amount pad PASS: 16 keys, exact cents, chaining, equals without save, long clear, negative and overflow correction, one-line notes");
    return 0;
}
static int checkDrafts(void){
  NSString *browse=Day;
  for(NSString *past in @[@"2001-12-26",@"1998-02-01",@"2099-10-31"]){
    Day=past;
    NSString *before=stamp([NSDate date]);
    NSMutableDictionary *fresh=freshEntry(@"餐饮");
    NSString *after=stamp([NSDate date]),*date=fresh[@"date"];
    TEST([date compare:before]>=0&&[date compare:after]<=0&&EQ(Day,past));
    TEST(![date hasPrefix:past]&&EQ(fresh[@"category"],@"餐饮"));
    NSString *manual=entryTimestamp(date,F(@"%@ 00:00:00",past),NO);
    TEST([manual hasPrefix:past]&&EQ(piece(manual,11,8),piece(date,11,8)));
  }
  Day=browse;
  Book=blankBook();
  TEST(Demo&&configureAccount(@"甲",@{@"type":@0},@"100.00"));
  TEST(configureAccount(@"乙",@{@"type":@0},@"20.00"));
  TEST(configureAccount(@"丙",@{@"type":@1},@"15.00"));
  TEST(commit(@{@"cardOrder":@[@"甲",@"丙",@"乙"]}));
  NSMutableDictionary *r=newRow();
  [r addEntriesFromDictionary:@{@"type":@"转账",@"from":@"甲",@"to":@"乙",@"category":@"内部调拨",@"sub":@"原细项",
        @"fee":@40,@"coupon":@10,@"amount":@3000,@"date":@"2025-06-12 08:31:57",
        @"note":@"原备注",@"tags":@"原标签",@"origin":@"qianji",@"source":@{@"账户2":@"乙"},@"extra":@{@"币种":@"CNY"}}];
  TEST(saveRow(r,NO));
  NSDictionary *snapshot=Book,*prior=ROWS.firstObject;
  NSMutableDictionary *draft=[prior mutableCopy],*state=[NSMutableDictionary new];
  BOOL picked=NO;
  for(int i=0;i<15;i++){
    TEST(entrySwitch(draft,state,@"支出",@"餐饮",&picked));
    TEST(![draft[@"to"] length]&&!N(draft[@"fee"]));
    if(!i){
       draft[@"sub"]=@"午餐";draft[@"coupon"]=@88;
       entryChooseAccount(draft,@"from",@"丙");picked=YES;
    }
    TEST(picked&&EQ(draft[@"sub"],@"午餐")&&N(draft[@"coupon"])==88&&EQ(draft[@"from"],@"丙"));
    TEST(entrySwitch(draft,state,@"收入",@"工资",&picked));
    TEST(!picked&&!N(draft[@"coupon"])&&!N(draft[@"fee"])&&!text(draft[@"to"]).length);
    TEST(entrySwitch(draft,state,@"转账",@"",&picked));
    TEST([draft isEqual:prior]&&EQ(draft[@"to"],@"乙")&&!picked);
    TEST(!shortfall(prior,draft));
  }
  TEST(Book==snapshot&&[r isEqual:prior]&&currentFunds(@"甲")==7000&&currentFunds(@"乙")==4970);
  // Screen positions stay fixed. The incoming account is always the one
  // the single arrow points at, including after a redraw or tab switch.
  BOOL upward=NO;
  NSMutableDictionary *reversed=[prior mutableCopy];reversed[@"from"]=@"乙";reversed[@"to"]=@"甲";
  for(int i=0;i<30;i++){
    TEST(entryReverseTransfer(draft,&upward)&&upward&&[draft isEqual:reversed]);
    TEST(EQ(entryTransferKey(0,upward),@"to")&&EQ(entryTransferKey(1,upward),@"from"));
    TEST(EQ(draft[entryTransferKey(0,upward)],@"甲")&&EQ(draft[entryTransferKey(1,upward)],@"乙"));
    TEST(shortfall(prior,draft)!=nil);
    TEST(entryReverseTransfer(draft,&upward)&&!upward&&[draft isEqual:prior]);
    TEST(EQ(draft[entryTransferKey(0,upward)],@"甲")&&EQ(draft[entryTransferKey(1,upward)],@"乙"));
  }
  TEST(entryReverseTransfer(draft,&upward));picked=YES;
  TEST(entrySwitch(draft,state,@"收入",@"工资",&picked));
  TEST(!entryReverseTransfer(draft,&upward)&&upward);
  TEST(entrySwitch(draft,state,@"转账",@"",&picked)&&picked&&[draft isEqual:reversed]);
  TEST(EQ(draft[entryTransferKey(0,upward)],@"甲")&&EQ(draft[entryTransferKey(1,upward)],@"乙"));
  entryChooseAccount(draft,entryTransferKey(0,upward),@"丙");
  TEST(EQ(draft[@"to"],@"丙")&&EQ(draft[@"from"],@"乙"));
  entryChooseAccount(draft,entryTransferKey(0,upward),@"甲");
  TEST(entryReverseTransfer(draft,&upward)&&[draft isEqual:prior]);
  TEST(Book==snapshot&&[r isEqual:prior]&&currentFunds(@"甲")==7000&&currentFunds(@"乙")==4970);
  // A deliberate same-end selection swaps the ends once. Preserve the
  // resulting pair and the repayment subtype even across multiple tabs.
  entryChooseAccount(draft,@"to",@"甲");picked=YES;
  TEST(EQ(draft[@"from"],@"乙")&&EQ(draft[@"to"],@"甲"));
  TEST(entrySwitch(draft,state,@"还款",@"",&picked));
  TEST(entrySwitch(draft,state,@"收入",@"工资",&picked));
  draft[@"note"]=@"更新备注";draft[@"date"]=entryTimestamp(draft[@"date"],@"2026-01-01 00:00:00",NO);
  TEST(entrySwitch(draft,state,@"还款",@"",&picked));
  TEST(picked&&EQ(draft[@"type"],@"还款")&&EQ(draft[@"from"],@"乙")&&EQ(draft[@"to"],@"甲"));
  TEST(EQ(draft[@"date"],@"2026-01-01 08:31:57")&&EQ(draft[@"note"],@"更新备注"));
  TEST(EQ(entryTimestamp(draft[@"date"],@"2020-01-10 08:31:00",YES),draft[@"date"]));
  TEST(EQ(entryTimestamp(draft[@"date"],@"2020-01-10 17:22:42",YES),@"2026-01-01 17:22:00"));
  TEST(Book==snapshot&&EQ(prior[@"to"],@"乙")&&EQ(prior[@"note"],@"原备注"));
  TEST(shortfall(prior,draft)!=nil);
  entryChooseAccount(draft,@"from",@"甲");draft[@"amount"]=@2400;
  TEST(!shortfall(prior,draft)&&saveRow(draft,NO)&&ROWS.count==1);
  TEST(currentFunds(@"甲")==7600&&currentFunds(@"乙")==4370&&currentFunds(@"丙")==1500);
  TEST([prior[@"source"] isEqual:ROWS.firstObject[@"source"]]&&[prior[@"extra"] isEqual:ROWS.firstObject[@"extra"]]);
  TEST(!ROWS.firstObject[@"picked"]&&validBook(Book));
  NSMutableDictionary *fresh=newRow(),*choices=[NSMutableDictionary new];picked=NO;
  fresh[@"from"]=@"甲";
  TEST(entrySwitch(fresh,choices,@"转账",@"",&picked)&&EQ(fresh[@"to"],@"丙"));
  entryChooseAccount(fresh,@"to",@"乙");
  TEST(entrySwitch(fresh,choices,@"支出",@"餐饮",&picked)&&entrySwitch(fresh,choices,@"转账",@"",&picked));
  TEST(EQ(fresh[@"to"],@"乙"));
  TEST(entryReverseTransfer(fresh,&upward)&&upward&&EQ(fresh[@"from"],@"乙")&&EQ(fresh[@"to"],@"甲"));
  fresh[@"amount"]=@500;fresh[@"fee"]=@15;
  long f1=currentFunds(@"甲"),f2=currentFunds(@"乙");
  TEST(!shortfall(nil,fresh)&&saveRow(fresh,NO));
  TEST(currentFunds(@"甲")==f1+485&&currentFunds(@"乙")==f2-500);
  TEST(saveRow(fresh,YES)&&currentFunds(@"甲")==f1&&currentFunds(@"乙")==f2);
  fresh[@"to"]=@"";TEST(!entryReverseTransfer(fresh,&upward)&&upward&&EQ(fresh[@"from"],@"乙"));
  fresh[@"to"]=@"乙";TEST(!entryReverseTransfer(fresh,&upward)&&upward);
  fresh[@"to"]=@"甲";fresh[@"type"]=@"还款";TEST(!entryReverseTransfer(fresh,&upward)&&upward);
  puts("PASS: transfer direction, repeated swaps, return to draft, edit isolation and saved balance deltas.");
  fresh[@"type"]=@"退款";TEST(!entrySwitch(fresh,choices,@"支出",@"餐饮",&picked));
  NSArray *list=groupNames(NO);NSString *last=list.lastObject;
  for(int n=1;n<=45;n++){
    NSArray *quick=entryQuickNames(list,last,n);
    TEST(quick.count<=n&&[quick containsObject:last]);
    TEST([entryQuickNames(list,@"自定义",n) containsObject:@"自定义"]);
  }
  NSRange lastDigit=entryChangedDigits(@"¥1217.3",@"¥1217.33");
  TEST(lastDigit.location==7&&lastDigit.length==1);
  NSRange beforeZeroes=entryChangedDigits(@"USD 12.00",@"USD 1200.00");
  TEST(beforeZeroes.location==6&&beforeZeroes.length==2);
  TEST(!entryChangedDigits(@"¥1217.33",@"¥1217.3").length);
  TEST(!entryChangedDigits(@"¥••••",@"¥1217.33").length);
  TEST(!entryChangedDigits(@"¥123.00",@"USD 123.00").length);
  puts("PASS: entry digit ranges, transfer/repayment drafts, switching, cancel, account order, fees, coupon, dates, source, balances, categories.");
  return 0;
}
static int checkCategoriesAndFeedback(void){
  TEST(Demo);Book=blankBook();
  NSString *why=nil,*out=@"支出",*in=@"收入";
  TEST(saveFeedbackEnabled()&&EQ(saveFeedbackTitle(NO,out),@"已记一笔"));
  TEST(EQ(saveFeedbackTitle(NO,@"还款"),@"还款已记录"));
  TEST(EQ(saveFeedbackTitle(YES,in),@"修改已保存")&&EQ(saveFeedbackTitle(NO,@"退款"),@"退款已记录"));
  TEST(!changeCategory(out,nil,nil,@"  \n",RZCatAdd,&why));
  TEST(!changeCategory(out,nil,nil,@"餐饮",RZCatAdd,&why));
  TEST(!changeCategory(out,nil,@"餐饮",nil,RZCatDelete,&why));
  TEST(!changeCategory(out,@"餐饮",@"午餐",nil,RZCatDelete,&why));
  TEST(!changeCategory(in,nil,@"工资",nil,RZCatDelete,&why));
  TEST(!changeCategory(out,@"游戏",RZLibrary[@"seededGames"][0],nil,RZCatDelete,&why));
  TEST(!N(Book[@"revision"]));
  for(NSString *kind in @[out,in])for(NSString *name in RZLibrary[kind]){
    TEST(defaultCategoryKey(kind,nil,name));
    TEST([tileResource(name) hasPrefix:@"rztile-"]);
    for(NSString *sub in itemsInCategory(kind,name))TEST(defaultCategoryKey(kind,name,sub));
  }
  for(NSString *name in RZLibrary[@"logos"])TEST(EQ(tileResource(name),RZLibrary[@"logos"][name]));
  for(NSString *name in RZLibrary[@"marks"])TEST(tileResource(name).length);
  TEST(EQ(tileResource(@"三餐"),tileResource(@"餐饮"))&&!EQ(tileResource(@"骑行"),tileResource(@"外卖")));
  TEST(EQ(categoryOf((@{@"category":@"餐饮",@"sub":@"麦当劳"})),@"麦当劳"));
  TEST(EQ(categoryOf((@{@"category":@"饮品",@"sub":@"咖啡"})),@"咖啡"));
  TEST(EQ(categoryOf((@{@"category":@"饮品",@"sub":@"自定细项"})),@"饮品"));
  NSString *game=nil;
  for(NSString *candidate in RZLibrary[@"gameLibrary"]){
    if(![RZLibrary[@"seededGames"] containsObject:candidate]){game=candidate;break;}
  }
  TEST(game&&commit(@{@"myGames":@[game]}));
  TEST(changeCategory(out,@"游戏",game,nil,RZCatDelete,&why));
  TEST(![itemsInCategory(out,@"游戏") containsObject:game]);
  TEST(changeCategory(out,@"游戏",game,nil,RZCatRestore,&why));
  TEST([itemsInCategory(out,@"游戏") containsObject:game]);
  TEST(changeCategory(out,nil,@"餐饮",@"吃饭",RZCatRename,&why));
  TEST(EQ(categoryTitle(out,nil,@"餐饮"),@"吃饭"));
  TEST(!changeCategory(out,nil,@"餐饮",nil,RZCatDelete,&why));
  TEST(!changeCategory(out,nil,nil,@"吃饭",RZCatAdd,&why));
  TEST(!changeCategory(out,nil,@"餐饮",@"交通",RZCatRename,&why));
  TEST(changeCategory(out,nil,@"餐饮",@"餐饮",RZCatRename,&why));
  NSString *custom=changeCategory(out,nil,nil,@"  临时开销  ",RZCatAdd,&why);
  TEST(EQ(custom,@"临时开销")&&[groupNames(NO) containsObject:custom]);
  TEST(EQ(changeCategory(in,nil,nil,custom,RZCatAdd,&why),custom));
  TEST(changeCategory(out,custom,nil,@"午餐",RZCatAdd,&why));
  TEST(changeCategory(in,custom,nil,@"午餐",RZCatAdd,&why));
  TEST([itemsInCategory(out,custom) containsObject:@"午餐"]);
  NSMutableDictionary *r=newRow();
  [r addEntriesFromDictionary:@{@"origin":@"qianji",@"category":custom,@"sub":@"午餐",@"from":@"甲",
    @"amount":@5000,@"source":@{@"分类":custom,@"二级分类":@"午餐"},@"date":@"2026-03-02 12:00:59"}];
  NSMutableDictionary *refund=[r mutableCopy];
  refund[@"id"]=@"refund";refund[@"type"]=@"退款";refund[@"amount"]=@500;refund[@"ref"]=r[@"id"];
  NSMutableDictionary *imported=newRow();
  imported[@"category"]=@"旧账自定义";imported[@"origin"]=@"qianji";imported[@"amount"]=@599;
  TEST(saveRow(r,NO)&&saveRow(refund,NO)&&saveRow(imported,NO));
  NSArray *snapshot=ROWS;
  NSDictionary *totals=reportData(ROWS,NO);
  long balance=netFor(@"甲");
  TEST(changeCategory(out,nil,custom,@"旅行开销",RZCatRename,&why));
  TEST(changeCategory(out,custom,@"午餐",@"旅行午餐",RZCatRename,&why));
  TEST(EQ(displayRowLabel(r),@"旅行午餐")&&EQ(rowCategoryTitle(r,NO),@"旅行开销"));
  TEST(EQ(rowCategoryTitle(refund,YES),@"旅行午餐")&&EQ(reportTitle(custom,NO),@"旅行开销"));
  TEST(EQ(reportTitle(custom,YES),custom)&&EQ(categoryTitle(in,custom,@"午餐"),@"午餐"));
  TEST(EQ(categoryTitle(out,@"餐饮",@"午餐"),@"午餐"));
  TEST(changeCategory(out,custom,@"午餐",nil,RZCatDelete,&why));
  TEST(![itemsInCategory(out,custom) containsObject:@"午餐"]&&[itemsInCategory(in,custom) containsObject:@"午餐"]);
  TEST(changeCategory(out,custom,@"午餐",nil,RZCatRestore,&why));
  TEST([itemsInCategory(out,custom) containsObject:@"午餐"]);
  TEST(changeCategory(out,nil,custom,nil,RZCatDelete,&why));
  TEST(changeCategory(out,nil,@"旧账自定义",nil,RZCatDelete,&why));
  TEST(![groupNames(NO) containsObject:custom]&&[groupNames(YES) containsObject:custom]);
  TEST(![groupNames(NO) containsObject:@"旧账自定义"]);
  TEST(EQ(displayRowLabel(r),@"旅行午餐")&&EQ(rowLabel(r),@"午餐"));
  TEST(commit(@{@"fixedOrder":@YES,@"muteSaveFeedback":@YES}));
  TEST(!saveFeedbackEnabled()&&!saveFeedbackTitle(NO,in)&&!saveFeedbackTitle(YES,out));
  TEST(snapshot==ROWS&&[reportData(ROWS,NO) isEqual:totals]);
  NSData *bytes=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
  Book=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0];
  TEST(validBook(Book)&&!saveFeedbackEnabled()&&[snapshot isEqual:ROWS]);
  TEST(![groupNames(NO) containsObject:custom]&&![groupNames(NO) containsObject:@"旧账自定义"]);
  TEST(EQ(changeCategory(out,nil,nil,@"旅行开销",RZCatAdd,&why),custom));
  TEST([groupNames(NO) containsObject:custom]&&[itemsInCategory(out,custom) containsObject:@"午餐"]);
  TEST(EQ(displayRowLabel(r),@"旅行午餐")&&netFor(@"甲")==balance&&refundedAmount(r)==500);
  TEST(saveRow(imported,YES)&&![groupNames(NO) containsObject:@"旧账自定义"]);
  TEST(changeCategory(out,nil,nil,@"旧账自定义",RZCatAdd,&why)&&[groupNames(NO) containsObject:@"旧账自定义"]);
  TEST(commit(@{@"muteSaveFeedback":@NO})&&saveFeedbackEnabled());
  NSDictionary *before=Book;
  ReadError=@"只读";
  TEST(!changeCategory(out,nil,custom,nil,RZCatDelete,&why)&&Book==before);
  ReadError=nil;
  puts("PASS: category protection, rename, removal, undo, restore, aliases, refunds, backup and save feedback preference.");
  return 0;
}
static int checkRegionalBanks(void){
    TEST(Demo);Book=blankBook();
    TEST(configureAccount(@"工资卡",(@{@"issuer":@"达州银行",@"type":@1}),@"1000"));
    TEST(configureAccount(@"日常信用卡",(@{@"issuer":@"达州银行",@"type":@2}),@"50"));
    TEST(configureAccount(@"备用卡",(@{@"issuer":@"达州农商银行",@"type":@1}),@"200"));
    TEST(configureAccount(@"其他卡",(@{@"issuer":@"自定义测试银行",@"type":@1}),@"20"));
    NSDictionary *snapshot=Book;
    NSString *spoken=nil;
    TEST(EQ(voiceAccount(@"达州银行储蓄卡买咖啡",&spoken),@"工资卡"));
    TEST(EQ(voiceAccount(@"达州银行信用卡买咖啡",&spoken),@"日常信用卡"));
    TEST(EQ(voiceAccount(@"达州农村商业银行买咖啡",&spoken),@"备用卡"));
    TEST(EQ(captureAccount(@"支付方式 达州银行借记卡"),@"工资卡"));
    TEST(EQ(captureAccount(@"付款 达州银行信用卡"),@"日常信用卡"));
    TEST(EQ(captureAccount(@"达州农商行"),@"备用卡")&&!captureAccount(@"在达州吃饭"));
    TEST([bankOptions(nil) containsObject:@"自定义测试银行"]&&[quickBanks(@"自定义测试银行") containsObject:@"自定义测试银行"]);
    TEST([bankOptions(nil) count]==[RZLibrary[@"bankNames"] count]+1);
    TEST(Book==snapshot&&actualFunds(@"工资卡")==100000&&actualFunds(@"备用卡")==20000&&!ROWS.count);
    Book=blankBook();TEST(![bankOptions(nil) containsObject:@"自定义测试银行"]);
    puts("Regional banks PASS: Dazhou city/rural and debit/credit routing, custom banks scoped to one book, no balance writes");
    return 0;
}
static int checkCardMedia(void){
    TEST(Demo);Book=blankBook();
    NSArray *codes=cardCurrencies();
    TEST([codes[0] isEqual:@"CNY"]&&[codes containsObject:@"USD"]&&[codes containsObject:@"HKD"]);
    TEST([currencySearchText(@"CNY") containsString:@"rmb"]&&[currencySearchText(@"HKD") containsString:@"港币"]);
    for(NSString *code in codes)TEST(code.length==3&&currencyName(code).length);
    TEST([RZLibrary[@"bankCards"] count]==[RZLibrary[@"bankNames"] count]&&[RZLibrary[@"bankNames"] count]>=52);
    NSMutableSet *bankFiles=[NSMutableSet new];
    for(NSString *bank in RZLibrary[@"bankNames"]){
        NSDictionary *debit=bankArtwork(@{@"type":@1},bank);
        NSDictionary *credit=bankArtwork(@{@"type":@2},bank);
        TEST([debit[@"file"] hasSuffix:@"-debit.jpg"]&&[credit[@"file"] hasSuffix:@"-credit.jpg"]);
        TEST(text(RZLibrary[@"logos"][bank]).length&&N(RZLibrary[@"tints"][bank])&&bankMatchesQuery(bank,bank));
        TEST(![bankFiles containsObject:debit[@"file"]]&&![bankFiles containsObject:credit[@"file"]]);
        [bankFiles addObject:debit[@"file"]];[bankFiles addObject:credit[@"file"]];
        TEST(EQ(cardIssuer(@{@"type":@1},bankAccountTitle(bank,1)),bank));
        TEST(EQ(cardIssuer(@{@"type":@2},bankAccountTitle(bank,2)),bank));
        TEST(EQ(cardIssuer(@{@"type":@5},bankAccountTitle(bank,5)),bank));
        TEST(quickBanks(bank).count==16&&[quickBanks(bank) containsObject:bank]);
        TEST(!bankArtwork((@{@"type":@1,@"manual":@1}),bank)&&!bankArtwork(@{@"type":@0},bank));
    }
    TEST(EQ(cardIssuer(@{@"type":@1},@"建行"),@"建设银行"));
    TEST(EQ(cardIssuer(@{@"type":@2},@"招行信用卡"),@"招商银行"));
    TEST([quickBanks(nil) containsObject:@"达州银行"]&&EQ(quickBanks(nil).firstObject,@"招商银行"));
    TEST(EQ(matchedBank(@"达州市商业银行储蓄卡"),@"达州银行")&&EQ(matchedBank(@"达州农商行信用卡"),@"达州农商银行"));
    TEST(EQ(matchedBank(@"四川农信"),@"四川农商银行")&&!matchedBank(@"达州")&&!matchedBank(@"达州公交卡"));
    TEST(EQ(bankAccountTitle(@"达州银行",5),@"达州银行存款"));
    for(NSString *term in @[@"达州",@"达州商行",@"dazhou",@"DZYH",@"DZCCB"])TEST(bankMatchesQuery(@"达州银行",term));
    TEST(!bankMatchesQuery(@"达州银行",@"达州农商")&&bankMatchesQuery(@"达州农商银行",@"达州农商"));
    TEST(EQ(bankArtwork(@{@"type":@1},@"达州银行")[@"file"],@"rzbank-dzccb-debit.jpg"));
    TEST(EQ(bankArtwork(@{@"type":@2},@"达州银行")[@"file"],@"rzbank-dzccb-credit.jpg"));
    TEST(!bankArtwork(@{@"type":@1},@"自定义测试银行"));
    puts("Bank art PASS: distinct debit and credit assets, quick choices, issuer aliases, savings names and pinyin search");
    NSArray *covers=RZLibrary[@"cardDesigns"];
    TEST(covers.count==31&&!cardDesign(@"../photo")&&!cardDesign([NSData data]));
    NSMutableDictionary *selection=[NSMutableDictionary new];
    for(NSDictionary *design in covers){
        NSString *ident=design[@"id"];
        TEST(EQ(design[@"group"],@"鸣潮")&&cardDesign(ident)==design);
        TEST(EQ(design[@"file"],F(@"rzcover-%@.jpg",ident))&&EQ(design[@"thumb"],F(@"rzthumb-%@.jpg",ident)));
        applyCardCover(selection,ident);
        TEST(EQ(cardCover(selection),ident)&&!photoKey(selection).length);
    }
    selection[@"type"]=@1;
    TEST(configureAccount(@"测试图案",selection,@"10.00"));
    NSDictionary *portable=[NSJSONSerialization JSONObjectWithData:portableBackup(Book) options:0 error:0];
    TEST(!portable[@"localPictures"]&&!photoReferences(portable).count);
    Book=blankBook();TEST(restorePortableBackup(portable));
    TEST(EQ(cardCover(accountInfo(@"测试图案")),covers.lastObject[@"id"])&&currentFunds(@"测试图案")==1000);
    Book=blankBook();
    NSString *key=@"测试账户";
    NSString *longName=@"模拟家庭日常消费信用账户（每月自动还款）";
    TEST(configureAccount(key,@{@"type":@2,@"label":longName},@"1234.56"));
    TEST(EQ(accountDisplay(key),longName)&&[cardBalanceWithCode(key) hasPrefix:@"CNY"]);
    TEST(EQ(cardCurrency(key),@"CNY")&&EQ(cardBalance(key),@"−1,234.56"));
    NSMutableDictionary *record=newRow();record[@"amount"]=@17;record[@"from"]=key;
    record[@"origin"]=@"qianji";record[@"image"]=@"external photo";record[@"source"]=@{@"账单图片":@"source photo"};
    TEST(saveRow(record,NO));
    long prior=currentFunds(key);NSArray *original=ROWS;
    const unsigned char sample[]={255,216,0,1,2,3,255,217};
    NSData *jpeg=[NSData dataWithBytes:sample length:sizeof sample];
    NSString *art=writeCardImage(jpeg);
    applyCardCover(selection,art);
    TEST(!selection[@"cardDesign"]&&EQ(cardCover(selection),art));
    applyCardCover(selection,covers.firstObject[@"id"]);
    TEST(!photoKey(selection).length&&cardDesign(cardCover(selection)));
    applyCardCover(selection,nil);
    TEST(!cardCover(selection)&&!selection[@"cardDesign"]&&!selection[@"cardArtwork"]);
    TEST(validPhotoKey(art)&&!validPhotoKey(@"../photos")&&[readCardImage(art) isEqual:jpeg]);
    TEST(configureAccount(key,(@{@"type":@2,@"displayCurrency":@"USD",@"cardArtwork":art}),@""));
    TEST(EQ(cardCurrency(key),@"USD")&&currentFunds(key)==prior&&ROWS==original);
    TEST([cardBalanceWithCode(key) hasPrefix:@"USD"]&&![cardBalanceWithCode(key) containsString:@"¥"]);
    Hidden=YES;TEST(![cardBalanceWithCode(key) containsString:@"1,234"]);Hidden=NO;
    NSDictionary *before=Book;
    TEST(saveRowWithPhotos(record,(@[jpeg,jpeg]),YES)&&currentFunds(key)==prior);
    NSDictionary *saved=Book,*photoRow=ROWS[0];
    TEST([photoRow[@"receiptPhotos"] count]==2&&EQ(photoRow[@"image"],@"external photo"));
    TEST(!photoRow[@"edited"]&&[photoRow[@"source"] isEqual:record[@"source"]]);
    TEST(undoSavedEntry(before,saved)&&[ROWS isEqual:original]);
    TEST(saveRowWithPhotos(record,(@[jpeg,jpeg]),YES));
    TEST(!saveRowWithPhotos(record,(@[jpeg,[NSData data]]),YES)&&[ROWS[0][@"receiptPhotos"] count]==2);
    NSData *bytes=portableBackup(Book);
    NSDictionary *copy=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0];
    TEST(validBook(copy)&&[copy[@"localPictures"] count]==3&&!restorePortableBackup(copy));
    Book=blankBook();demoCardFiles=nil;
    NSMutableDictionary *broken=[copy mutableCopy];[broken removeObjectForKey:@"localPictures"];
    TEST(!restorePortableBackup(broken)&&!ROWS.count);
    TEST(restorePortableBackup(copy)&&validBook(Book)&&!Book[@"localPictures"]&&ROWS.count==1);
    TEST(currentFunds(key)==prior&&EQ(cardCurrency(key),@"USD"));
    NSString *newArt=photoKey(accountInfo(key));
    TEST(!EQ(art,newArt)&&[readCardImage(newArt) isEqual:jpeg]);
    for(NSString *ref in ROWS[0][@"receiptPhotos"])TEST([readCardImage(ref) isEqual:jpeg]);
    TEST(saveRowWithPhotos(ROWS[0],@[],YES)&&!ROWS[0][@"receiptPhotos"]&&currentFunds(key)==prior);
    TEST(configureAccount(key,(@{@"type":@2,@"displayCurrency":@"USD"}),@"")&&!photoKey(accountInfo(key)).length&&currentFunds(key)==prior);
    demoCardFiles=nil;Book=blankBook();
    puts("PASS: bank designs, display-only currency, private photo staging, backup, restore, rollback, import fields and undo.");
    return 0;
}
static int checkReimbursements(void){
    Book=blankBook();
    NSMutableDictionary *one=newRow();
    [one addEntriesFromDictionary:@{@"date":@"2022-03-01 12:04:55",@"category":@"办公",@"from":@"建设银行",
        @"amount":@1526,@"tags":@"出差",@"note":@"复印",@"extra":@{@"已报销":@"否"},@"source":@{@"备注":@"复印"}}];
    NSDictionary *q=@{@"key":@"a",@"minute":@"2022-03-01 12:04",@"category":@"办公",@"account":@"建行",@"cents":@1526};
    NSMutableDictionary *other=[one mutableCopy];other[@"id"]=@"b";
    for(NSString *key in @[@"type",@"date",@"category",@"from",@"amount"]){
        NSDictionary *values=@{@"type":@"收入",@"date":@"2022-03-01 12:05:00",@"category":@"清洁",@"from":@"现金",@"amount":@1527};
        other[key]=values[key];TEST(!matchesClaim(other,q));other[key]=one[key];
    }
    NSInteger unresolved=0;
    TEST(applyClaimSeeds(@[q],&unresolved)==0&&unresolved==1);
    TEST(saveRow(one,NO)&&saveRow(other,NO));
    NSDictionary *prior=Book;
    TEST(applyClaimSeeds(@[q],&unresolved)==0&&unresolved==1&&Book==prior);
    other[@"from"]=@"现金";
    TEST(saveRow(other,NO));
    one[@"extra"]=@{@"已报销":@"是"};TEST(saveRow(one,NO));
    TEST(applyClaimSeeds(@[q],&unresolved)==0&&unresolved==1);
    one[@"extra"]=@{@"已报销":@"否"};TEST(saveRow(one,NO));
    NSMutableDictionary *paid=newRow();paid[@"type"]=@"报销";paid[@"ref"]=one[@"id"];
    TEST(saveRow(paid,NO)&&applyClaimSeeds(@[q],&unresolved)==0&&unresolved==1&&saveRow(paid,YES));
    prior=Book;long original=netFor(one[@"from"]);
    ReadError=@"写入暂停";TEST(applyClaimSeeds(@[q],&unresolved)==-1&&Book==prior);ReadError=nil;
    TEST(applyClaimSeeds(@[q],&unresolved)==1&&!unresolved&&pendingReimbursement(one)&&!pendingReimbursement(other));
    TEST(ROWS==prior[@"rows"]&&netFor(one[@"from"])==original&&[rowAccounts(one) containsString:@"待报销"]);
    NSData *encoded=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    Book=[NSJSONSerialization JSONObjectWithData:encoded options:0 error:0];
    TEST(validBook(Book)&&pendingReimbursement(one)&&[ROWS isEqual:prior[@"rows"]]);
    TEST(setReimbursement(one,NO)&&!pendingReimbursement(one));
    prior=Book;TEST(!applyClaimSeeds(@[q],&unresolved)&&!unresolved&&Book==prior);
    TEST(setReimbursement(one,YES)&&pendingReimbursement(one)&&!setReimbursement(paid,YES));
    puts("PASS: pending expense annotations, exact unique matches, conflicts, settled items, no row changes, backup and opt-out.");
    return 0;
}
int main(int argc,char **argv){
 @autoreleasepool{
  if(argc!=2)return 3;
  _setmode(_fileno(stdin),_O_BINARY);
  RZLibrary=[NSJSONSerialization JSONObjectWithData:[NSData dataWithContentsOfFile:[NSString stringWithUTF8String:argv[1]]] options:0 error:0];
  TEST(RZLibrary&&[RZLibrary[@"accountTypes"] count]==11);
  for(NSString *brand in @[@"肯德基",@"麦当劳",@"汉堡王",@"必胜客",@"达美乐",@"海底捞",@"吉野家",@"德克士",@"赛百味",@"塔可钟"]){
    TEST([RZLibrary[@"subs"][@"餐饮"] containsObject:brand]&&text(RZLibrary[@"logos"][brand]).length);
  }
  TEST([RZLibrary[@"keywords"][@"肯德基"] containsString:@"KFC"]);
  TEST([RZLibrary[@"keywords"][@"麦当劳"] containsString:@"麦记"]);
  TEST([RZLibrary[@"dialPalette"] count]>12);
  TEST(dialInk(@"三餐")==dialInk(@"餐饮"));
  TEST(EQ(reportPickerDate(@"2026-12",@"2026-12-31"),@"2026-12-31"));
  TEST(EQ(reportPickerDate(@"2027-02",@"2026-12-31"),@"2027-02-01"));
  NSMutableArray *series=[NSMutableArray new];
  for(long i=0;i<11;i++){
    NSMutableDictionary *r=newRow();
    r[@"category"]=F(@"分组%ld",i);r[@"amount"]=@((11-i)*100);[series addObject:r];
  }
  NSMutableDictionary *credit=newRow();credit[@"type"]=@"收入";credit[@"amount"]=@12345;[series addObject:credit];
  NSMutableDictionary *skip=newRow();skip[@"flag"]=@"不计收支";skip[@"amount"]=@500;[series addObject:skip];
  NSDictionary *report=reportData(series,NO);
  TEST(N(report[@"net"])==6600&&N(report[@"income"])==12345);
  TEST(N(reportData(series,YES)[@"net"])==12345);
  NSArray *selected=reportSlices(report);long total=0,matched=0;
  TEST(selected.count==11);
  for(NSDictionary *p in selected){total+=N(p[@"v"]);if(EQ(p[@"name"],@"分组10"))matched++;}
  TEST(total==6600&&matched==1);
  TEST(reportSlices(reportData(@[],NO)).count==0);
  puts("Report PASS: individual slices, palette, excluded entries, income and empty report");
  Demo=YES;Day=today();
  TEST(checkTabSummaries()==0);
  TEST(checkBooks()==0);
  TEST(checkDisplaySoundDefaults()==0);
  TEST(checkExchangeRates()==0);
  TEST(checkOCR()==0);
  TEST(checkVoice()==0);
  TEST(checkCloud()==0);
  TEST(checkWidget()==0);
  TEST(checkNavigation()==0);
  TEST(checkCloudTransport()==0);
  NSMutableData *raw=[NSMutableData new];unsigned char buf[65536];size_t n;
  while((n=fread(buf,1,sizeof buf,stdin))) [raw appendBytes:buf length:n];
  if(raw.length){
    Book=[NSJSONSerialization JSONObjectWithData:raw options:0 error:0];
    TEST(validBook(Book));
    TEST(ROWS.count==N(catalog()[@"count"]));
    TEST(accounts().count>0&&groupNames(NO).count>20&&groupNames(YES).count>5);
    NSString *a=accounts().firstObject;
    NSDictionary *snapshot=Book;
    TEST(configureAccount(a,@{@"type":@1},@"900.55")&&currentFunds(a)==90055);
    TEST([Book[@"rows"] isEqual:snapshot[@"rows"]]);
    NSData *encoded=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
    NSDictionary *reopened=[NSJSONSerialization JSONObjectWithData:encoded options:0 error:0];
    TEST(validBook(reopened)&&[reopened[@"rows"] isEqual:snapshot[@"rows"]]);
    printf("Old ledger PASS: %lu rows, unchanged after in-memory settings round trip\n",(unsigned long)ROWS.count);
  }
  TEST(checkNetWorth()==0);
  TEST(checkCreditCycle()==0);
  TEST(checkWalletPreferences()==0);
  TEST(checkTrash()==0);
  TEST(checkReconcile()==0);
  TEST(checkBackupFormat()==0);
  TEST(checkArchiveStore()==0);
  TEST(checkArchiveRetention()==0);
  TEST(checkSyncTrash()==0);
  TEST(checkPhotoCleanup()==0);
  TEST(checkSearchSnapshot()==0);
  TEST(checkReportSearch()==0);
  TEST(checkEntryHistory()==0);
  TEST(checkWalletTotals()==0);
  TEST(checkWalletChanges()==0);
  TEST(checkPersonalSetup()==0);
  TEST(checkCardMedia()==0);
  TEST(checkRegionalBanks()==0);
  TEST(checkReimbursements()==0);
  TEST(checkSavings()==0);
  TEST(checkGoalPlans()==0);
  TEST(checkSavingsLimits()==0);
  TEST(checkEntryFunding()==0);
  TEST(checkDueFunding()==0);
  TEST(checkRepeatAndList()==0);
  TEST(checkRepayment()==0);
  TEST(checkLookupIndexes()==0);
  TEST(checkAnnualReports()==0);
  TEST(checkCategoryTrends()==0);
  TEST(checkDueDay()==0);
  TEST(checkAmountPad()==0);
  TEST(checkPickerDismissal()==0);
  TEST(checkCaptureReplacement()==0);
  TEST(checkDrafts()==0);
  TEST(checkCategoriesAndFeedback()==0);
  TEST(checkEffects()==0);
  Book=blankBook();
  TEST([groupNames(NO) containsObject:@"AI 订阅"]);
  TEST([itemsInCategory(@"支出",@"游戏") containsObject:@"绝区零"]);
  TEST([itemsInCategory(@"支出",@"AI 订阅") containsObject:@"Claude"]);
  TEST(configureAccount(@"测试卡",@{@"type":@1},@"100.00"));
  TEST(configureAccount(@"测试钱包",@{@"type":@0},@"15"));
  NSMutableDictionary *expense=newRow();
  expense[@"from"]=@"测试卡";expense[@"amount"]=@10001;expense[@"category"]=@"饮品";expense[@"sub"]=@"瑞幸";expense[@"accountUse"]=@5;
  TEST(shortfall(nil,expense));
  expense[@"amount"]=@10000;TEST(!shortfall(nil,expense)&&saveRow(expense,NO)&&currentFunds(@"测试卡")==0);
  NSMutableDictionary *edit=[expense mutableCopy];edit[@"amount"]=@7750;
  TEST(!shortfall(expense,edit)&&saveRow(edit,NO)&&currentFunds(@"测试卡")==2250);
  TEST(EQ(recentAccount(@"支出",@"饮品",@"瑞幸"),@"测试卡"));
  NSMutableDictionary *second=newRow();second[@"category"]=@"饮品";second[@"sub"]=@"星巴克";second[@"from"]=@"测试钱包";second[@"amount"]=@100;second[@"accountUse"]=@6;
  TEST(saveRow(second,NO)&&currentFunds(@"测试钱包")==1400);
  TEST(EQ(recentAccount(@"支出",@"饮品",@"喜茶"),@"测试钱包")&&EQ(recentAccount(@"支出",@"饮品",@"瑞幸"),@"测试卡"));
  TEST(configureAccount(@"测试卡",@{@"type":@1},@"60")&&currentFunds(@"测试卡")==6000);
  NSMutableDictionary *transfer=newRow();transfer[@"type"]=@"转账";transfer[@"from"]=@"测试卡";transfer[@"to"]=@"测试钱包";transfer[@"amount"]=@3000;
  TEST(!shortfall(nil,transfer)&&saveRow(transfer,NO)&&currentFunds(@"测试卡")==3000&&currentFunds(@"测试钱包")==4400);
  TEST(sum(ROWS,nil).out==7850);
  TEST(configureAccount(@"测试钱包",@{@"type":@0},@"1")&&shortfall(transfer,nil));
  printf("Native model PASS: balances, exact limit, edits, transfers, overspending, category defaults and catalogue\n");
 }
 return 0;
}
