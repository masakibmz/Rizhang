#pragma once
#import "BackupStore.h"

// Policy and timestamps belong to this installation. Importing another
// person's JSON must not enable scheduled work or claim a local success.
static NSString *const RZAutoDaysKey=@"rz.backup.days";
static NSString *const RZWeeklyKey=@"rz.backup.weekly";
static NSString *const RZAutoTimeKey=@"rz.backup.saved";
static NSString *const RZAutoBytesKey=@"rz.backup.bytes";
static NSString *const RZJSONBytesKey=@"rz.backup.jsonBytes";
static NSString *const RZBackupErrorKey=@"rz.backup.error";
static NSString *const RZBackupFailureKey=@"rz.backup.failureTime";
static NSString *const RZBackupNotifiedKey=@"rz.backup.notified";
static NSString *const RZExportTimeKey=@"rz.backup.exported";
static BOOL writingArchive,archiveReading,backupForeground;
static NSInteger restoreEpoch;
static void refreshBackupPanels(void);
static NSInteger backupSetting(NSString *key){return Demo?0:[[NSUserDefaults standardUserDefaults] integerForKey:bookPreference(key)];}
static void setBackupSetting(NSString *key,NSInteger value){
    if(!Demo)[[NSUserDefaults standardUserDefaults] setInteger:value forKey:bookPreference(key)];
}
static void resetBackupStatusAfterRestore(void){
    restoreEpoch++;
    for(NSString *key in @[RZAutoTimeKey,RZAutoBytesKey,RZJSONBytesKey,RZBackupErrorKey,
            RZBackupFailureKey,RZBackupNotifiedKey,RZExportTimeKey])setBackupSetting(key,0);
}
static NSInteger automaticDays(void){return backupInterval(backupSetting(RZAutoDaysKey));}
static NSString *backupPolicyText(void){
    NSInteger days=automaticDays();
    return days==7?@"每周":days?@"每天":@"已关闭";
}
static NSString *backupTimeText(NSInteger seconds){
    return seconds?prefix(stamp([NSDate dateWithTimeIntervalSince1970:seconds]),16):@"尚未备份";
}
static NSString *backupByteText(NSUInteger bytes){
    if(bytes<1024)return F(@"%lu B",(unsigned long)bytes);
    if(bytes<1024*1024)return F(@"%.1f KB",bytes/1024.);
    return F(@"%.1f MB",bytes/1048576.);
}
static NSString *backupFailureMessage(void){
    switch(backupSetting(RZBackupErrorKey)){
        case 1:return @"无法生成完整备份。请核对账单、照片和 100 MB 大小限制。";
        case 2:return @"备份未能写入或回读校验未通过。请检查本机剩余空间后重试。";
        default:return nil;
    }
}
static NSString *latestBackupCaption(void){
    NSInteger local=backupSetting(RZAutoTimeKey),external=backupSetting(RZExportTimeKey);
    if(writingArchive)return @"正在备份并校验…";
    if(backupFailureMessage())return @"本机备份失败，点此查看";
    if(!local&&!external)return @"尚未备份";
    return F(@"%@ · %@",local>=external?@"本机":@"已导出",backupTimeText(local>=external?local:external));
}
static void reportArchiveFailure(void){
    NSInteger failure=backupSetting(RZBackupFailureKey);
    if(!failure||!backupFailureMessage()||!backupForeground||!Tabs.view.window||
       Tabs.presentedViewController||saveConfirmation||failure==backupSetting(RZBackupNotifiedKey))return;
    setBackupSetting(RZBackupNotifiedKey,failure);
    [HapticsManager send:RZWarning];
    notice(Tabs,@"本机备份未完成",F(@"%@\n可在「设置 → 导入与导出 → 本机自动备份」中重试。",backupFailureMessage()));
}
static void startArchive(BOOL force){
    if(writingArchive||archiveReading||Demo||ReadError||!activeLedgerDirectory()||!hasBackupContent(Book))return;
    double time=[[NSDate date] timeIntervalSince1970];
    if(!force&&!backupDue(automaticDays(),time,backupSetting(RZAutoTimeKey),backupSetting(RZBackupFailureKey)))return;
    NSDictionary *snapshot=Book;NSInteger epoch=restoreEpoch;
    NSURL *directory=activeLedgerDirectory();
    writingArchive=YES;refreshBackupPanels();
    runLocal(^{
        @autoreleasepool{
            NSData *json=portableBackup(snapshot);
            NSDictionary *saved=json?storeArchive(directory,json,time):nil;
            NSInteger failure=saved?0:json?2:1;
            runUI(^{
                writingArchive=NO;
                if(epoch!=restoreEpoch){refreshBackupPanels();return;}
                if(saved){
                    setBackupSetting(RZAutoTimeKey,N(saved[@"time"]));
                    setBackupSetting(RZAutoBytesKey,N(saved[@"size"]));
                    setBackupSetting(RZJSONBytesKey,N(saved[@"jsonSize"]));
                    if(force&&backupForeground)[HapticsManager send:RZSuccess];
                }
                setBackupSetting(RZBackupErrorKey,failure);
                setBackupSetting(RZBackupFailureKey,failure?(NSInteger)time:0);
                setBackupSetting(RZBackupNotifiedKey,0);
                refreshBackupPanels();
                if(failure)reportArchiveFailure();
            });
        }
    });
}
// Run at foreground entry and on the existing minute tick. No permission
// for background execution, notifications or cloud storage is needed.
static void checkScheduledBackup(void){
    if(!backupForeground||Demo||ReadError||saveConfirmation)return;
    reportArchiveFailure();
    if(automaticDays())startArchive(NO);
}
