#pragma once
#import "SyncReview.h"
#import "BackupCenter.h"
static BOOL checkExchange(void){
    NSMutableDictionary *sample=newRow();sample[@"date"]=@"2026-01-02 09:30:00";sample[@"amount"]=@3250;
    sample[@"coupon"]=@350;sample[@"sub"]=@"午餐";sample[@"note"]=@"测试,换行\n和\"引号\"";sample[@"from"]=@"现金";
    NSArray *matrix=csvRead([makeCSV(@[sample]) dataUsingEncoding:4]);
    NSDictionary *plan=previewTable(matrix,[NSArray array]);
    NSArray *r=plan[@"rows"];
    if(r.count!=1||!EQ(lineFor(r[0]),lineFor(sample))||CENTS(r[0])!=3250)return NO;
    return N(previewTable(matrix,r)[@"repeat"])==1;
}
@interface FileExchange:RZExchangePage <UIDocumentPickerDelegate>{
    @public BOOL importOnOpen;
}
@end
@implementation FileExchange
- (void)viewDidLoad{[super viewDidLoad];self.title=@"导入与导出";exchangePage=self;}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(importOnOpen){importOnOpen=NO;[self pickFile:NO];}
}
- (void)draw{
    NSArray *items=@[@"从钱迹导入或同步",@"导出新增账单",@"导出全部账单",@"备份完整账本",@"恢复到空账本",@"本机自动备份"];
    NSArray *notes=@[@"选择原始 XLSX 或 UTF-8 CSV，先核对再写入",@"仅本机新增且未标记回导的账单",@"含历史账单，回导时注意重复",backupSetting(RZExportTimeKey)?F(@"上次导出 %@",backupTimeText(backupSetting(RZExportTimeKey))):@"可带到新手机的完整 JSON 文件",
        @"支持日账新旧版本的完整 JSON 备份",latestBackupCaption()];
    double y=top+RZSpaceL;
    for(NSNumber *action in @[@0,@1,@2,@5,@3,@4]){
        NSInteger i=N(action);
        UIView *v=block(scroll,box(RZInset,y,width-2*RZInset,75),PAPER,RZRadiusCard);
        glyph(v,box(14,15,34,45),(@[@"arrow.down.doc",@"square.and.arrow.up",@"doc.on.doc",@"archivebox",@"arrow.clockwise",@"clock.arrow.circlepath"])[i],21,i<3?GREEN:ORANGE);
        label(v,box(58,11,W(v)-93,25),i==5?F(@"本机自动备份 · %@",backupPolicyText()):items[i],RZTypeBody,RZSemibold,INK,0);
        label(v,box(58,38,W(v)-93,23),notes[i],RZTypeCaption,RZRegular,i==5&&backupFailureMessage()?semantic(RZNegative):MUTED,0);
        disclosure(v,box(W(v)-33,22,26,30));
        tap(v,v.bounds,F(@"%@，%@",items[i],notes[i]),self,@selector(action:),i);
        y+=i==2?99:85;
    }
    label(scroll,box(RZInset,y,width-2*RZInset,25),@"回导请在钱迹选「模板导入」，时间保留至分钟。",13,.05,MUTED,0);
    y=noteLine(scroll,y+25,width,@"CSV 使用人民币折算额。原币、锁定汇率、照片、回收站和校准历史请使用完整备份。请妥善保管明文文件。",NO)+RZSpaceS;
    NSArray *history=Book[@"history"];
    if(history.count){
        y=captionLine(scroll,y,width,@"导入记录");
        for(NSUInteger i=0;i<history.count;i++){
            NSDictionary *h=history[history.count-i-1];
            UIView *card=block(scroll,box(RZInset,y,width-2*RZInset,100),PAPER,RZRadiusItem);
            label(card,box(15,10,W(card)-30,23),h[@"name"],15,.31,INK,0);
            label(card,box(15,37,W(card)-30,22),F(@"新增 %ld 笔 · 更新 %ld 笔 · 相同 %ld 笔",N(h[@"count"]),N(h[@"updates"]),N(h[@"matched"])),14,.15,INK,0);
            label(card,box(15,64,W(card)-30,21),h[@"date"],13,.07,MUTED,0);
            y+=110;
        }
    }
    [self finish:y];
}
- (void)share:(NSData *)bytes name:(NSString *)name records:(NSArray *)batch{
    NSURL *url=[[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:name];
    if(![bytes writeToURL:url atomically:YES]){notice(self,@"无法导出",@"请检查本机存储空间。");return;}
    UIActivityViewController *sheet=[[UIActivityViewController alloc]initWithActivityItems:@[url] applicationActivities:nil];
    sheet.completionWithItemsHandler=^(NSString *type,BOOL success,NSArray *result,NSError *err){
        [[NSFileManager defaultManager] removeItemAtURL:url error:0];
        if(!success||!batch.count)return;
        choose(self,@"在钱迹中核对后再标记，下次会跳过这些记录。",@[@"已核对，标记已回导"],^(NSString *s){
            NSMutableDictionary *ids=[NSMutableDictionary new];
            for(NSDictionary *r in batch)ids[r[@"id"]]=@YES;
            NSMutableArray *rows=[NSMutableArray new];NSString *time=stamp([NSDate date]);
            for(NSDictionary *r in ROWS){
                if(!ids[r[@"id"]]){[rows addObject:r];continue;}
                NSMutableDictionary *copy=[r mutableCopy];copy[@"sent"]=time;[rows addObject:copy];
            }
            if(!commit(@{@"rows":rows}))notice(self,@"未能保存标记",ReadError);
        });
    };
    [self presentViewController:sheet animated:easeOn() completion:nil];
}
- (void)action:(UIButton *)b{
    if(busy)return;
    if(b.tag==5){showBackups(self);return;}
    if(b.tag==0||b.tag==4){[self pickFile:b.tag==4];return;}
    [self exportRows:b.tag];
}
- (void)pickFile:(BOOL)restore{
    if(restore&&!canRestorePortableBackup()){notice(self,@"恢复需要空账本",restoreWarning);return;}
    NSMutableArray *types=[NSMutableArray new];
    for(NSString *ext in (restore?@[@"json"]:@[@"xlsx",@"csv"])){
        UTType *uti=[UTType typeWithFilenameExtension:ext];if(uti)[types addObject:uti];
    }
    if(!types.count){notice(self,@"未识别此文件类型",nil);return;}
    UIDocumentPickerViewController *picker=[[UIDocumentPickerViewController alloc]initForOpeningContentTypes:types asCopy:YES];
    picker.delegate=self;[self presentViewController:picker animated:easeOn() completion:nil];
}
- (void)exportRows:(long)option{
    if(option==3){[self openBackup:nil restore:NO];return;}
    BOOL delta=option==1;
    NSMutableArray *list=[NSMutableArray new];long excluded=0,uncertain=0;
    for(NSDictionary *r in ROWS){
        if(delta&&(!EQ(r[@"origin"],@"local")||r[@"sent"]))continue;
        if(EQ(r[@"type"],@"退款")){excluded++;continue;}
        if(EQ(r[@"type"],@"报销")||EQ(r[@"type"],@"还款"))uncertain++;
        [list addObject:r];
    }
    if(!list.count){notice(self,@"没有符合条件的记录",nil);return;}
    NSString *summary=F(@"共 %lu 笔，排除 %ld 笔关联退款。含 %ld 笔报销或还款，请在钱迹核对。%@",list.count,excluded,uncertain,delta?@"":@"全量回导可能造成重复。");
    choose(self,summary,@[@"导出钱迹模板 CSV"],^(NSString *s){
        [self share:[makeCSV(list) dataUsingEncoding:4] name:F(@"%@-%@-%@.csv",appDisplayName(),delta?@"新增":@"全部",today()) records:delta?list:nil];
    });
}
- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray *)urls{
    NSURL *url=urls.firstObject;if(!url)return;
    [self performSelector:@selector(parseFile:) withObject:url afterDelay:.38];
}
- (void)resolveRate:(NSString *)code file:(NSURL *)url{
    choose(self,F(@"%@ 缺少折算汇率\n可在原表填写「汇率」列，或为本账本缓存一份参考价。",code),
        @[@"获取最新参考汇率",@"手动输入汇率",@"先看异常行"],^(NSString *choice){
        if([choice hasPrefix:@"先看"]){[self reviewFile:url rates:NO];return;}
        void (^accept)(NSDictionary *)=^(NSDictionary *quote){
            if(!quote||!cacheFXRate(code,quote)){
                notice(self,@"汇率未保存",@"请重新导入并手动填写有效汇率，最多 8 位小数。");return;
            }
            [self parseFile:url];
        };
        if([choice hasPrefix:@"手动"]){
            inputText(self,F(@"1 %@ 可换多少人民币？",code),@"",YES,^(NSString *v){accept(fxParse(v,stamp([NSDate date])));});
        }else{
            [self loading:YES];fetchFXRate(code,^(NSDictionary *q){[self loading:NO];accept(q);});
        }
    });
}
- (void)parseFile:(NSURL *)url{[self reviewFile:url rates:YES];}
- (void)reviewFile:(NSURL *)url rates:(BOOL)resolve{
    if(busy)return;
    if(ReadError){notice(self,@"账本不可写",ReadError);return;}
    [self loading:YES];
    NSDictionary *snapshot=Book;
    runLocal(^{
        @autoreleasepool {
            NSString *ext=url.path.pathExtension.lowercaseString;
            NSUInteger limit=EQ(ext,@"json")?RZMaxBackup:25000000;
            NSData *data=archiveSize(url)>limit?nil:[NSData dataWithContentsOfURL:url];
            if(!data.length||data.length>limit){
                runUI(^{[self loading:NO];notice(self,@"未读取文件",@"原始账单支持 25 MB 以内，完整备份支持 100 MB 以内。");});return;
            }
            if(EQ(ext,@"json")){
                NSDictionary *backup=checkedPortableJSON(data);
                runUI(^{[self loading:NO];[self confirmRestore:backup expected:snapshot];});return;
            }
            NSArray *matrix=EQ(ext,@"xlsx")?[[SheetReader new]read:data]:csvRead(data);
            NSDictionary *plan=previewForBook(matrix,snapshot);
            NSDictionary *stats=plan?profileRows(plan[@"incoming"]):nil;
            runUI(^{
                [self loading:NO];
                if(!plan){notice(self,@"没有识别到账单",@"请选择钱迹原始 XLSX 的第一张表，或保留原始表头的 UTF-8 CSV。");return;}
                if(snapshot!=Book){notice(self,@"账本已更新",@"请重新选择文件。");return;}
                NSString *missing=[plan[@"missingFX"] firstObject];
                if(resolve&&missing){[self resolveRate:missing file:url];return;}
                SyncReview *vc=[SyncReview new];vc->plan=plan;vc->snapshot=snapshot;
                vc->stats=stats;vc->file=url.path.lastPathComponent;
                showSheet(self,vc);
            });
        }
    });
}
@end
static void openImport(UIViewController *vc){
    FileExchange *exchange=[FileExchange new];exchange->importOnOpen=YES;pushPage(vc,exchange);
}
static void openTransfer(UIViewController *vc){pushPage(vc,[FileExchange new]);}
