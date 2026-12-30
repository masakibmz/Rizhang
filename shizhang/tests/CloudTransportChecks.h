#pragma once
// Deterministic CloudKit doubles for GNUstep. Exercise the real adapter,
// including its cursor file and real two-slot commits. No iCloud calls,
// platform preferences, entitlements or user data are used by this harness.
#import "../native-ios/CloudSync.h"

static NSInteger testSequence,testBatches,testFetches,testEnabled;
static BOOL rejectSave,expireToken,wrongPolicy,holdFetch;
static id delayedFetch;
static NSString *testUser;
static NSMutableDictionary *serverRecords,*testPreferences;

@interface RZFakeSettings:NSObject @end
@implementation RZFakeSettings
+ (instancetype)mainBundle{return [self new];}
+ (instancetype)standardUserDefaults{return [self new];}
- (id)objectForInfoDictionaryKey:(NSString *)name{return @"iCloud.invalid.fixture";}
- (NSString *)stringForKey:(NSString *)key{return testPreferences[key];}
- (void)setObject:(id)value forKey:(NSString *)key{testPreferences[key]=value;}
- (void)removeObjectForKey:(NSString *)key{[testPreferences removeObjectForKey:key];}
@end
#import "NavigationChecks.h"
static BOOL writingArchive,archiveReading,saveConfirmation;
static NSInteger backupSetting(NSString *key){return testEnabled;}
static void setBackupSetting(NSString *key,NSInteger v){if(EQ(key,@"rz.cloud.enabled"))testEnabled=v;}
static void runLocal(void (^job)(void)){job();}
static void runUI(void (^job)(void)){job();}
static void refreshPage(void){}

