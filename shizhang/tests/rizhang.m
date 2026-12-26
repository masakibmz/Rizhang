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
#import "../native-ios/EntryDraft.h"
#import "../native-ios/ReportData.h"
#include <fcntl.h>
#include <io.h>
#define TEST(x) do { if(!(x)) {fprintf(stderr,"Fail at %d\n",__LINE__);return 2;} }while(0)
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
  TEST(t.credit.cents==110025&&t.credit.count==3&&t.credit.missing==1);
  NSMutableDictionary *purchase=newRow(),*payment=newRow();
  purchase[@"from"]=@"花呗";purchase[@"amount"]=@3500;
  TEST(saveRow(purchase,NO));
  t=walletTotals(accounts());
  TEST(t.balance.cents==10050&&t.credit.cents==106525);
  payment[@"from"]=@"储蓄卡";payment[@"to"]=@"花呗";payment[@"type"]=@"还款";payment[@"amount"]=@1000;
  TEST(saveRow(payment,NO));
  t=walletTotals(accounts());
  TEST(t.balance.cents==9050&&t.credit.cents==107525&&sum(ROWS,nil).out==3500);
  TEST(saveRow(payment,YES)&&saveRow(purchase,YES));
  TEST(configureAccount(@"花呗",@{@"type":@0},@"200"));
  t=walletTotals(accounts());
  TEST(t.balance.cents==30050&&t.credit.cents==90025&&t.credit.missing==1);
  puts("PASS: separate balances and available credit, missing funds, repayment and reclassification.");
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
  TEST(currentFunds(@"储蓄卡")==48000&&currentFunds(@"招商银行信用卡")==91985);
  TEST(sum(ROWS,nil).out==15&&!sum(ROWS,nil).in);
  TEST(saveRow(item,YES)&&currentFunds(@"储蓄卡")==50000&&currentFunds(@"招商银行信用卡")==90000);
  puts("PASS: repayment shortcuts, eligible accounts, isolated drafts, fees and reversal.");
  return 0;
}
static int checkDrafts(void){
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
  puts("PASS: transfer/repayment drafts, switching, cancel, account order, fees, coupon, dates, source, balances, categories.");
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
    for(NSString *sub in itemsInCategory(kind,name))TEST(defaultCategoryKey(kind,name,sub));
  }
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
int main(int argc,char **argv){
 @autoreleasepool{
  if(argc!=2)return 3;
  _setmode(_fileno(stdin),_O_BINARY);
  RZLibrary=[NSJSONSerialization JSONObjectWithData:[NSData dataWithContentsOfFile:[NSString stringWithUTF8String:argv[1]]] options:0 error:0];
  TEST(RZLibrary&&[RZLibrary[@"accountTypes"] count]==11);
  TEST([RZLibrary[@"dialPalette"] count]>12);
  TEST(dialInk(@"三餐")==dialInk(@"餐饮"));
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
  TEST(reportSlices(report,nil).count==7);
  NSArray *selected=reportSlices(report,@"分组10");long total=0,matched=0;
  TEST(selected.count==8);
  for(NSDictionary *p in selected){total+=N(p[@"v"]);if(EQ(p[@"name"],@"分组10"))matched++;}
  TEST(total==6600&&matched==1);
  TEST(reportSlices(reportData(@[],NO),nil).count==0);
  puts("Report PASS: grouped slices, selected tail, palette, excluded entries, income and empty report");
  Demo=YES;Day=today();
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
  TEST(checkWalletTotals()==0);
  TEST(checkRepayment()==0);
  TEST(checkDrafts()==0);
  TEST(checkCategoriesAndFeedback()==0);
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
}
