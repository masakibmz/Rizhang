#pragma once
#import "../native-ios/BackupStore.h"

static int checkDamagedArchives(NSURL *directory){
    NSFileManager *fs=[NSFileManager defaultManager];
    NSURL *folder=archiveFolder(directory);
    NSMutableArray *names=[NSMutableArray new],*damaged=[NSMutableArray new];
    NSMutableDictionary *sample=[blankBook() mutableCopy];
    for(NSInteger i=0;i<6;i++){
        sample[@"budget"]=@(100+i);
        NSData *json=portableBackup(sample);
        NSDictionary *saved=storeArchive(directory,json,1700000000+i*86400);
        TEST(saved&&[json isEqualToData:readArchive(directory,saved[@"name"])]);
        [names addObject:saved[@"name"]];
        if(i==2){
            // Damage two newer copies differently. Neither should displace
            // the oldest still-recoverable copy on the next two rotations.
            for(int j=1;j<=2;j++){
                NSURL *url=[folder URLByAppendingPathComponent:names[j]];
                NSMutableData *file=[[NSData dataWithContentsOfURL:url] mutableCopy];
                TEST(file.length>RZArchiveHeader);
                unsigned char *bytes=file.mutableBytes;
                if(j==1)bytes[RZArchiveHeader]^=1;
                else putArchive32(bytes+4,get32(bytes+4)+1);
                TEST([file writeToURL:url atomically:YES]&&!readArchive(directory,names[j]));
                [damaged addObject:file];
            }
        }
        if(i<3)continue;
        NSArray *list=archiveList(directory);
        NSUInteger healthy=0;
        for(NSDictionary *entry in list){
            NSData *bytes=readArchive(directory,entry[@"name"]);
            if(bytes){TEST(checkedPortableJSON(bytes));healthy++;}
        }
        TEST(healthy==(i==3?2:3)&&list.count==healthy+2);
        NSURL *oldest=[folder URLByAppendingPathComponent:names[0]];
        TEST([fs fileExistsAtPath:oldest.path]==(i<5));
        if(i<5)TEST(N(checkedPortableJSON(readArchive(directory,names[0]))[@"budget"])==100);
        for(int j=1;j<=2;j++){
            NSURL *file=[folder URLByAppendingPathComponent:names[j]];
            TEST([damaged[j-1] isEqualToData:[NSData dataWithContentsOfURL:file]]);
        }
    }
    return 0;
}
static int checkArchiveRetention(void){
    TEST(Demo);
    NSURL *temp=[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES];
    NSString *name=F(@"rizhang-retention-test-%@",[[NSUUID UUID] UUIDString]);
    NSURL *directory=[temp URLByAppendingPathComponent:name];
    NSFileManager *fs=[NSFileManager defaultManager];
    TEST(![fs fileExistsAtPath:directory.path]);
    TEST([fs createDirectoryAtURL:directory withIntermediateDirectories:NO attributes:nil error:0]);
    int result=checkDamagedArchives(directory);
    TEST([fs removeItemAtURL:directory error:0]&&![fs fileExistsAtPath:directory.path]);
    TEST(!result);
    puts("PASS: damaged payload and header preserved, oldest good backup retained until three newer verified archives exist");
    return 0;
}
