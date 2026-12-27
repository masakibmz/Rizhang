#pragma once
#import "CloudSync.h"
// Only the provisioned native Xcode host opts into the container. Merely
// linking CloudKit must never open a container in a free-signing build.
static NSString *cloudContainerName(void){
    return text([[NSBundle mainBundle] objectForInfoDictionaryKey:@"RZCloudContainerIdentifier"]);
}
static BOOL cloudEnabled(void){
    return !Demo&&!ReadError&&ActiveBookID&&cloudContainerName().length&&backupSetting(@"rz.cloud.enabled")==1;
}
static NSURL *cloudProgressFile(void){
    return [activeLedgerDirectory() URLByAppendingPathComponent:@"cloud-state.json"];
}
static void queueCloudSync(BOOL immediate);
static BOOL cloudBusy,cloudRequested,cloudForeground,applyingCloud;
static NSInteger cloudSerial;
static NSString *cloudStatus;
static __weak LedgerScreen *cloudPanel;
static BOOL cloudCanPublish(void){
    if(!cloudForeground||saveConfirmation||writingArchive||archiveReading)return NO;
    UIViewController *shown=Tabs.presentedViewController;
    while(shown.presentedViewController)shown=shown.presentedViewController;
    return !shown||(cloudPanel&&shown==cloudPanel.navigationController);
}
static void cloudNotice(NSString *status){
    cloudStatus=status;
    if(cloudPanel.view.window)[cloudPanel reload];
}
static void cancelCloudJobs(void){
    cloudSerial++;cloudRequested=NO;cloudBusy=NO;cloudStatus=nil;
}
static void resetCloudProgress(void){
    cancelCloudJobs();
    [[NSFileManager defaultManager] removeItemAtURL:cloudProgressFile() error:0];
    setBackupSetting(@"rz.cloud.driveCursor",0);setBackupSetting(@"rz.cloud.last",0);
    [[NSUserDefaults standardUserDefaults] removeObjectForKey:bookPreference(@"rz.cloud.sender")];
}
static NSString *encodeCloudFields(CKRecord *record){
    @try{
        NSKeyedArchiver *coder=[[NSKeyedArchiver alloc]initRequiringSecureCoding:YES];
        [record encodeSystemFieldsWithCoder:coder];[coder finishEncoding];
        return [coder.encodedData base64EncodedStringWithOptions:0];
    }@catch(...){return nil;}
}
static CKRecord *decodeCloudFields(NSString *encoded){
    @try{
        NSData *data=[[NSData alloc]initWithBase64EncodedString:encoded options:0];
        NSKeyedUnarchiver *coder=data?[[NSKeyedUnarchiver alloc]initForReadingFromData:data error:0]:nil;
        if(!coder)return nil;
        coder.requiresSecureCoding=YES;
        CKRecord *r=[[CKRecord alloc]initWithCoder:coder];[coder finishDecoding];return r;
    }@catch(...){return nil;}
}
static CKServerChangeToken *cloudToken(NSString *encoded){
    if(!text(encoded).length)return nil;
    @try{
        NSData *data=[[NSData alloc]initWithBase64EncodedString:encoded options:0];
        return data?[NSKeyedUnarchiver unarchivedObjectOfClass:[CKServerChangeToken class] fromData:data error:0]:nil;
    }@catch(...){return nil;}
}
static NSString *const cloudFailure=@"同步未完成，本机记录已保留。请检查 iCloud 登录、网络及容器配置。";
static NSString *const cloudRecordType=@"RZTransaction";
@interface RZCloudRun:NSObject {
    NSInteger ticket,cursor;
    long epoch;
    NSString *scope,*account;
    NSURL *progressURL;
    CKDatabase *database;
    CKRecordZoneID *zone;
    NSMutableDictionary *fields;
    NSDictionary *snapshot;
    NSArray *pending;
    NSString *tokenData;
    NSUInteger offset,receivedCount;
    BOOL retried;
}
- (void)begin;
- (void)fetch:(CKServerChangeToken *)previous;
- (void)pushNext;
@end
@implementation RZCloudRun
- (BOOL)current{
    return ticket==cloudSerial&&epoch==BookEpoch&&cloudEnabled()&&EQ(scope,cloudScope(Book,ActiveBookID));
}
- (void)finish:(NSString *)status{
    if(![self current])return;
    cloudBusy=NO;cloudNotice(status);
    if(cloudRequested){cloudRequested=NO;queueCloudSync(NO);}
}
- (void)begin{
    if(cloudBusy||!cloudEnabled()||!cloudForeground)return;
    if(!cloudCanPublish()){queueCloudSync(NO);return;}
    ticket=cloudSerial;epoch=BookEpoch;scope=cloudScope(Book,ActiveBookID);
    progressURL=cloudProgressFile();snapshot=Book;cloudBusy=YES;cloudRequested=NO;
    cloudNotice(@"正在检查 iCloud 变更…");
    @try{
        CKContainer *container=[CKContainer containerWithIdentifier:cloudContainerName()];
        database=container.privateCloudDatabase;
        if(!database){[self finish:cloudFailure];return;}
        [container fetchUserRecordIDWithCompletionHandler:^(CKRecordID *user,NSError *error){
            runUI(^{
                if(![self current])return;
                if(error||!user.recordName.length){[self finish:cloudFailure];return;}
                NSString *key=bookPreference(@"rz.cloud.identity");
                NSUserDefaults *prefs=[NSUserDefaults standardUserDefaults];
                NSString *prior=[prefs stringForKey:key];
                if(prior.length&&!EQ(user.recordName,prior)){
                    [self finish:@"iCloud 账户已变化，自动同步已暂停。请核对账户后重新开启。"];
                    setBackupSetting(@"rz.cloud.enabled",0);[cloudPanel reload];return;
                }
                self->account=user.recordName;[prefs setObject:user.recordName forKey:key];
                CKRecordZone *requested=[[CKRecordZone alloc]initWithZoneName:F(@"Rizhang_%@",self->scope)];
                [self->database saveRecordZone:requested completionHandler:^(CKRecordZone *ready,NSError *zoneError){
                    runUI(^{
                        if(![self current])return;
                        if(!ready||zoneError){[self finish:cloudFailure];return;}
                        self->zone=ready.zoneID;
                        [self loadProgress];
                    });
                }];
            });
        }];
    }@catch(...){[self finish:cloudFailure];}
}
- (void)loadProgress{
    runLocal(^{
        NSDictionary *state=dictOrEmpty(readBookJSON(self->progressURL));
        CKServerChangeToken *prior=nil;
        if(EQ(self->scope,text(state[@"scope"]))&&EQ(self->account,text(state[@"user"]))&&
           syncCounter(state[@"cursor"])&&N(state[@"cursor"])<=N(self->snapshot[@"revision"])&&
           [state[@"fields"] isKindOfClass:[NSDictionary class]])prior=cloudToken(state[@"token"]);
        runUI(^{
            if(![self current])return;
            self->cursor=prior?N(state[@"cursor"]):-1;
            self->fields=prior?[state[@"fields"] mutableCopy]:[NSMutableDictionary new];
            [self fetch:prior];
        });
    });
}
- (void)fetch:(CKServerChangeToken *)previous{
    CKFetchRecordZoneChangesConfiguration *config=[CKFetchRecordZoneChangesConfiguration new];
    config.previousServerChangeToken=previous;
    CKFetchRecordZoneChangesOperation *op=[[CKFetchRecordZoneChangesOperation alloc]
        initWithRecordZoneIDs:@[zone] configurationsByRecordZoneID:@{zone:config}];
    op.fetchAllChanges=YES;
    // CloudKit serializes the per-record callbacks of this operation.
    NSMutableDictionary *incoming=[NSMutableDictionary new],*updatedFields=[NSMutableDictionary new];
    __block BOOL incomplete=NO,expired=NO,more=NO;
    __block CKServerChangeToken *next=nil;
    op.recordWasChangedBlock=^(CKRecordID *uid,CKRecord *record,NSError *failure){
        @autoreleasepool{
            if(failure||!record||!EQ(record.recordType,cloudRecordType)){incomplete=YES;return;}
            NSData *payload=[record objectForKey:@"payload"];
            if(![payload isKindOfClass:[NSData class]]||!payload.length||payload.length>900000){incomplete=YES;return;}
            NSDictionary *change=[NSJSONSerialization JSONObjectWithData:payload options:0 error:0];
            NSString *metadata=encodeCloudFields(record);
            if(![change isKindOfClass:[NSDictionary class]]||!EQ(text(change[@"id"]),uid.recordName)||!metadata.length){
                incomplete=YES;return;
            }
            incoming[uid.recordName]=change;updatedFields[uid.recordName]=metadata;
        }
    };
    // This schema represents deletion as a record. An out-of-band hard
    // delete has no clock and cannot safely win over a local transaction.
    op.recordWithIDWasDeletedBlock=^(CKRecordID *uid,NSString *type){incomplete=YES;};
    op.recordZoneFetchCompletionBlock=^(CKRecordZoneID *key,CKServerChangeToken *value,NSData *data,BOOL remaining,NSError *error){
        if(error){incomplete=YES;expired=error.code==21;return;}
        more=remaining;if(value)next=value;
    };
    op.fetchRecordZoneChangesCompletionBlock=^(NSError *failure){
        NSData *data=next?[NSKeyedArchiver archivedDataWithRootObject:next requiringSecureCoding:YES error:0]:nil;
        runUI(^{
            if(![self current])return;
            if((expired||failure.code==21)&&previous&&!self->retried){
                self->retried=YES;self->cursor=-1;[self->fields removeAllObjects];[self fetch:nil];return;
            }
            if(failure||incomplete||more||!data.length){[self finish:cloudFailure];return;}
            self->tokenData=[data base64EncodedStringWithOptions:0];
            [self->fields addEntriesFromDictionary:updatedFields];
            NSMutableArray *changes=[NSMutableArray new];
            for(NSString *uid in incoming)[changes addObject:incoming[uid]];
            [self stage:changes];
        });
    };
    [database addOperation:op];
}
- (void)stage:(NSArray *)changes{
    NSDictionary *original=snapshot;
    runLocal(^{
        @autoreleasepool{
            NSDictionary *plan=cloudMergePlan(original,changes);
            NSMutableDictionary *merged=[original mutableCopy];
            if(plan)[merged addEntriesFromDictionary:plan[@"patch"]];
            NSArray *out=plan?cloudOutgoing(merged,changes,self->cursor):nil;
            runUI(^{
                if(![self current])return;
                if(!plan||!out){[self finish:@"云端记录或关联关系未通过校验。已保留本机账本。"];return;}
                if(Book!=original||!cloudCanPublish()){
                    cloudRequested=YES;[self finish:@"等待编辑或备份结束后重试。"];return;
                }
                self->receivedCount=N(plan[@"changed"]);
                if(self->receivedCount){
                    applyingCloud=YES;
                    BOOL ok=commit(plan[@"patch"]);
                    applyingCloud=NO;
                    if(!ok){[self finish:@"云端变更未写入。请检查本机可用空间。"];return;}
                    refreshPage();[cloudPanel reload];
                }
                self->snapshot=Book;self->pending=out;
                [self pushNext];
            });
        }
    });
}
- (void)pushNext{
    if(![self current])return;
    if(!cloudForeground||Book!=snapshot){
        cloudRequested=YES;[self finish:@"本机账本有新变更，稍后继续。"];return;
    }
    if(offset>=pending.count){
        NSDictionary *progress=@{@"token":tokenData,@"fields":[fields copy],@"cursor":snapshot[@"revision"],
                                  @"scope":scope,@"user":account};
        // A cursor advances only after the entire pull was published and
        // every conditional server write succeeded. Replays are harmless.
        if(!writeBookJSON(progress,progressURL)){[self finish:@"同步进度未保存，下次将重新核对。"];return;}
        setBackupSetting(@"rz.cloud.last",(NSInteger)[[NSDate date] timeIntervalSince1970]);
        [self finish:F(@"已同步 · 合并 %lu 笔，上传 %lu 笔",(unsigned long)receivedCount,(unsigned long)pending.count)];return;
    }
    NSMutableArray *batch=[NSMutableArray new];
    NSUInteger size=0;
    while(offset<pending.count&&batch.count<80)@autoreleasepool{
        NSDictionary *change=pending[offset];
        NSString *uid=change[@"id"];
        NSData *payload=[NSJSONSerialization dataWithJSONObject:change options:0 error:0];
        if(!cloudRecordName(uid)||!payload.length||payload.length>900000){
            [self finish:@"存在无法上传的编号或超大账单，请使用文件同步。"];return;
        }
        if(batch.count&&size+payload.length>1500000)break;
        CKRecordID *rid=[[CKRecordID alloc]initWithRecordName:uid zoneID:zone];
        CKRecord *record=fields[uid]?decodeCloudFields(text(fields[uid])):
            [[CKRecord alloc]initWithRecordType:cloudRecordType recordID:rid];
        if(!record||![record.recordID isEqual:rid]||!EQ(record.recordType,cloudRecordType)){
            [[NSFileManager defaultManager] removeItemAtURL:progressURL error:0];
            [self finish:@"进度缓存已失效，下次将重新核对。"];return;
        }
        [record setObject:payload forKey:@"payload"];
        [batch addObject:record];size+=payload.length;offset++;
    }
    CKModifyRecordsOperation *op=[[CKModifyRecordsOperation alloc]initWithRecordsToSave:batch recordIDsToDelete:nil];
    op.savePolicy=0; // CKRecordSaveIfServerRecordUnchanged
    op.atomic=YES;
    op.modifyRecordsCompletionBlock=^(NSArray *saved,NSArray *deleted,NSError *error){
        NSMutableDictionary *updated=[NSMutableDictionary new];
        for(CKRecord *record in saved){
            NSString *encoded=encodeCloudFields(record);
            if(encoded.length)updated[record.recordID.recordName]=encoded;
        }
        runUI(^{
            if(![self current])return;
            if(error||updated.count!=batch.count){
                [self finish:@"云端内容有变化或网络不可用，本机已保留。下次同步会重新核对。"];return;
            }
            [self->fields addEntriesFromDictionary:updated];
            [self pushNext];
        });
    };
    [database addOperation:op];
}
@end

@interface RZCloudTrigger:NSObject
- (void)fire:(NSNumber *)serial;
@end
@implementation RZCloudTrigger
- (void)fire:(NSNumber *)serial{
    if(N(serial)!=cloudSerial||!cloudForeground||!cloudEnabled())return;
    if(cloudBusy){cloudRequested=YES;return;}
    [[RZCloudRun new] begin];
}
@end
static void queueCloudSync(BOOL immediate){
    if(applyingCloud||!cloudEnabled()||!cloudForeground)return;
    if(cloudBusy){cloudRequested=YES;return;}
    static RZCloudTrigger *trigger;
    if(!trigger)trigger=[RZCloudTrigger new];
    [trigger performSelector:@selector(fire:) withObject:@(++cloudSerial) afterDelay:immediate?.15:8.0];
}
