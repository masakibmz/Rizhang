#pragma once
#import "Workbook.h"
#if !__has_include(<zlib.h>)
extern unsigned long compressBound(unsigned long);
extern int compress2(unsigned char *,unsigned long *,const unsigned char *,unsigned long,int);
extern int uncompress(unsigned char *,unsigned long *,const unsigned char *,unsigned long);
#endif

// Private archives compress the same JSON the user can share. A fixed-size
// envelope bounds allocation and detects a truncated file before decompression.
enum { RZArchiveHeader=16,RZKeepArchives=3,RZRetrySeconds=3600 };
static NSInteger backupInterval(NSInteger value){return value==1||value==7?value:0;}
static BOOL backupDue(NSInteger days,NSInteger now,NSInteger saved,NSInteger failed){
    if(!backupInterval(days)||now<=0)return NO;
    if(failed>0&&failed<=now&&now-failed<RZRetrySeconds)return NO;
    return !saved||saved>now||now-saved>=days*86400;
}
static BOOL hasBackupContent(NSDictionary *snapshot){
    for(NSString *key in @[@"rows",@"trash",@"adjustments",@"wallet",@"balances",@"debtBases",@"history",
                            @"savingGoals",@"savingPlans",@"savingJournal",@"categoryPrefs",@"extraCats",@"extraItems",
                            @"removedAccounts",@"purgedAccounts",@"pendingExpenses",@"cardOrder",@"myGames",@"hiddenCards",@"worthExcluded"]){
        id value=snapshot[key];
        if([value respondsToSelector:@selector(count)]&&[value count])return YES;
    }
    return N(snapshot[@"budget"])>0||text(snapshot[@"account"]).length>0;
}
static void putArchive32(unsigned char *out,unsigned value){
    for(int i=0;i<4;i++)out[i]=(unsigned char)(value>>(8*i));
}
static NSData *packArchive(NSData *json){
    if(!json.length||json.length>RZMaxBackup)return nil;
    unsigned long capacity=compressBound((unsigned long)json.length);
    NSMutableData *file=[NSMutableData dataWithLength:RZArchiveHeader+capacity];
    unsigned char *p=file.mutableBytes;
    if(!p||compress2(p+RZArchiveHeader,&capacity,json.bytes,(unsigned long)json.length,6)!=0)return nil;
    p[0]='R';p[1]='Z';p[2]='B';p[3]=1;
    putArchive32(p+4,(unsigned)json.length);putArchive32(p+8,(unsigned)capacity);
    putArchive32(p+12,(unsigned)crc32(0,p+RZArchiveHeader,(unsigned)capacity));
    [file setLength:RZArchiveHeader+capacity];return file;
}
static NSData *unpackArchive(NSData *file){
    if(file.length<=RZArchiveHeader||file.length>RZArchiveHeader+compressBound(RZMaxBackup))return nil;
    const unsigned char *p=file.bytes;
    if(p[0]!='R'||p[1]!='Z'||p[2]!='B'||p[3]!=1)return nil;
    unsigned long raw=get32(p+4),packed=get32(p+8);
    if(!raw||raw>RZMaxBackup||packed!=file.length-RZArchiveHeader||
       get32(p+12)!=crc32(0,p+RZArchiveHeader,(unsigned)packed))return nil;
    NSMutableData *json=[NSMutableData dataWithLength:raw];
    unsigned long size=raw;
    if(!json||uncompress(json.mutableBytes,&size,p+RZArchiveHeader,packed)!=0||size!=raw)return nil;
    return json;
}
static NSDictionary *checkedPortableJSON(NSData *json){
    if(!json.length||json.length>RZMaxBackup)return nil;
    NSDictionary *backup=[NSJSONSerialization JSONObjectWithData:json options:0 error:0];
    return validPortableBackup(backup)?backup:nil;
}
static NSURL *archiveFolder(NSURL *directory){
    return [directory URLByAppendingPathComponent:@"LocalArchives"];
}
// No path components from a ledger or imported file are ever used here.
static BOOL validArchiveName(NSString *name){
    if(text(name).length!=58||![name hasPrefix:@"rzb-"]||![name hasSuffix:@".rzb"]||
       [name characterAtIndex:17]!='-'||!validPhotoKey(piece(name,18,36)))return NO;
    for(int i=4;i<17;i++){
        unichar c=[name characterAtIndex:i];if(c<'0'||c>'9')return NO;
    }
    return YES;
}
static NSInteger archiveSeconds(NSString *name){
    return validArchiveName(name)?N(piece(name,4,13))/1000:0;
}
static NSUInteger archiveSize(NSURL *url){
    NSDictionary *info=[[NSFileManager defaultManager] attributesOfItemAtPath:url.path error:0];
    return EQ(text(info[@"NSFileType"]),@"NSFileTypeRegular")?(NSUInteger)N(info[@"NSFileSize"]):0;
}
static NSArray *archiveList(NSURL *directory){
    NSURL *folder=archiveFolder(directory);
    if(!folder)return nil;
    NSFileManager *fs=[NSFileManager defaultManager];
    if(![fs fileExistsAtPath:folder.path])return [NSArray array];
    NSArray *names=[fs contentsOfDirectoryAtPath:folder.path error:0];
    if(!names)return nil;
    NSMutableArray *entries=[NSMutableArray new];
    for(NSString *name in names)if(validArchiveName(name)){
        NSURL *url=[folder URLByAppendingPathComponent:name];
        NSUInteger bytes=archiveSize(url);
        if(bytes)[entries addObject:@{@"name":name,@"time":@(archiveSeconds(name)),@"size":@(bytes)}];
    }
    return [entries sortedArrayUsingComparator:^NSComparisonResult(NSDictionary *a,NSDictionary *b){
        return [b[@"name"] compare:a[@"name"]];
    }];
}
static NSData *readArchive(NSURL *directory,NSString *name){
    if(!directory||!validArchiveName(name))return nil;
    NSURL *url=[archiveFolder(directory) URLByAppendingPathComponent:name];
    NSUInteger size=archiveSize(url);
    if(size<=RZArchiveHeader||size>RZArchiveHeader+compressBound(RZMaxBackup))return nil;
    return unpackArchive([NSData dataWithContentsOfURL:url]);
}
static NSDictionary *storeArchive(NSURL *directory,NSData *json,double now){
    if(!directory||now<=0||now>=1.e10)return nil;
    @autoreleasepool{if(!checkedPortableJSON(json))return nil;}
    NSURL *folder=archiveFolder(directory);
    NSFileManager *fs=[NSFileManager defaultManager];
    if(![fs createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:0])return nil;
    NSString *unique=[[NSUUID UUID] UUIDString];
    NSString *name=F(@"rzb-%013lld-%@.rzb",(long long)(now*1000),unique);
    if(!validArchiveName(name))return nil;
    NSURL *temp=[folder URLByAppendingPathComponent:F(@".pending-%@",unique)];
    NSURL *file=[folder URLByAppendingPathComponent:name];
    NSUInteger size=0;
    @autoreleasepool{
        NSData *encoded=packArchive(json);
        if(!encoded||![encoded writeToURL:temp atomically:YES])return nil;
        size=encoded.length;
    }
    BOOL verified=NO;
    @autoreleasepool{
        NSData *readBack=[NSData dataWithContentsOfURL:temp];
        verified=[json isEqualToData:unpackArchive(readBack)];
    }
    if(!verified||![fs moveItemAtURL:temp toURL:file error:0]){
        [fs removeItemAtURL:temp error:0];return nil;
    }
    // Only rotate after publishing the new verified archive. Older JSON and
    // photos were checked on creation. Recheck the envelope, CRC and zlib
    // stream one at a time, without decoding all the historic JPEGs again.
    NSArray *entries=archiveList(directory);
    if(entries.count>RZKeepArchives){
        NSUInteger kept=1;
        for(NSDictionary *entry in entries)@autoreleasepool{
            NSString *old=entry[@"name"];
            if(EQ(old,name))continue;
            NSURL *prior=[folder URLByAppendingPathComponent:old];
            // An unreadable or changed file neither displaces a healthy
            // backup nor authorizes us to remove it.
            if(!readArchive(directory,old)||archiveSize(prior)!=(NSUInteger)N(entry[@"size"]))continue;
            if(kept++>=RZKeepArchives)[fs removeItemAtURL:prior error:0];
        }
    }
    return @{@"name":name,@"size":@(size),@"jsonSize":@(json.length),@"time":@(archiveSeconds(name))};
}
