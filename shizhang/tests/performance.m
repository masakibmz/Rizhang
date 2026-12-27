// Standalone GNUstep model benchmark. Generated data only. No disk or UI.
#import <Foundation/Foundation.h>
@interface NSCalendar (AppleSignatures)
- (NSDate *)dateByAddingUnit:(NSUInteger)u value:(NSInteger)n toDate:(NSDate *)d options:(NSUInteger)o;
@end
@interface NSURL (AppleSignatures)
- (BOOL)setResourceValue:(id)v forKey:(NSString *)key error:(NSError **)err;
@end
#import "../native-ios/Ledger.h"
#import "../native-ios/RZData.h"
#import "../native-ios/ReportData.h"
#import "../native-ios/SearchIndex.h"
#include <time.h>

static NSString *benchMonth(int i){return F(@"%04d-%02d",2016+i/12,1+i%12);}
static void fixture(void){
    NSMutableArray *entries=[NSMutableArray new];
    NSDictionary *example=[newRow() copy];
    for(int i=20159;i>=0;i--)@autoreleasepool{
        NSMutableDictionary *r=[example mutableCopy];
        r[@"id"]=F(@"ID%d",i);
        r[@"date"]=F(@"%@-%02d %02d:00:00",benchMonth(i/168),1+i/6%28,8+i%6);
        r[@"from"]=F(@"账户%d",i%32);
        r[@"amount"]=@(10+i%89);
        if(i%7==0){
            r[@"type"]=@"还款";r[@"to"]=F(@"信用%d",i%8);r[@"statementID"]=@"模拟账期";
        }else if(i%9==0)r[@"type"]=@"收入";
        [entries addObject:[r copy]];
    }
    Book=@{@"rows":[entries copy]};
}
static double milliseconds(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return ts.tv_sec*1000.+ts.tv_nsec/1000000.;
}
static void measure(const char *name,int times,long (^run)(int)){
    long checksum=0;
    double start=milliseconds();
    for(int i=0;i<times;i++)@autoreleasepool{checksum+=run(i);}
    printf("%-26s %8.3f ms    checksum %ld\n",name,milliseconds()-start,checksum);
}
int main(void){
    @autoreleasepool{
        Demo=YES;fixture();
        measure("First day lookup",1,^long(int i){return rowsFor(@"2025-12-23").count;});
        measure("Date lookups (120)",120,^long(int i){
            return rowsFor(F(@"%@-%02d",benchMonth(i),1+i%28)).count;
        });
        measure("Six-month reports (12)",12,^long(int i){
            NSMutableArray *months=[NSMutableArray new];
            for(int n=0;n<6;n++)[months addObject:benchMonth(114-i+n)];
            long result=0;
            for(NSDictionary *month in monthWindow(months,NO))result+=N(month[@"net"]);
            return result;
        });
        measure("Category trend index",1,^long(int i){
            RZTrendIndex *trends=[[RZTrendIndex alloc]initWithRows:ROWS income:NO];
            return trends->years.count;
        });
        NSArray *annual=@[annualReport(@"2025-12",NO)];
        measure("Annual bars (120)",120,^long(int i){
            RZReportBar *bar=reportBars(annual,YES,nil)[i%12];
            return bar->amount;
        });
        RZSearchIndex *index=[[RZSearchIndex alloc]initWithRows:ROWS book:Book];
        measure("Search index + first hit",1,^long(int i){
            RZSearchSummary summary;
            return [index results:@"id20158" summary:&summary].count;
        });
        measure("Indexed searches (20)",20,^long(int i){
            RZSearchSummary summary;
            return [index results:F(@"账户%d",i) summary:&summary].count;
        });
        measure("Entry index",1,^long(int i){return entryHistory().count;});
        measure("Account suggestions (500)",500,^long(int i){
            return recentAccount(@"支出",@"餐饮",@"").length;
        });
        measure("Initial account catalogue",1,^long(int i){return accounts().count;});
        measure("Account lists (150)",150,^long(int i){return accounts().count;});
        NSDictionary *bill=@{@"id":@"模拟账期",@"amount":@1000000};
        measure("Credit balances (40)",40,^long(int i){
            return outstandingCredit(F(@"信用%d",i%8),bill);
        });
        measure("Account history (40)",40,^long(int i){
            NSString *name=F(@"账户%d",i%32);
            return rowsForAccount(name).count;
        });
    }
    return 0;
}
