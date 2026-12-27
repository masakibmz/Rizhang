// GNUstep harness. Synthetic rows only. No device, IPA or installation data.
#import <Foundation/Foundation.h>
@interface NSCalendar (AppleSignatures)
- (NSDate *)dateByAddingUnit:(NSUInteger)u value:(NSInteger)n toDate:(NSDate *)d options:(NSUInteger)o;
@end
@interface NSURL (AppleSignatures)
- (BOOL)setResourceValue:(id)v forKey:(NSString *)key error:(NSError **)err;
@end
#import "../../native-ios/Ledger.h"
#import "../../native-ios/RZData.h"
#import "../../native-ios/CloudSync.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"interop failure at %d\n",__LINE__);return 2;}}while(0)
int main(int argc,char **argv){
    @autoreleasepool{
        if(argc!=3)return 1;
        NSString *mode=[NSString stringWithUTF8String:argv[1]];
        NSURL *dir=[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[2]] isDirectory:YES];
        Demo=YES;Book=blankBook();Day=today();
        if(EQ(mode,@"write")){
            const unsigned char bytes[]={255,216,1,2,3,255,217};
            NSString *key=writeCardImage([NSData dataWithBytes:bytes length:sizeof bytes]);
            CHECK(key);
            NSMutableDictionary *first=newRow();
            first[@"date"]=@"2025-04-01 06:00:00";first[@"from"]=@"甲";first[@"amount"]=@135;
            first[@"receiptPhotos"]=@[key];first[@"note"]=@"合成数据，🍵";CHECK(saveRow(first,NO));
            NSMutableDictionary *second=newRow();second[@"date"]=@"2025-04-02 07:10:00";second[@"from"]=@"乙";
            NSDictionary *q=fxParse(@"7.2450",second[@"date"]);
            CHECK(saveRow(fxPreparedRow(second,200,@"USD",q),NO));
            CHECK((commit(@{@"maskAmounts":@NO,@"muteEffects":@YES,@"balances":@{@"甲":@8105,@"乙":@5321}})));
            CHECK([portableBackup(Book) writeToURL:[dir URLByAppendingPathComponent:@"native.backup"] atomically:YES]);
            CHECK([cloudDocument(Book,@"default",[[NSUUID UUID] UUIDString],-1) writeToURL:[dir URLByAppendingPathComponent:@"native.sync"] atomically:YES]);
            puts("Native fixture created");
        }else{
            NSData *bytes=[NSData dataWithContentsOfURL:[dir URLByAppendingPathComponent:@"android.backup"]];
            CHECK(bytes.length);
            NSDictionary *backup=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0];
            CHECK(validPortableBackup(backup));
            CHECK(restorePortableBackup(backup));
            CHECK(ROWS.count==3&&sum(ROWS,nil).out==1584&&sum(ROWS,nil).in==12500&&photoReferences(Book).count==1);
            CHECK([readCardImage(photoReferences(Book).firstObject) length]==7);
            NSDictionary *packet=checkedCloudDocument([NSData dataWithContentsOfURL:[dir URLByAppendingPathComponent:@"android.sync"]]);
            CHECK(packet&&N(cloudFilePlan(blankBook(),@"default",packet)[@"changed"])==3);
            puts("PASS: iOS -> Android -> iOS, complete backup CRC, currency lock, timestamps, UTF-8 note, photo remap and sync packet");
        }
    }
    return 0;
}
