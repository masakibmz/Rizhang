#pragma once
#import "../native-ios/BackupStore.h"

// Generated inputs only. Keep all filesystem effects below the fresh
// directory owned by checkArchiveStore, even when an assertion fails.
static int checkArchiveFiles(NSURL *directory,NSData *json){
    NSFileManager *fs=[NSFileManager defaultManager];
    NSURL *folder=archiveFolder(directory);
    TEST(archiveList(directory).count==0);
    TEST([fs createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:0]);
    NSData *marker=[@"untouched" dataUsingEncoding:4];
    NSArray *foreign=@[@"manual.rzb",@".pending-user",@"rzb-1234567890123-not-an-archive.rzb",@"note.txt"];
    for(NSString *name in foreign){
        TEST(!validArchiveName(name));
        TEST([marker writeToURL:[folder URLByAppendingPathComponent:name] atomically:YES]);
    }
    // Even a folder with a valid archive-shaped name must never be pruned.
    NSString *lookalike=F(@"rzb-0000000001000-%@.rzb",[[NSUUID UUID] UUIDString]);
    NSURL *nested=[folder URLByAppendingPathComponent:lookalike];
    NSURL *unrelated=[nested URLByAppendingPathComponent:@"untouched.txt"];
    TEST(validArchiveName(lookalike));
    TEST([fs createDirectoryAtURL:nested withIntermediateDirectories:NO attributes:nil error:0]);
    TEST([marker writeToURL:unrelated atomically:YES]);
    TEST(!archiveList(directory).count&&!readArchive(directory,lookalike));
    TEST(!readArchive(directory,@"../note.txt")&&!readArchive(directory,@"manual.rzb"));
    TEST(!storeArchive(directory,json,0)&&!storeArchive(directory,json,1.e10));
    NSMutableArray *saved=[NSMutableArray new];
    NSInteger now=1700000000;
    for(int i=0;i<5;i++)@autoreleasepool{
        NSInteger date=now+i*86400;
        NSDictionary *stored=storeArchive(directory,json,date+.25);
        TEST(stored&&N(stored[@"time"])==date&&validArchiveName(stored[@"name"]));
        TEST(N(stored[@"jsonSize"])==json.length&&N(stored[@"size"])>RZArchiveHeader);
        [saved insertObject:stored atIndex:0];
        NSArray *list=archiveList(directory);
        TEST(list.count==(i+1<RZKeepArchives?i+1:RZKeepArchives));
        for(NSUInteger j=0;j<list.count;j++){
            TEST(EQ(list[j][@"name"],saved[j][@"name"]));
            TEST(N(list[j][@"size"])==N(saved[j][@"size"]));
        }
    }
    NSURL *reopened=[NSURL fileURLWithPath:directory.path isDirectory:YES];
    NSArray *prior=archiveList(reopened);
    TEST(prior.count==3&&!readArchive(reopened,saved[3][@"name"])&&!readArchive(reopened,saved[4][@"name"]));
    for(NSDictionary *entry in prior){
        NSData *bytes=readArchive(reopened,entry[@"name"]);
        TEST([bytes isEqualToData:json]&&checkedPortableJSON(bytes));
    }
    // A syntactically correct JSON with an outdated checksum must not
    // displace a good archive or trigger retention pruning.
    NSMutableDictionary *bad=[checkedPortableJSON(json) mutableCopy];
    bad[@"budget"]=@999;
    NSData *invalid=[NSJSONSerialization dataWithJSONObject:bad options:0 error:0];
    TEST(!checkedPortableJSON(invalid)&&!storeArchive(directory,invalid,now+600000));
    TEST(!storeArchive(directory,marker,now+600001)&&[prior isEqual:archiveList(directory)]);
    TEST(!storeArchive([folder URLByAppendingPathComponent:@"note.txt"],json,now+600002));
    TEST([prior isEqual:archiveList(directory)]);
    for(NSString *name in foreign)TEST([[NSData dataWithContentsOfURL:[folder URLByAppendingPathComponent:name]] isEqualToData:marker]);
    TEST([[NSData dataWithContentsOfURL:unrelated] isEqualToData:marker]);
    NSString *newest=prior[0][@"name"];
    NSURL *file=[folder URLByAppendingPathComponent:newest];
    NSMutableData *broken=[[NSData dataWithContentsOfURL:file] mutableCopy];
    ((unsigned char *)broken.mutableBytes)[RZArchiveHeader]^=1;
    TEST([broken writeToURL:file atomically:YES]&&!readArchive(reopened,newest));
    TEST([readArchive(reopened,prior[1][@"name"]) isEqualToData:json]);
    return 0;
}
static int checkArchiveStore(void){
    TEST(Demo);
    NSInteger now=1700000000;
    TEST(!backupDue(0,now,0,0)&&!backupDue(2,now,0,0)&&!backupDue(1,0,0,0));
    TEST(backupDue(1,now,0,0)&&backupDue(7,now,0,0)&&backupDue(1,now,now+1,0));
    for(int days=1;days<=7;days+=6){
        TEST(!backupDue(days,now,now-days*86400+1,0));
        TEST(backupDue(days,now,now-days*86400,0));
        TEST(!backupDue(days,now,0,now-RZRetrySeconds+1));
        TEST(backupDue(days,now,0,now-RZRetrySeconds));
    }
    TEST(!hasBackupContent(blankBook()));
    TEST(!packArchive(nil)&&!packArchive([NSData data])&&!unpackArchive([NSData data]));
    TEST(!unpackArchive([NSMutableData dataWithLength:RZArchiveHeader]));
    @autoreleasepool{
        // Use a compressible buffer to exercise the real allocation boundary.
        NSMutableData *largest=[NSMutableData dataWithLength:RZMaxBackup];
        NSData *bounded=packArchive(largest);
        TEST(bounded&&[unpackArchive(bounded) isEqualToData:largest]);
        [largest setLength:RZMaxBackup+1];
        TEST(!packArchive(largest)&&!checkedPortableJSON(largest));
    }
    NSMutableDictionary *fixture=[blankBook() mutableCopy];
    NSMutableArray *rows=[NSMutableArray new];
    NSDictionary *base=[newRow() copy];
    for(int i=0;i<512;i++){
        NSMutableDictionary *r=[base mutableCopy];
        r[@"id"]=F(@"synthetic-%04d",i);r[@"date"]=F(@"2024-04-%02d 09:%02d:00",i%28+1,i%60);
        r[@"amount"]=@(100+i*7);r[@"note"]=@"仅用于测试的午餐";r[@"from"]=@"测试现金";
        [rows addObject:[r copy]];
    }
    fixture[@"rows"]=sortedRows(rows);TEST(hasBackupContent(fixture));
    NSData *json=portableBackup(fixture),*packed=packArchive(json);
    TEST(json&&packed&&packed.length<json.length&&[unpackArchive(packed) isEqualToData:json]);
    TEST(checkedPortableJSON(json)&&!unpackArchive(json));
    printf("Archive fixture: 512 synthetic rows, JSON %lu bytes, packed %lu bytes\n",
        (unsigned long)json.length,(unsigned long)packed.length);
    for(int i=0;i<=RZArchiveHeader;i++){
        NSMutableData *modified=[packed mutableCopy];
        ((unsigned char *)modified.mutableBytes)[i]^=1;
        TEST(!unpackArchive(modified));
    }
    NSMutableData *modified=[packed mutableCopy];
    putArchive32((unsigned char *)modified.mutableBytes+4,RZMaxBackup+1);
    TEST(!unpackArchive(modified));
    TEST(!unpackArchive([packed subdataWithRange:NSMakeRange(0,packed.length-1)]));
    NSURL *tmp=[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES];
    NSString *name=F(@"rizhang-archive-test-%@",[[NSUUID UUID] UUIDString]);
    NSURL *directory=[tmp URLByAppendingPathComponent:name];
    NSFileManager *fs=[NSFileManager defaultManager];
    TEST(![fs fileExistsAtPath:directory.path]);
    TEST([fs createDirectoryAtURL:directory withIntermediateDirectories:NO attributes:nil error:0]);
    int result=checkArchiveFiles(directory,json);
    TEST([fs removeItemAtURL:directory error:0]&&![fs fileExistsAtPath:directory.path]);
    TEST(result==0);
    puts("Archive PASS: cadence, retries, limits, corruption, disk reload, three copies, failure rollback and unrelated files");
    return 0;
}