@interface CKServerChangeToken:NSObject
@property NSInteger sequence;
@end
@implementation CKServerChangeToken @end
@interface RZTestCoder:NSObject
@property(strong) NSData *encodedData;
@property BOOL requiresSecureCoding;
@end
@implementation RZTestCoder
- (instancetype)initRequiringSecureCoding:(BOOL)flag{return [super init];}
- (instancetype)initForReadingFromData:(NSData *)data error:(NSError **)error{
    self=[super init];self.encodedData=data;return self;
}
- (void)finishEncoding{}
- (void)finishDecoding{}
+ (NSData *)archivedDataWithRootObject:(CKServerChangeToken *)token requiringSecureCoding:(BOOL)flag error:(NSError **)err{
    return [NSJSONSerialization dataWithJSONObject:@[@(token.sequence)] options:0 error:0];
}
+ (id)unarchivedObjectOfClass:(Class)cls fromData:(NSData *)data error:(NSError **)err{
    CKServerChangeToken *t=[CKServerChangeToken new];
    NSArray *v=[NSJSONSerialization JSONObjectWithData:data options:0 error:0];t.sequence=N(v.firstObject);return t;
}
@end
typedef NSString CKRecordZoneID;
@interface CKRecordZone:NSObject
@property(copy) NSString *zoneID;
@end
@implementation CKRecordZone
- (instancetype)initWithZoneName:(NSString *)name{self=[super init];self.zoneID=name;return self;}
@end
@interface CKRecordID:NSObject
@property(copy) NSString *recordName,*zoneID;
@end
@implementation CKRecordID
- (instancetype)initWithRecordName:(NSString *)name zoneID:(NSString *)zone{
    self=[super init];self.recordName=name;self.zoneID=zone;return self;
}
- (BOOL)isEqual:(CKRecordID *)other{return EQ(other.recordName,self.recordName)&&EQ(other.zoneID,self.zoneID);}
@end
@interface CKRecord:NSObject
@property(strong) CKRecordID *recordID;
@property(copy) NSString *recordType;
@property NSInteger tag;
@property(strong) NSData *payload;
@end
@implementation CKRecord
- (instancetype)initWithRecordType:(NSString *)name recordID:(CKRecordID *)uid{
    self=[super init];self.recordID=uid;self.recordType=name;return self;
}
- (instancetype)initWithCoder:(RZTestCoder *)coder{
    NSArray *items=[NSJSONSerialization JSONObjectWithData:coder.encodedData options:0 error:0];
    self=[self initWithRecordType:items[0] recordID:[[CKRecordID alloc]initWithRecordName:items[1] zoneID:items[2]]];
    self.tag=N(items[3]);return self;
}
- (void)encodeSystemFieldsWithCoder:(RZTestCoder *)coder{
    coder.encodedData=[NSJSONSerialization dataWithJSONObject:@[self.recordType,self.recordID.recordName,self.recordID.zoneID,@(self.tag)] options:0 error:0];
}
- (id)objectForKey:(NSString *)key{return self.payload;}
- (void)setObject:(id)value forKey:(NSString *)key{self.payload=value;}
@end
@interface CKFetchRecordZoneChangesConfiguration:NSObject
@property(strong) CKServerChangeToken *previousServerChangeToken;
@end
@implementation CKFetchRecordZoneChangesConfiguration @end
@interface CKFetchRecordZoneChangesOperation:NSObject
@property(strong) CKServerChangeToken *previous;
@property(copy) NSString *zone;
@property BOOL fetchAllChanges;
@property(copy) void (^recordWasChangedBlock)(CKRecordID *,CKRecord *,NSError *);
@property(copy) void (^recordWithIDWasDeletedBlock)(CKRecordID *,NSString *);
@property(copy) void (^recordZoneFetchCompletionBlock)(CKRecordZoneID *,CKServerChangeToken *,NSData *,BOOL,NSError *);
@property(copy) void (^fetchRecordZoneChangesCompletionBlock)(NSError *);
@end
@implementation CKFetchRecordZoneChangesOperation
- (instancetype)initWithRecordZoneIDs:(NSArray *)ids configurationsByRecordZoneID:(NSDictionary *)configs{
    self=[super init];self.zone=ids[0];self.previous=[configs[self.zone] previousServerChangeToken];return self;
}
- (void)execute{
    testFetches++;
    if(expireToken&&self.previous){
        expireToken=NO;
        NSError *error=[NSError errorWithDomain:@"fixture" code:21 userInfo:nil];
        self.recordZoneFetchCompletionBlock(self.zone,nil,nil,NO,error);
        self.fetchRecordZoneChangesCompletionBlock(error);return;
    }
    for(NSString *uid in serverRecords){
        CKRecord *r=serverRecords[uid];
        if(r.tag>self.previous.sequence)self.recordWasChangedBlock(r.recordID,r,nil);
    }
    CKServerChangeToken *t=[CKServerChangeToken new];t.sequence=testSequence;
    self.recordZoneFetchCompletionBlock(self.zone,t,nil,NO,nil);
    self.fetchRecordZoneChangesCompletionBlock(nil);
}
@end
@interface CKModifyRecordsOperation:NSObject
@property(copy) NSArray *records;
@property NSInteger savePolicy;
@property BOOL atomic;
@property(copy) void (^modifyRecordsCompletionBlock)(NSArray *,NSArray *,NSError *);
@end
@implementation CKModifyRecordsOperation
- (instancetype)initWithRecordsToSave:(NSArray *)items recordIDsToDelete:(NSArray *)ids{
    self=[super init];self.records=items;return self;
}
- (void)execute{
    testBatches++;
    if(!self.atomic||self.savePolicy!=0||self.records.count>80)wrongPolicy=YES;
    for(CKRecord *r in self.records){
        CKRecord *old=serverRecords[r.recordID.recordName];
        if(rejectSave||old.tag!=r.tag){
            self.modifyRecordsCompletionBlock(nil,nil,[NSError errorWithDomain:@"fixture" code:14 userInfo:nil]);return;
        }
    }
    for(CKRecord *r in self.records){r.tag=++testSequence;serverRecords[r.recordID.recordName]=r;}
    self.modifyRecordsCompletionBlock(self.records,nil,nil);
}
@end
@interface CKDatabase:NSObject @end
@implementation CKDatabase
- (void)saveRecordZone:(CKRecordZone *)zone completionHandler:(void (^)(CKRecordZone *,NSError *))done{done(zone,nil);}
- (void)addOperation:(id)operation{
    if(holdFetch&&[operation isKindOfClass:[CKFetchRecordZoneChangesOperation class]]){delayedFetch=operation;return;}
    [operation execute];
}
@end
@interface CKContainer:NSObject @end
@implementation CKContainer
+ (instancetype)containerWithIdentifier:(NSString *)name{return [self new];}
- (CKDatabase *)privateCloudDatabase{return [CKDatabase new];}
- (void)fetchUserRecordIDWithCompletionHandler:(void (^)(CKRecordID *,NSError *))done{
    done([[CKRecordID alloc]initWithRecordName:testUser zoneID:@"account"],nil);
}
@end

#define NSKeyedArchiver RZTestCoder
#define NSKeyedUnarchiver RZTestCoder
#define NSBundle RZFakeSettings
#define NSUserDefaults RZFakeSettings
#define LedgerScreen UIViewController
#import "../native-ios/CloudKitTransport.h"
#undef LedgerScreen
#undef NSUserDefaults
#undef NSBundle
#undef NSKeyedUnarchiver
#undef NSKeyedArchiver

