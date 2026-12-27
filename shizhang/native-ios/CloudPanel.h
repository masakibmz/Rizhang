#pragma once
#import "CloudKitTransport.h"
@interface RZCloudSheet:RZExchangePage<UIDocumentPickerDelegate>{
    NSURL *outgoing;
    NSInteger exportedRevision;
    long openingEpoch;
}
@end
@implementation RZCloudSheet
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"多设备同步";cloudPanel=self;openingEpoch=BookEpoch;
}
- (void)draw{
    double y=top+RZSpaceM,w=width-2*RZInset;
    BOOL available=cloudContainerName().length>0;
    y=captionLine(scroll,y,width,F(@"当前账本 · %@",bookTitle()));
    if(available){
        UISwitch *toggle=[UISwitch new];toggle.on=cloudEnabled();toggle.onTintColor=ORANGE;
        UIView *card=block(scroll,box(RZInset,y,w,112),PAPER,RZRadiusCard);
        label(card,box(16,5,w-90,46),@"iCloud 自动同步",RZTypeBody,RZSemibold,INK,0);
        toggle.frame=box(w-68,12,51,31);toggle.accessibilityLabel=@"启用当前账本的 iCloud 自动同步";
        [toggle addTarget:self action:@selector(toggleCloud:) forControlEvents:changedEvent];[card addSubview:toggle];
        separator(card,16,56);
        valueRow(card,box(0,56,w,56),@"立即同步",cloudBusy?@"同步中…":@"CloudKit",16,self,@selector(syncNow),0);
        y+=124;
        NSInteger last=backupSetting(@"rz.cloud.last");
        y=noteLine(scroll,y,width,cloudStatus?:(last?F(@"上次同步 %@",backupTimeText(last)):@"开启后将使用当前 iCloud 账户的私有数据库。"),NO);
    }else{
        y=noteLine(scroll,y,width,@"当前签名版本使用文件同步。导出到「文件」中的 iCloud 云盘，在另一台设备上选择同一文件合并。",NO);
    }
    y=captionLine(scroll,y+8,width,@"iCloud 云盘与文件");
    NSInteger cursor=backupSetting(@"rz.cloud.driveCursor");
    NSArray *names=@[@"导出全部流水",@"导出增量包",@"合并同步包"];
    NSArray *details=@[@"首次配对",cursor?@"上次导出后":@"请先全量导出",@"先核对"];
    UIView *panel=block(scroll,box(RZInset,y,w,3*RZFormRow),PAPER,RZRadiusCard);
    for(int i=0;i<3;i++){
        if(i)separator(panel,16,i*RZFormRow);
        valueRow(panel,box(0,i*RZFormRow,w,RZFormRow),names[i],details[i],16,self,@selector(fileAction:),i);
    }
    y+=H(panel)+RZSpaceM;
    y=noteLine(scroll,y,width,@"同步流水、备注、原币和删除标记。照片、余额初值、预算、导入原表及本机设置不参与同步。换机请另做完整备份。",NO);
    y=noteLine(scroll,y,width,@"文件为明文，仅合并可信来源。默认账本与默认账本同步。其他账本在另一台设备上新建空账本，先合并全量包，再依次合并增量包。中间漏包时请重新导出全部。",NO);
    [self finish:y+24];
}
- (void)toggleCloud:(UISwitch *)sender{
    if(!sender.on){
        setBackupSetting(@"rz.cloud.enabled",0);cancelCloudJobs();[self reload];return;
    }
    sender.on=NO;
    choose(self,@"将当前账本的流水、备注和删除标记同步到当前 Apple 账户的 iCloud 私有数据库？",@[@"开启当前账本同步"],^(NSString *title){
        if(self->openingEpoch!=BookEpoch)return;
        resetCloudProgress();
        [[NSUserDefaults standardUserDefaults] removeObjectForKey:bookPreference(@"rz.cloud.identity")];
        setBackupSetting(@"rz.cloud.enabled",1);[self reload];queueCloudSync(YES);
    });
}
- (void)syncNow{
    if(!cloudEnabled()){notice(self,@"请先开启自动同步",nil);return;}
    queueCloudSync(YES);
}
- (void)fileAction:(UIButton *)button{
    if(busy||openingEpoch!=BookEpoch)return;
    if(cloudBusy){notice(self,@"请等待正在进行的同步完成",nil);return;}
    if(button.tag==2){
        UTType *type=[UTType typeWithFilenameExtension:@"json"];if(!type)return;
        UIDocumentPickerViewController *picker=[[UIDocumentPickerViewController alloc]initForOpeningContentTypes:@[type] asCopy:YES];
        picker.delegate=self;[self presentViewController:picker animated:easeOn() completion:nil];return;
    }
    NSInteger saved=backupSetting(@"rz.cloud.driveCursor"),after=button.tag?saved-1:-1;
    NSUserDefaults *prefs=[NSUserDefaults standardUserDefaults];
    NSString *key=bookPreference(@"rz.cloud.sender"),*sender=[prefs stringForKey:key];
    if(!validLedgerID(sender)||EQ(sender,@"default")){
        sender=[[NSUUID UUID] UUIDString];[prefs setObject:sender forKey:key];saved=0;
    }
    if(button.tag&&(!saved||after>N(Book[@"revision"]))){notice(self,@"请先导出全部流水",nil);return;}
    if(after==N(Book[@"revision"])){notice(self,@"没有新的变更",nil);return;}
    NSDictionary *snapshot=Book;NSString *scope=cloudScope(snapshot,ActiveBookID);
    [self loading:YES];
    runLocal(^{
        @autoreleasepool{
            NSData *data=cloudDocument(snapshot,scope,sender,after);
            NSString *name=F(@"日账-%@-%@-%@.json",after<0?@"全部":@"增量",today(),prefix([[NSUUID UUID] UUIDString],8));
            NSURL *url=[[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:name];
            BOOL ok=data&&[data writeToURL:url atomically:YES]&&
                [data isEqualToData:[NSData dataWithContentsOfURL:url]];
            if(!ok)[[NSFileManager defaultManager] removeItemAtURL:url error:0];
            runUI(^{
                [self loading:NO];
                if(!ok||self->openingEpoch!=BookEpoch||!self.view.window){
                    if(ok)[[NSFileManager defaultManager] removeItemAtURL:url error:0];
                    if(self.view.window)notice(self,@"同步包生成失败",@"请检查可用空间，文件上限为 100 MB。");return;
                }
                self->outgoing=url;self->exportedRevision=N(snapshot[@"revision"]);
                UIDocumentPickerViewController *picker=[[UIDocumentPickerViewController alloc]initForExportingURLs:@[url] asCopy:YES];
                picker.delegate=self;[self presentViewController:picker animated:easeOn() completion:nil];
            });
        }
    });
}
- (void)clearExport{
    if(outgoing)[[NSFileManager defaultManager] removeItemAtURL:outgoing error:0];
    outgoing=nil;
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)picker{[self clearExport];}
- (void)documentPicker:(UIDocumentPickerViewController *)picker didPickDocumentsAtURLs:(NSArray *)urls{
    if(outgoing){
        if(urls.count&&openingEpoch==BookEpoch)setBackupSetting(@"rz.cloud.driveCursor",exportedRevision+1);
        [self clearExport];[self reload];return;
    }
    if(urls.count&&openingEpoch==BookEpoch)[self performSelector:@selector(readPackage:) withObject:urls.firstObject afterDelay:.38];
}
- (void)readPackage:(NSURL *)url{
    if(busy||openingEpoch!=BookEpoch)return;
    NSDictionary *snapshot=Book;NSString *uid=ActiveBookID;
    [self loading:YES];
    runLocal(^{
        @autoreleasepool{
            NSData *bytes=archiveSize(url)<=RZMaxBackup?[NSData dataWithContentsOfURL:url]:nil;
            NSDictionary *document=checkedCloudDocument(bytes);
            NSDictionary *plan=cloudFilePlan(snapshot,uid,document);
            runUI(^{
                [self loading:NO];
                if(snapshot!=Book||self->openingEpoch!=BookEpoch){notice(self,@"账本已有变化，请重新选择文件",nil);return;}
                BOOL pair=N(plan[@"pairing"]);
                if(!plan||(pair&&(cloudEnabled()||bookMetadata(BookIndex,document[@"bookId"])))){
                    notice(self,@"未合并同步包",@"请检查文件完整性、关联退款和账本。默认账本需与默认账本同步。其他账本首次配对或漏包时请使用全量包。");return;
                }
                if(!pair&&!N(plan[@"advance"])&&!N(plan[@"changed"])){notice(self,@"已是最新内容",@"没有可合并的新变更，本机记录保持不变。");return;}
                NSString *details=F(@"%@新增或恢复 %ld 笔，更新 %ld 笔，删除标记 %ld 个，保留较新本机记录 %ld 笔。请确认文件来源可信。",
                    pair?@"将本空账本与文件中的账本配对。\n":@"",N(plan[@"added"]),N(plan[@"edited"]),N(plan[@"deleted"]),N(plan[@"kept"]));
                choose(self,details,@[@"确认合并"],^(NSString *title){
                    if(Book!=snapshot||cloudBusy||!commit(plan[@"patch"])){
                        notice(self,@"未合并",@"请核对本机账本和剩余空间后重试。");return;
                    }
                    if(pair)resetCloudProgress();
                    refreshPage();[self reload];notice(self,@"已合并本机账本",@"如有本机新增记录，请导出同步包带到另一台设备。");
                });
            });
        }
    });
}
@end
static void openCloudPanel(UIViewController *owner){
    if(ReadError||Demo){notice(owner,@"当前无法同步",ReadError);return;}
    showSheet(owner,[RZCloudSheet new]);
}
