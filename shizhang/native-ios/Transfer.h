#pragma once
#import "SyncReview.h"
static BOOL checkExchange(void){
    NSMutableDictionary *sample=newRow();sample[@"date"]=@"2026-01-02 09:30:00";sample[@"amount"]=@3250;
    sample[@"coupon"]=@350;sample[@"sub"]=@"午餐";sample[@"note"]=@"测试,换行\n和\"引号\"";sample[@"from"]=@"现金";
    NSArray *matrix=csvRead([makeCSV(@[sample]) dataUsingEncoding:4]);
    NSDictionary *plan=previewTable(matrix,[NSArray array]);
    NSArray *r=plan[@"rows"];
    if(r.count!=1||!EQ(lineFor(r[0]),lineFor(sample))||CENTS(r[0])!=3250)return NO;
    return N(previewTable(matrix,r)[@"repeat"])==1;
}
@interface FileExchange:LedgerScreen <UIDocumentPickerDelegate>{
    @public BOOL importOnOpen;
    @private BOOL busy;
    UIActivityIndicatorView *spinner;
}
@end
@implementation FileExchange
- (void)viewDidLoad{[super viewDidLoad];self.title=@"导入与导出";}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(importOnOpen){importOnOpen=NO;[self pickFile:NO];}
}
- (void)draw{
    NSArray *items=@[@"从钱迹导入或同步",@"导出新增账单",@"导出全部账单",@"备份完整账本",@"恢复到空账本"];
    NSArray *notes=@[@"选择原始 XLSX 或 UTF-8 CSV，先核对再写入",@"仅本机新增且未标记回导的账单",@"含历史账单，回导时注意重复",@"JSON · 保留时间、退款关联和本机设置",@"支持本应用新旧版本的完整 JSON 备份"];
    double y=top+16;
    for(int i=0;i<5;i++){
        UIView *v=block(scroll,box(17,y,width-34,75),PAPER,RZRadiusCard);
        glyph(v,box(14,15,34,45),(@[@"arrow.down.doc",@"square.and.arrow.up",@"doc.on.doc",@"archivebox",@"arrow.clockwise"])[i],21,i<3?GREEN:ORANGE);
        label(v,box(58,11,width-127,25),items[i],16,.37,INK,0);
        label(v,box(58,38,width-127,23),notes[i],13,.09,MUTED,0);
        disclosure(v,box(W(v)-33,22,26,30));
        tap(v,v.bounds,items[i],self,@selector(action:),i);
        y+=i==2?99:85;
    }
    label(scroll,box(20,y,width-40,25),@"回导请在钱迹选「模板导入」，时间保留至分钟。",13,.05,MUTED,0);
    label(scroll,box(20,y+25,width-40,25),@"照片和退款关联仅随完整备份保存。备份为明文。",13,.05,MUTED,0);
    y+=66;
    NSArray *history=Book[@"history"];
    if(history.count){
        y=captionLine(scroll,y,width,@"导入记录");
        for(NSUInteger i=0;i<history.count;i++){
            NSDictionary *h=history[history.count-i-1];
            UIView *card=block(scroll,box(17,y,width-34,100),PAPER,RZRadiusItem);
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
    if(b.tag==0||b.tag==4){[self pickFile:b.tag==4];return;}
    [self exportRows:b.tag];
}
- (void)pickFile:(BOOL)restore{
    if(restore&&ROWS.count){notice(self,@"恢复需要空账本",@"为保护现有数据，不会覆盖本机账单。");return;}
    NSMutableArray *types=[NSMutableArray new];
    for(NSString *ext in (restore?@[@"json"]:@[@"xlsx",@"csv"])){
        UTType *uti=[UTType typeWithFilenameExtension:ext];if(uti)[types addObject:uti];
    }
    if(!types.count){notice(self,@"未识别此文件类型",nil);return;}
    UIDocumentPickerViewController *picker=[[UIDocumentPickerViewController alloc]initForOpeningContentTypes:types asCopy:YES];
    picker.delegate=self;[self presentViewController:picker animated:easeOn() completion:nil];
}
- (void)exportRows:(long)option{
    if(option==3){
        NSDictionary *snapshot=Book;[self loading:YES];
        runLocal(^{
            NSData *bytes=portableBackup(snapshot);
            runUI(^{
                [self loading:NO];
                if(!bytes.length||bytes.length>RZMaxBackup){
                    notice(self,@"未能生成完整备份",bytes.length?@"备份超过 100 MB。请保留现有账本。":@"请先检查账单图片、卡面照片和可用空间。");return;
                }
                [self share:bytes name:F(@"%@备份-%@.json",appDisplayName(),today()) records:nil];
            });
        });return;
    }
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
- (void)loading:(BOOL)enabled{
    busy=enabled;self.navigationController.modalInPresentation=enabled;
    self.navigationItem.leftBarButtonItem=enabled?nil:navButton(@"xmark",self,@selector(close));
    scroll.userInteractionEnabled=!enabled;
    self.title=enabled?@"正在读取并核对…":@"导入与导出";
    [spinner stopAnimating];[spinner removeFromSuperview];spinner=nil;
    if(enabled){
        spinner=[[UIActivityIndicatorView alloc]initWithActivityIndicatorStyle:101];
        spinner.center=(CGPoint){width/2,height/2};[self.view addSubview:spinner];[spinner startAnimating];
    }
}
- (void)parseFile:(NSURL *)url{
    if(busy)return;
    if(ReadError){notice(self,@"账本不可写",ReadError);return;}
    [self loading:YES];
    NSDictionary *snapshot=Book;
    runLocal(^{
        @autoreleasepool {
            NSData *data=[NSData dataWithContentsOfURL:url];
            NSString *ext=url.path.pathExtension.lowercaseString;
            if(!data.length||data.length>(EQ(ext,@"json")?RZMaxBackup:25000000)){
                runUI(^{[self loading:NO];notice(self,@"未读取文件",@"原始账单支持 25 MB 以内，完整备份支持 100 MB 以内。");});return;
            }
            if(EQ(ext,@"json")){
                NSDictionary *backup=[NSJSONSerialization JSONObjectWithData:data options:0 error:0];
                BOOL valid=validBook(backup);
                runUI(^{
                    [self loading:NO];
                    if(!valid||ROWS.count){notice(self,@"备份格式不正确或账本非空",nil);return;}
                    choose(self,@"确认恢复本机账本",@[F(@"恢复 %lu 笔",[(NSArray *)backup[@"rows"] count])],^(NSString *s){
                        if(snapshot==Book&&restorePortableBackup(backup)){
                            NSString *marked=matchPersonalClaims(YES);
                            applyMode();
                            if(!marked)dismissToRoot();
                            else [Tabs dismissViewControllerAnimated:easeOn() completion:^{
                                refreshPage();notice(Tabs,@"待报销标记",marked);
                            }];
                        }else notice(self,@"未能恢复",ReadError?:@"请检查备份中的图片、可用空间及当前账本状态。");
                    });
                });return;
            }
            NSArray *matrix=EQ(ext,@"xlsx")?[[SheetReader new]read:data]:csvRead(data);
            NSDictionary *plan=previewTable(matrix,snapshot[@"rows"]);
            NSDictionary *stats=plan?profileRows(plan[@"incoming"]):nil;
            runUI(^{
                [self loading:NO];
                if(!plan){notice(self,@"没有识别到账单",@"请选择钱迹原始 XLSX 的第一张表，或保留原始表头的 UTF-8 CSV。");return;}
                if(snapshot!=Book){notice(self,@"账本已更新",@"请重新选择文件。");return;}
                SyncReview *vc=[SyncReview new];vc->plan=plan;vc->snapshot=snapshot;
                vc->stats=stats;vc->file=url.path.lastPathComponent;
                showSheet(self,vc);
            });
        }
    });
}
@end
static void openImport(UIViewController *vc){
    FileExchange *exchange=[FileExchange new];exchange->importOnOpen=YES;showSheet(vc,exchange);
}
static void openTransfer(UIViewController *vc){showSheet(vc,[FileExchange new]);}