static int checkCloudTransport(void){
    TEST(Demo);
    cancelCloudJobs();Demo=NO;cloudForeground=YES;testEnabled=1;testUser=@"mock-user";
    Tabs=[UIViewController new];
    UINavigationController *nav=[UINavigationController new];Tabs.selectedViewController=nav;
    [nav pushViewController:[UIViewController new] animated:NO];
    TEST(cloudCanPublish());
    pushPage(nav.topViewController,[UIViewController new]);TEST(!cloudCanPublish());
    cloudPanel=nav.topViewController;TEST(cloudCanPublish());
    Tabs.presentedViewController=[RZPageSheet new];TEST(!cloudCanPublish());
    Tabs=nil;cloudPanel=nil;
    testPreferences=[NSMutableDictionary new];serverRecords=[NSMutableDictionary new];
    LedgerDirectory=[[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES] URLByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
    NSFileManager *fs=[NSFileManager defaultManager];
    TEST([fs createDirectoryAtURL:LedgerDirectory withIntermediateDirectories:NO attributes:nil error:0]);
    TEST(openBookDirectory());
    NSMutableArray *items=[NSMutableArray new];
    for(int i=0;i<91;i++){
        NSMutableDictionary *r=newRow();r[@"id"]=F(@"Synthetic-%d",i);r[@"amount"]=@(101+i);
        [items addObject:[r copy]];
    }
    TEST(commit(@{@"rows":[items copy]}));
    [[RZCloudRun new] begin];
    TEST(!cloudBusy&&testBatches==2&&serverRecords.count==91&&testSequence==91&&!wrongPolicy);
    TEST(N(readBookJSON(cloudProgressFile())[@"cursor"])==1);
    [[RZCloudRun new] begin];TEST(testBatches==2&&testSequence==91);
    NSInteger pulls=testFetches;expireToken=YES;
    [[RZCloudRun new] begin];TEST(testFetches==pulls+2&&!expireToken&&testSequence==91);
    NSMutableDictionary *edit=[items[0] mutableCopy];edit[@"amount"]=@456;
    TEST(saveRow(edit,NO));
    NSData *cursorBytes=[NSData dataWithContentsOfURL:cloudProgressFile()];
    rejectSave=YES;[[RZCloudRun new] begin];
    TEST(!cloudBusy&&testSequence==91&&[cursorBytes isEqualToData:[NSData dataWithContentsOfURL:cloudProgressFile()]]);
    TEST(CENTS(cloudRowsByID(readLedgerSlots(activeLedgerDirectory()))[edit[@"id"]])==456);
    rejectSave=NO;[[RZCloudRun new] begin];
    TEST(testSequence==92&&N(readBookJSON(cloudProgressFile())[@"cursor"])==2);
    CKRecord *server=serverRecords[edit[@"id"]];
    NSMutableDictionary *incoming=[[NSJSONSerialization JSONObjectWithData:server.payload options:0 error:0] mutableCopy];
    NSMutableDictionary *row=[incoming[@"row"] mutableCopy],*clock=[incoming[@"version"] mutableCopy];
    row[@"amount"]=@1205;clock[@"updatedAt"]=@(N(clock[@"updatedAt"])+1);
    incoming[@"row"]=row;incoming[@"version"]=clock;
    server.payload=[NSJSONSerialization dataWithJSONObject:incoming options:0 error:0];server.tag=++testSequence;
    [[RZCloudRun new] begin];
    TEST(CENTS(cloudRowsByID(Book)[edit[@"id"]])==1205&&testSequence==93&&N(Book[@"revision"])==3);
    TEST(saveRow(cloudRowsByID(Book)[edit[@"id"]],YES));
    [[RZCloudRun new] begin];TEST(testSequence==94&&!wrongPolicy);
    CKRecord *deleted=serverRecords[edit[@"id"]];
    NSDictionary *marker=[NSJSONSerialization JSONObjectWithData:deleted.payload options:0 error:0];
    TEST(!marker[@"row"]&&marker[@"version"][@"deletedAt"]);
    holdFetch=YES;[[RZCloudRun new] begin];TEST(cloudBusy&&delayedFetch);
    NSDictionary *saved=Book;cursorBytes=[NSData dataWithContentsOfURL:cloudProgressFile()];
    // Simulate switching books while a zone-change response is in flight.
    cancelCloudJobs();BookEpoch++;holdFetch=NO;
    [delayedFetch execute];delayedFetch=nil;
    TEST(!cloudBusy&&Book==saved&&[cursorBytes isEqualToData:[NSData dataWithContentsOfURL:cloudProgressFile()]]);
    testUser=@"different-icloud-user";pulls=testFetches;
    [[RZCloudRun new] begin];TEST(!testEnabled&&!cloudBusy&&testFetches==pulls);
    TEST([fs removeItemAtURL:LedgerDirectory error:0]);
    cancelCloudJobs();testPreferences=nil;serverRecords=nil;cloudForeground=NO;
    LedgerDirectory=nil;ActiveBookID=nil;BookIndex=nil;Demo=YES;Book=blankBook();clearLedgerCaches();
    puts("CloudKit mock PASS: 91 records, two batches, no echo, token expiry, rejected push, unchanged cursor, replay, remote edit, deletion, stale callback and account guard");
    return 0;
}
