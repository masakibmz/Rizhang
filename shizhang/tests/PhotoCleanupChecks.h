#pragma once
#import "../native-ios/PhotoCleanup.h"

static NSURL *testPhotoPath(NSURL *directory,NSString *key){
    return [directory URLByAppendingPathComponent:F(@"pass-%@.jpg",key)];
}
static BOOL writeCleanupSnapshot(NSURL *url,NSDictionary *book){
    NSData *bytes=[NSJSONSerialization dataWithJSONObject:book options:0 error:0];
    return bytes&&[bytes writeToURL:url atomically:YES];
}
static int checkCleanupFolder(NSURL *directory){
    NSFileManager *fs=[NSFileManager defaultManager];
    const unsigned char jpeg[]={255,216,10,20,30,255,217};
    NSData *photo=[NSData dataWithBytes:jpeg length:sizeof jpeg];
    NSData *marker=[@"not a photo" dataUsingEncoding:4];
    NSMutableArray *keys=[NSMutableArray new];
    for(int i=0;i<8;i++)[keys addObject:[[NSUUID UUID] UUIDString]];
    NSString *active=keys[0],*prior=keys[1],*wallet=keys[2],*deleted=keys[3],*unused=keys[4];
    for(int i=0;i<=4;i++)TEST([photo writeToURL:testPhotoPath(directory,keys[i]) atomically:YES]);
    NSURL *orphan=testPhotoPath(directory,unused),*other=testPhotoPath(directory,keys[5]);
    NSURL *nested=testPhotoPath(directory,keys[6]),*wrong=[directory URLByAppendingPathComponent:@"pass-not-a-key.jpg"];
    NSURL *foreign=[directory URLByAppendingPathComponent:@"LocalArchives"];
    TEST([marker writeToURL:other atomically:YES]&&[photo writeToURL:wrong atomically:YES]);
    for(NSURL *dir in @[nested,foreign]){
        TEST([fs createDirectoryAtURL:dir withIntermediateDirectories:NO attributes:nil error:0]);
        TEST([photo writeToURL:testPhotoPath(dir,keys[7]) atomically:YES]);
    }
    NSDate *created=cleanupAttributes(orphan)[@"NSFileModificationDate"];TEST(created);
    NSDate *later=[created dateByAddingTimeInterval:RZPhotoGraceSeconds+10];
    TEST(collectUnusedPhotos(directory,later)==0); // no readable ledger
    NSURL *first=[directory URLByAppendingPathComponent:@"ledger-0.json"];
    NSURL *second=[directory URLByAppendingPathComponent:@"ledger-1.json"];
    NSMutableDictionary *old=[blankBook() mutableCopy],*live=[blankBook() mutableCopy];
    NSMutableDictionary *row=newRow();row[@"receiptPhotos"]=@[prior];row[@"amount"]=@81;
    old[@"rows"]=@[[row copy]];old[@"revision"]=@2;
    row[@"receiptPhotos"]=@[active];live[@"rows"]=@[[row copy]];live[@"revision"]=@3;
    live[@"wallet"]=@{@"示例":@{@"cardArtwork":wallet}};
    row=newRow();row[@"receiptPhotos"]=@[deleted];row[@"amount"]=@72;row[@"deletedAt"]=@"2024-03-02 13:22:00";
    live[@"trash"]=@[[row copy]];
    TEST(writeCleanupSnapshot(second,live));
    TEST([marker writeToURL:first atomically:YES]);
    TEST(collectUnusedPhotos(directory,later)==0&&[fs fileExistsAtPath:orphan.path]);
    NSMutableDictionary *invalid=[old mutableCopy];invalid[@"wallet"]=@{@"示例":@{@"cardArtwork":@"bad-key"}};
    TEST(writeCleanupSnapshot(first,invalid)&&collectUnusedPhotos(directory,later)==0);
    TEST([fs removeItemAtURL:first error:0]);
    TEST([fs createDirectoryAtURL:first withIntermediateDirectories:NO attributes:nil error:0]);
    TEST(collectUnusedPhotos(directory,later)==0&&[fs fileExistsAtPath:orphan.path]);
    TEST([fs removeItemAtURL:first error:0]&&writeCleanupSnapshot(first,old));
    TEST(collectUnusedPhotos(directory,[NSDate date])==0);
    TEST(collectUnusedPhotos(directory,[created dateByAddingTimeInterval:RZPhotoGraceSeconds])==0);
    TEST(collectUnusedPhotos(directory,later)==1&&![fs fileExistsAtPath:orphan.path]);
    for(int i=0;i<4;i++)TEST([[NSData dataWithContentsOfURL:testPhotoPath(directory,keys[i])] isEqualToData:photo]);
    TEST(collectUnusedPhotos(directory,later)==0);
    NSDictionary *slots=@{@"ledger-0.json":cleanupAttributes(first),@"ledger-1.json":cleanupAttributes(second)};
    TEST(cleanupSlotsUnchanged(directory,slots));
    TEST(writeCleanupSnapshot(first,blankBook()));
    TEST(!cleanupSlotsUnchanged(directory,slots));
    // The older transaction photo is eligible only after its slot rotates.
    TEST(collectUnusedPhotos(directory,later)==1&&![fs fileExistsAtPath:testPhotoPath(directory,prior).path]);
    TEST([[NSData dataWithContentsOfURL:other] isEqualToData:marker]&&[[NSData dataWithContentsOfURL:wrong] isEqualToData:photo]);
    for(NSURL *dir in @[nested,foreign])TEST([[NSData dataWithContentsOfURL:testPhotoPath(dir,keys[7])] isEqualToData:photo]);
    return 0;
}
static int checkPhotoCleanup(void){
    TEST(Demo);
    NSURL *root=[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES];
    NSURL *directory=[root URLByAppendingPathComponent:F(@"rizhang-photo-test-%@",[[NSUUID UUID] UUIDString])];
    NSFileManager *fs=[NSFileManager defaultManager];
    TEST(![fs fileExistsAtPath:directory.path]);
    TEST([fs createDirectoryAtURL:directory withIntermediateDirectories:NO attributes:nil error:0]);
    int result=checkCleanupFolder(directory);
    TEST([fs removeItemAtURL:directory error:0]&&![fs fileExistsAtPath:directory.path]);
    TEST(result==0);
    puts("Photo cleanup PASS: both slots, wallet, trash, age boundary, stale and invalid snapshots, strict keys and untouched directories");
    return 0;
}
