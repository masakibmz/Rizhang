#pragma once
#import "BackupPolicy.h"

static NSString *const restoreWarning=@"为保护现有数据，只能恢复到空账本。请先核对已有账单、回收站、账户、存钱目标、预算和自定义分类。";
static __weak LedgerScreen *exchangePage;
@class RZBackupSheet;
static __weak RZBackupSheet *backupPage;

@interface RZExchangePage:LedgerScreen{
 @public BOOL busy;
 @private UIActivityIndicatorView *spinner;
    NSString *idleTitle;
}
- (void)loading:(BOOL)enabled;
- (void)openBackup:(NSString *)archive restore:(BOOL)restore;
- (void)confirmRestore:(NSDictionary *)backup expected:(NSDictionary *)snapshot;
@end
@implementation RZExchangePage
- (void)loading:(BOOL)enabled{
    if(enabled&&!busy)idleTitle=self.title;
    busy=enabled;self.navigationController.modalInPresentation=enabled;
    self.navigationItem.leftBarButtonItem=enabled?nil:navButton(@"xmark",self,@selector(close));
    scroll.userInteractionEnabled=!enabled;
    self.title=enabled?@"正在读取并核对…":idleTitle;
    [spinner stopAnimating];[spinner removeFromSuperview];spinner=nil;
    if(enabled){
        spinner=[[UIActivityIndicatorView alloc]initWithActivityIndicatorStyle:101];
        spinner.center=(CGPoint){width/2,height/2};[self.view addSubview:spinner];[spinner startAnimating];
    }
}
- (void)confirmRestore:(NSDictionary *)backup expected:(NSDictionary *)snapshot{
    if(!backup){notice(self,@"备份未通过校验",@"请核对文件版本、图片和完整性。当前账本未更改。");return;}
    if(snapshot!=Book||!canRestorePortableBackup()){notice(self,@"无法恢复",restoreWarning);return;}
    NSString *scope=F(@"%lu 笔账单 · %lu 笔回收站 · %lu 条校准",[(NSArray *)backup[@"rows"] count],
        [(NSArray *)backup[@"trash"] count],[(NSArray *)backup[@"adjustments"] count]);
    NSString *check=backup[@"backupCheck"]?@"内容与图片校验通过。":@"旧版备份已通过结构和图片检查，无校验码。";
    NSString *message=F(@"%@\n%@\n将替换本机设置，回收站沿用原删除时间。",scope,check);
    UIAlertController *ask=[UIAlertController alertControllerWithTitle:@"恢复完整账本？" message:message preferredStyle:1];
    [ask addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [ask addAction:[UIAlertAction actionWithTitle:@"确认恢复" style:0 handler:^(UIAlertAction *action){
        if(self->busy||snapshot!=Book||!canRestorePortableBackup()){
            notice(self,@"账本已变化",@"请重新选择并核对备份。");return;
        }
        [self loading:YES];archiveReading=YES;
        runLocal(^{
            @autoreleasepool{
                NSMutableArray *created=[NSMutableArray new];
                NSDictionary *draft=stageVerifiedRestore(backup,created);
                runUI(^{
                    archiveReading=NO;
                    BOOL restored=finishVerifiedRestore(snapshot,draft,created);
                    [self loading:NO];
                    if(!restored){
                        notice(self,@"恢复未完成",ReadError?:@"请检查可用空间和账本状态。原账本已保留。");return;
                    }
                    resetBackupStatusAfterRestore();
                    expireTrash(stamp([NSDate date]));
                    Hidden=N(Book[@"maskAmounts"])!=0;refreshWidgetSnapshot();
                    NSString *marked=matchPersonalClaims(YES);
                    Day=today();applyMode();[HapticsManager send:RZSuccess];
                    [Tabs dismissViewControllerAnimated:easeOn() completion:^{
                        refreshPage();
                        notice(Tabs,@"账本已恢复",marked?:F(@"已恢复 %lu 笔账单。",ROWS.count));
                    }];
                });
            }
        });
    }]];
    [self presentViewController:ask animated:easeOn() completion:nil];
}
- (void)shareJSON:(NSURL *)file snapshot:(NSDictionary *)snapshot time:(NSInteger)captured{
    if(!self.view.window||self.presentedViewController){
        [[NSFileManager defaultManager] removeItemAtURL:file error:0];return;
    }
    UIActivityViewController *sheet=[[UIActivityViewController alloc]initWithActivityItems:@[file] applicationActivities:nil];
    sheet.completionWithItemsHandler=^(NSString *type,BOOL success,NSArray *items,NSError *error){
        [[NSFileManager defaultManager] removeItemAtURL:file error:0];
        if(success&&!error&&snapshot&&snapshot==Book){
            setBackupSetting(RZExportTimeKey,captured);
            refreshBackupPanels();
        }else if(success&&!error&&snapshot&&snapshot!=Book){
            notice(self,@"已导出先前的账本",@"分享期间账本有更新。请再次备份以包含最新变动。");
        }else if(error)notice(self,@"导出未完成",@"请检查保存位置与可用空间，然后重试。");
    };
    [self presentViewController:sheet animated:easeOn() completion:nil];
}
// nil means a manual JSON export of the current ledger. Historical exports
// do not change the timestamp of the current ledger's last successful export.
- (void)openBackup:(NSString *)archive restore:(BOOL)restore{
    if(busy||archiveReading)return;
    if(archive&&writingArchive){
        notice(self,@"正在备份",@"请在本次备份完成后选择副本。");return;
    }
    if(!archive&&ReadError){notice(self,@"账本不可读取",ReadError);return;}
    if(restore&&!canRestorePortableBackup()){notice(self,@"恢复需要空账本",restoreWarning);return;}
    if(Demo){notice(self,@"演示模式",@"演示账本不导出或恢复备份。");return;}
    NSDictionary *snapshot=Book;NSURL *directory=activeLedgerDirectory();
    NSInteger captured=[[NSDate date] timeIntervalSince1970];
    NSString *fileDate=archive?prefix(backupTimeText(archiveSeconds(archive)),10):today();
    NSString *filename=F(@"%@备份-%@-%@.json",appDisplayName(),fileDate,prefix([[NSUUID UUID] UUIDString],8));
    NSURL *target=[[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:filename];
    archiveReading=YES;[self loading:YES];
    runLocal(^{
        @autoreleasepool{
            NSData *json=archive?readArchive(directory,archive):portableBackup(snapshot);
            NSDictionary *checked=checkedPortableJSON(json);
            if(restore){
                runUI(^{archiveReading=NO;[self loading:NO];[self confirmRestore:checked expected:snapshot];});
                return;
            }
            BOOL ok=checked&&[json writeToURL:target atomically:YES]&&[json isEqualToData:[NSData dataWithContentsOfURL:target]];
            if(!ok)[[NSFileManager defaultManager] removeItemAtURL:target error:0];
            runUI(^{
                archiveReading=NO;[self loading:NO];
                if(!archive&&snapshot!=Book){
                    [[NSFileManager defaultManager] removeItemAtURL:target error:0];
                    notice(self,@"账本已变化",@"请重新生成最新的完整备份。");return;
                }
                if(ok)[self shareJSON:target snapshot:archive?nil:snapshot time:captured];
                else notice(self,@"备份未能导出",archive?@"本机副本读取或校验失败。请尝试另一份副本。":
                    @"请检查图片、文件完整性与本机可用空间。完整 JSON 需在 100 MB 以内。");
            });
        }
    });
}
@end

@interface RZBackupSheet:RZExchangePage{
    NSArray *archives;
    NSInteger loadID;
    BOOL unavailable;
}
- (void)loadArchives;
@end
@implementation RZBackupSheet
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"本机自动备份";backupPage=self;
    [self loadArchives];
}
- (void)loadArchives{
    if(Demo){archives=[NSArray array];return;}
    NSInteger ticket=++loadID;
    NSURL *directory=activeLedgerDirectory();
    __weak RZBackupSheet *weak=self;
    runLocal(^{
        NSArray *items=archiveList(directory);
        runUI(^{
            RZBackupSheet *page=weak;
            if(!page||ticket!=page->loadID)return;
            page->archives=items;page->unavailable=!items;
            [page reload];
        });
    });
}
- (void)toggle:(UISwitch *)sender{
    if(Demo){sender.on=NO;return;}
    setBackupSetting(RZAutoDaysKey,sender.on?(backupSetting(RZWeeklyKey)?7:1):0);
    feedback();refreshBackupPanels();
    if(sender.on)startArchive(NO);
}
- (void)frequency:(UISegmentedControl *)sender{
    if(!automaticDays())return;
    NSInteger weekly=sender.selectedSegmentIndex==1;
    setBackupSetting(RZWeeklyKey,weekly);setBackupSetting(RZAutoDaysKey,weekly?7:1);
    feedback();refreshBackupPanels();startArchive(NO);
}
- (void)saveNow{
    if(Demo||ReadError){notice(self,@"当前无法备份",ReadError?:@"请在本机账本中使用。");return;}
    if(!hasBackupContent(Book)){notice(self,@"尚无可备份的数据",@"添加账单或账户后再试。");return;}
    startArchive(YES);
}
- (void)selectArchive:(UIButton *)button{
    if(busy||button.tag<0||button.tag>=archives.count)return;
    if(writingArchive){notice(self,@"正在备份",@"请在本次备份完成后选择副本。");return;}
    NSDictionary *item=archives[button.tag];NSString *name=item[@"name"];
    choose(self,backupTimeText(N(item[@"time"])),@[@"导出完整 JSON",@"恢复到空账本"],^(NSString *action){
        [self openBackup:name restore:EQ(action,@"恢复到空账本")];
    });
}
- (void)draw{
    NSInteger days=automaticDays();
    double y=top+RZSpaceL,w=width-2*RZInset;
    UIView *policy=block(scroll,box(RZInset,y,w,(days?2:1)*RZFormRow),PAPER,RZRadiusCard);
    label(policy,box(RZSpaceL,0,w-100,RZFormRow),@"定期备份",RZTypeBody,RZMedium,INK,0);
    UISwitch *toggle=[UISwitch new];toggle.on=days!=0;toggle.onTintColor=ORANGE;
    toggle.frame=box(w-67,13,51,31);toggle.accessibilityLabel=@"定期备份";
    [toggle addTarget:self action:@selector(toggle:) forControlEvents:changedEvent];[policy addSubview:toggle];
    if(days){
        separator(policy,RZSpaceL,RZFormRow);
        label(policy,box(RZSpaceL,RZFormRow,65,RZFormRow),@"频率",RZTypeBody,RZMedium,INK,0);
        UISegmentedControl *mode=segments(@[@"每天",@"每周"],@"备份频率");
        mode.frame=box(84,RZFormRow+11,w-100,36);mode.selectedSegmentIndex=days==7;
        [mode addTarget:self action:@selector(frequency:) forControlEvents:changedEvent];[policy addSubview:mode];
    }
    y+=H(policy)+RZSpaceS;
    y=noteLine(scroll,y,width,@"到期后在前台备份，错过时下次打开补做。保留最近 3 份有效副本，关闭后仍可查看。",NO);
    y+=RZSpaceS;
    UIView *summary=block(scroll,box(RZInset,y,w,142),PAPER,RZRadiusCard);
    label(summary,box(RZSpaceL,10,w-32,22),@"上次本机备份",RZTypeCaption,RZRegular,MUTED,0);
    label(summary,box(RZSpaceL,33,w-32,32),backupTimeText(backupSetting(RZAutoTimeKey)),RZTypeSection,RZBold,INK,0);
    NSUInteger size=backupSetting(RZAutoBytesKey),raw=backupSetting(RZJSONBytesKey);
    NSString *detail=size&&raw?F(@"%@  ·  原始 JSON %@",backupByteText(size),backupByteText(raw)):@"含账单、账户、回收站和照片";
    label(summary,box(RZSpaceL,65,w-32,22),detail,RZTypeCaption,RZRegular,MUTED,0);
    separator(summary,RZSpaceL,92);
    UIButton *now=button(summary,box(0,94,w,46),writingArchive?@"正在备份并校验…":backupFailureMessage()?@"重新备份":@"立即备份",
                        writingArchive?MUTED:ORANGE,RZTypeBody,self,@selector(saveNow),0);
    now.userInteractionEnabled=!writingArchive;
    y+=H(summary)+RZSpaceS;
    if(backupFailureMessage()){
        y=noteLine(scroll,y,width,F(@"%@ 备份失败。%@",backupTimeText(backupSetting(RZBackupFailureKey)),backupFailureMessage()),YES);
        if(backupForeground&&self.view.window&&!self.presentedViewController&&!self.navigationController.presentedViewController)
            setBackupSetting(RZBackupNotifiedKey,backupSetting(RZBackupFailureKey));
    }
    if(archives.count){
        y=captionLine(scroll,y,width,@"本机副本");
        UIView *list=block(scroll,box(RZInset,y,w,archives.count*RZFormRow),PAPER,RZRadiusCard);
        for(NSInteger i=0;i<archives.count;i++){
            NSDictionary *item=archives[i];
            if(i)separator(list,RZSpaceL,i*RZFormRow);
            valueRow(list,box(0,i*RZFormRow,w,RZFormRow),backupTimeText(N(item[@"time"])),
                     backupByteText(N(item[@"size"])),RZSpaceL,self,@selector(selectArchive:),i);
        }
        y+=H(list)+RZSpaceS;
    }else if(unavailable)y=noteLine(scroll,y,width,@"无法读取本机副本，请检查储存空间。",YES);
    y=noteLine(scroll,y,width,@"本机副本随应用卸载而删除。换机前请点选副本，导出完整 JSON 到安全位置。备份含明文数据。",NO);
    [self finish:y+RZSpaceS];
}
@end
static void refreshBackupPanels(void){
    [exchangePage reload];[backupPage reload];
    if(!writingArchive)[backupPage loadArchives];
}
static void showBackups(UIViewController *owner){showSheet(owner,[RZBackupSheet new]);}
