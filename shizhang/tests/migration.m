// Link the same Objective-C import, merge, storage and export functions as the app.
// stdin and stdout are private pipes to tests/verify_migration.py, never a terminal.
#import <Foundation/Foundation.h>
@interface NSCalendar (AppleSignatures)
- (NSDate *)dateByAddingUnit:(NSUInteger)u value:(NSInteger)n toDate:(NSDate *)d options:(NSUInteger)o;
@end
@interface NSURL (AppleSignatures)
- (BOOL)setResourceValue:(id)v forKey:(NSString *)key error:(NSError **)err;
@end
#import "../native-ios/Workbook.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <io.h>

#define VERIFY(x) do{ if(!(x)){fprintf(stderr,"check failed at line %d\n",__LINE__);return 2;} }while(0)
static NSData *readPipe(void){
    NSMutableData *source=[NSMutableData data];
    unsigned char buf[65536];size_t n;
    while((n=fread(buf,1,sizeof buf,stdin)))[source appendBytes:buf length:n];
    return source;
}
static NSDictionary *statistics(NSArray *records){
    NSMutableDictionary *p=[profileRows(records) mutableCopy];
    [p removeObjectForKey:@"refunded"];[p removeObjectForKey:@"byId"];
    Totals all=sum(records,nil);
    p[@"expense"]=@(all.out);p[@"income"]=@(all.in);
    return p;
}
static BOOL syncScenarios(void){
    NSArray *h=@[@"ID",@"时间",@"分类",@"类型",@"金额",@"备注",@"关联账单",@"币种"];
    NSArray *a=@[@"001234567890123456789",@"2024-02-29 12:00:10",@"三餐",@"支出",@"15.0",@"先记",@"",@"CNY"];
    NSArray *b=@[@"001234567890123456790",@"2024-02-29 12:00:10",@"三餐",@"支出",@"15.0",@"先记",@"",@"CNY"];
    NSArray *c=@[@"001234567890123456791",@"2024-03-01 13:01:10",@"三餐",@"退款",@"3.1",@"部分退款",a[0],@"CNY"];
    NSArray *other=@[@"001234567890123456789",@"2024-02-29 12:00:10",@"三餐",@"支出",@"17.0",@"已改",@"",@"CNY"];
    NSDictionary *first=previewTable(@[h,c,b,a],[NSArray array]);
    if(!canSync(first)||[first[@"rows"] count]!=3||N(statistics(first[@"rows"])[@"partial"])!=1)return NO;
    NSDictionary *plan=previewTable(@[h,other,c],first[@"rows"]);
    if([plan[@"updates"] count]!=1||N(plan[@"repeat"])!=1)return NO;
    NSArray *updated=combineRows(plan,first[@"rows"],YES,NO);
    if(!reconciles(plan,updated,3,YES,NO)||sum(updated,nil).out!=2890||sum(updated,@"2024-03").out!=-310)return NO;
    NSMutableDictionary *local=[first[@"rows"][2] mutableCopy];local[@"edited"]=@YES;local[@"amount"]=@1000;
    NSArray *prior=@[local,first[@"rows"][1]];
    plan=previewTable(@[h,other],prior);
    if([plan[@"conflicts"] count]!=1)return NO;
    if(sum(combineRows(plan,prior,YES,NO),nil).out!=2500||sum(combineRows(plan,prior,YES,YES),nil).out!=3200)return NO;
    if(canSync(previewTable(@[h,c],[NSArray array])))return NO;
    if(canSync(previewTable(@[h,a,other],[NSArray array])))return NO;
    if(canSync(previewTable(@[h,@[@"4",@"2024-02-30 11:21:02",@"其它",@"支出",@"1"]],[NSArray array])))return NO;
    if(canSync(previewTable(@[h,@[@"5",@"2024-02-26 11:21:02",@"其它",@"收入",@"0.009"]],[NSArray array])))return NO;
    if(canSync(previewTable(@[h,@[@"6",@"2024-02-26 11:21:02",@"其它",@"收入",@"5",@"",@"",@"USD"]],[NSArray array])))return NO;
    NSMutableDictionary *r=newRow();r[@"date"]=@"2024-12-09 08:07:00";r[@"amount"]=@915;
    r[@"note"]=@"A,中文\"测试\"\n下一行";r[@"sub"]=@"🍦";r[@"coupon"]=@1500;
    NSArray *rows=csvRead([makeCSV(@[r,r]) dataUsingEncoding:4]);
    NSDictionary *csv=previewTable(rows,[NSArray array]);
    if(!canSync(csv)||[csv[@"rows"] count]!=2||!sameTransaction(csv[@"rows"][0],r))return NO;
    if([previewTable(rows,@[r])[@"rows"] count]!=1||[previewTable(rows,@[r,r])[@"rows"] count]!=0)return NO;
    NSMutableDictionary *sent=newRow();sent[@"sent"]=@"2026-01-04";sent[@"date"]=@"2024-02-29 12:00:50";
    sent[@"amount"]=@1500;sent[@"category"]=@"三餐";sent[@"note"]=@"先记";
    NSMutableDictionary *localRefund=newRow();localRefund[@"type"]=@"退款";localRefund[@"amount"]=@150;
    localRefund[@"ref"]=sent[@"id"];localRefund[@"category"]=@"三餐";
    NSArray *sentBook=@[sent,localRefund];
    NSDictionary *proposed=previewTable(@[h,a],sentBook);
    if([proposed[@"candidates"] count]!=1||[combineRows(proposed,sentBook,YES,NO) count]!=3)return NO;
    NSDictionary *linked=planLinkingConfirmedReturns(proposed);
    NSArray *post=combineRows(linked,sentBook,YES,NO);
    if(!reconciles(linked,post,2,YES,NO)||post.count!=2||N(statistics(post)[@"linked"])!=1)return NO;
    if(N(previewTable(@[h,a],post)[@"repeat"])!=1)return NO;
    if([previewTable(@[h,a,b],sentBook)[@"candidates"] count])return NO;
    return YES;
}
int main(int argc,char **argv){
    @autoreleasepool{
        _setmode(_fileno(stdin),_O_BINARY);
        _setmode(_fileno(stdout),_O_BINARY);
        VERIFY(syncScenarios());
        NSData *source=readPipe();
        NSArray *matrix=source.length>2&&((const unsigned char *)source.bytes)[0]=='P'?[[SheetReader new] read:source]:csvRead(source);
        VERIFY(matrix.count>1);
        NSDictionary *plan=previewTable(matrix,[NSArray array]);
        VERIFY(canSync(plan));
        NSArray *fresh=combineRows(plan,[NSArray array],YES,NO);
        VERIFY(reconciles(plan,fresh,0,YES,NO));
        // Exercise the same atomic two-slot writer as iOS in an isolated temp folder.
        if(argc!=2)return 5;
        LedgerDirectory=[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
        Demo=NO;Book=blankBook();
        NSDictionary *batch=mergePatch(plan,Book,@"Verification.xlsx",YES,NO);
        VERIFY(batch&&commit(batch));
        VERIFY([Book[@"history"] count]==1&&N(Book[@"history"][0][@"count"])==(NSInteger)fresh.count);
        NSData *disk=[NSData dataWithContentsOfURL:slot(N(Book[@"revision"]))];
        VERIFY(disk.length>0);
        NSDictionary *onDisk=[NSJSONSerialization JSONObjectWithData:disk options:0 error:0];
        VERIFY(validBook(onDisk)&&[Book isEqual:onDisk]);
        Book=onDisk;
        NSData *encoded=[NSJSONSerialization dataWithJSONObject:Book options:0 error:0];
        VERIFY(encoded);
        Book=[NSJSONSerialization JSONObjectWithData:encoded options:0 error:0];
        VERIFY(validBook(Book));
        VERIFY(reconciles(plan,ROWS,0,YES,NO));
        NSDictionary *again=previewTable(matrix,ROWS);
        VERIFY(canSync(again)&&[again[@"rows"] count]==0&&updateCount(again,YES,YES)==0&&N(again[@"repeat"])==(NSInteger)ROWS.count);
        // Previous releases stored parsed values but no original source dictionary.
        NSMutableArray *oldRows=[NSMutableArray new];
        for(NSDictionary *record in ROWS){
            NSMutableDictionary *old=[record mutableCopy];[old removeObjectForKey:@"source"];[oldRows addObject:old];
        }
        NSMutableDictionary *oldBook=[Book mutableCopy];oldBook[@"rows"]=oldRows;
        NSDictionary *legacy=previewTable(matrix,oldRows);
        VERIFY(canSync(legacy)&&N(legacy[@"hydrate"])==(NSInteger)ROWS.count);
        NSDictionary *upgrade=mergePatch(legacy,oldBook,@"upgrade.xlsx",YES,NO);
        VERIFY([upgrade[@"rows"] isEqual:ROWS]);
        // A source subset must not delete any other records or local user edits.
        NSDictionary *partial=previewTable(@[matrix.firstObject,matrix[1]],ROWS);
        VERIFY(N(partial[@"repeat"])==1&&[combineRows(partial,ROWS,YES,NO) isEqual:ROWS]);
        NSDictionary *copyOfBook=Book;
        NSMutableDictionary *userEntry=newRow();userEntry[@"amount"]=@1250;userEntry[@"from"]=@"测试";
        VERIFY(saveRow(userEntry,NO)&&ROWS.count==fresh.count+1);
        VERIFY(saveRow(userEntry,YES)&&[ROWS isEqual:copyOfBook[@"rows"]]);
        VERIFY([[NSData dataWithContentsOfURL:slot(0)] length]&&[[NSData dataWithContentsOfURL:slot(1)] length]);
        NSString *csv=makeCSV(ROWS);
        NSArray *exported=csvRead([csv dataUsingEncoding:4]);
        NSDictionary *back=previewTable(exported,[NSArray array]);
        VERIFY(canSync(back));
        NSUInteger compared=0;
        for(NSDictionary *r in ROWS){
            if(EQ(r[@"type"],@"退款"))continue;
            VERIFY(compared<[back[@"rows"] count]);
            NSDictionary *b=back[@"rows"][compared++];
            VERIFY(EQ(lineFor(r),lineFor(b))&&CENTS(b)==CENTS(r));
        }
        VERIFY(compared==[back[@"rows"] count]);
        NSDictionary *answer=@{@"rows":ROWS,@"stats":statistics(ROWS),@"duplicates":again[@"repeat"],@"templateRows":@(compared),@"templateCSV":csv,@"accounts":accounts(),@"hydrated":legacy[@"hydrate"]};
        NSData *out=[NSJSONSerialization dataWithJSONObject:answer options:0 error:0];
        VERIFY(out.length>0);
        fwrite(out.bytes,1,out.length,stdout);
        return 0;
    }
}
