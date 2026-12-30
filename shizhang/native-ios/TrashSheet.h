#pragma once
// Each action carries its immutable transaction. A delayed touch must not
// target the next entry after an expiry pass or a table reload.
@interface RZTrashAction:RZPressButton
@property(strong) NSDictionary *record;
@end
@implementation RZTrashAction @end

enum { RZTrashRowHeight=92,RZTrashRestoreWidth=62 };
@interface RZTrashCell:UITableViewCell{
 @public RZTrashAction *info,*restore;
    UILabel *name,*price,*meta,*retention;
    UIView *rule;
}
@end
@implementation RZTrashCell @end

@interface RZTrashSheet:LedgerScreen<UITableViewDataSource>{
    UITableView *table;
    UILabel *hint;
    NSArray *records;
    BOOL busy;
}
@property(weak) LedgerScreen *source;
@end
@implementation RZTrashSheet
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"账单回收站";
    hint=label(self.view,box(0,0,0,0),@"",RZTypeCaption,RZRegular,MUTED,0);
    hint.numberOfLines=2;
    table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];
    boundScroll(table);table.rowHeight=table.estimatedRowHeight=RZTrashRowHeight;
    table.separatorStyle=0;table.dataSource=self;table.clipsToBounds=YES;
    surfaceStyle(table,RZRadiusCard);[self.view addSubview:table];
    if(returnHandler)[table.panGestureRecognizer requireGestureRecognizerToFail:returnHandler->pan];
}
- (void)draw{
    records=trashRows();
    BOOL empty=!records.count;
    table.hidden=hint.hidden=empty;scroll.hidden=!empty;
    self.navigationItem.rightBarButtonItem=empty?nil:[[UIBarButtonItem alloc]initWithTitle:@"清空" style:0 target:self action:@selector(confirmClear)];
    double w=width-2*RZInset;
    if(empty){
        UIView *panel=block(scroll,box(RZInset,top+RZSpaceXL,w,RZEmptyHeight+RZSpaceXL),PAPER,RZRadiusCard);
        emptyState(panel,panel.bounds,@"trash",@"回收站为空",@"删除的账单会在这里保留 30 天。",@"返回设置",self,@selector(close));
        [self finish:top+RZSpaceXL+H(panel)];[table reloadData];return;
    }
    hint.frame=box(RZPageInset,top+RZSpaceXS,width-2*RZPageInset,RZAction);
    hint.textColor=trashExpiryError?semantic(RZNegative):MUTED;
    hint.text=trashExpiryError?F(@"到期清理未完成\n%@",trashExpiryError):
        F(@"%lu 笔 · 删除 30 天后自动清除\n恢复后按原日期更新收支和账户余额。",records.count);
    double y=top+RZAction+RZSpaceM;
    double space=hi(RZTrashRowHeight,height-bottom-y-RZSpaceL);
    table.frame=box(RZInset,y,w,lo(space,records.count*RZTrashRowHeight));
    double offset=table.contentOffset.y;
    surfaceStyle(table,RZRadiusCard);[table reloadData];placeScroll(table,offset);
}
- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section{return records.count;}
- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path{
    RZTrashCell *cell=(RZTrashCell *)[view dequeueReusableCellWithIdentifier:@"trash"];
    if(!cell){
        cell=[[RZTrashCell alloc]initWithStyle:0 reuseIdentifier:@"trash"];
        cell.backgroundColor=PAPER;cell.selectionStyle=0;
    }
    double w=W(view),h=RZTrashRowHeight,infoWidth=w-RZTrashRestoreWidth-RZSpaceM;
    if(!cell->info||W(cell->info)!=infoWidth){
        UIView *host=cell.contentView;empty(host);
        cell->info=[[RZTrashAction alloc]initWithFrame:box(0,0,infoWidth,h)];
        [cell->info addTarget:self action:@selector(inspect:) forControlEvents:tapEvent];[host addSubview:cell->info];
        double inset=RZSpaceL,available=infoWidth-inset-RZSpaceS,amount=lo(136,available*.56);
        cell->name=label(cell->info,box(inset,10,available-amount-RZSpaceXS,26),@"",RZTypeBody,RZSemibold,INK,0);
        cell->price=amountLabel(cell->info,box(infoWidth-RZSpaceS-amount,10,amount,26),@"",RZTypeBody,RZBold,INK,2);
        cell->meta=label(cell->info,box(inset,36,available,21),@"",RZTypeCaption,RZRegular,MUTED,0);
        cell->retention=label(cell->info,box(inset,58,available,22),@"",RZTypeCaption,RZRegular,MUTED,0);
        cell->restore=[[RZTrashAction alloc]initWithFrame:box(infoWidth,(h-RZAction)*.5,RZTrashRestoreWidth,RZAction)];
        cell->restore.pressStyle=RZPressKey;
        [cell->restore addTarget:self action:@selector(recover:) forControlEvents:tapEvent];[host addSubview:cell->restore];
        label(cell->restore,cell->restore.bounds,@"恢复",RZTypeValue,RZSemibold,ORANGE,1);
        cell->rule=block(host,box(inset,0,w-2*inset,RZStroke),hairlineColor(),0);
        cell->rule.userInteractionEnabled=NO;
    }
    NSDictionary *r=records[path.row];
    cell->info.record=cell->restore.record=r;
    cell->name.text=displayRowLabel(r);
    cell->price.text=money(CENTS(r));cell->price.textColor=rowColor(r);
    cell->meta.text=F(@"%@ · %@ · %@",prefix(r[@"date"],10),r[@"type"],rowAccounts(r));
    NSInteger left=RZTrashDays-(civilDay(today())-civilDay(r[@"deletedAt"]));
    NSString *expiry=left<=0?@"今天到期":F(@"剩余 %ld 天",(long)lo(left,RZTrashDays));
    cell->retention.text=F(@"%@ 删除 · %@",piece(r[@"deletedAt"],5,11),expiry);
    cell->retention.textColor=left<=1?ORANGE:MUTED;
    cell->rule.hidden=path.row==0;
    cell->restore.backgroundColor=selectionTint();roundView(cell->restore,RZRadiusControl);
    cell->info.accessibilityLabel=F(@"%@，%@，%@，%@",cell->name.text,cell->price.text,cell->meta.text,cell->retention.text);
    cell->restore.accessibilityLabel=F(@"恢复%@，%@，%@",cell->name.text,cell->price.text,prefix(r[@"date"],10));
    return cell;
}
- (void)inspect:(RZTrashAction *)sender{
    NSDictionary *r=sender.record;
    if(!r||self.presentedViewController)return;
    NSString *message=F(@"%@ · %@\n%@\n%@\n删除于 %@",r[@"type"],money(CENTS(r)),rowAccounts(r),r[@"date"],r[@"deletedAt"]);
    if(text(r[@"note"]).length)message=F(@"%@\n%@",message,r[@"note"]);
    if(arrayOrEmpty(r[@"receiptPhotos"]).count)message=F(@"%@\n账单图片将随记录一并恢复。",message);
    notice(self,displayRowLabel(r),message);
}
- (void)updated{
    [self reload];[self.source reload];refreshPage();
    [HapticsManager send:RZSuccess];
}
- (void)recover:(RZTrashAction *)sender{
    if(busy||self.presentedViewController||!sender.record)return;
    busy=YES;NSString *reason=nil;
    NSDictionary *deleted=sender.record;
    BOOL changed=expireTrash(stamp([NSDate date]));
    if(restoreTrashRecord(deleted,&reason))[self updated];
    else{
        if(changed){[self.source reload];refreshPage();}
        [self reload];notice(self,@"未能恢复",reason);
    }
    busy=NO;
}
- (void)confirmClear{
    if(busy||!records.count||self.presentedViewController)return;
    NSArray *snapshot=records;
    [HapticsManager send:RZWarning];
    UIAlertController *confirm=[UIAlertController alertControllerWithTitle:@"彻底清空回收站？"
        message:F(@"将清除回收站里的 %lu 笔账单，无法在此恢复。此前保存的备份不受影响。",snapshot.count) preferredStyle:1];
    [confirm addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [confirm addAction:[UIAlertAction actionWithTitle:@"彻底清空" style:2 handler:^(UIAlertAction *a){
        if(snapshot!=trashRows()){[self reload];notice(self,@"回收站已变化",@"请核对当前记录后重新清空。");return;}
        self->busy=YES;NSString *reason=nil;
        if(emptyTrash(&reason))[self updated];else notice(self,@"清空失败",reason);
        self->busy=NO;
    }]];
    [self presentViewController:confirm animated:easeOn() completion:nil];
}
@end
static void openTrash(UIViewController *vc){
    if(vc.presentedViewController)return;
    [saveConfirmation expire];
    RZTrashSheet *page=[RZTrashSheet new];
    if([vc isKindOfClass:[LedgerScreen class]])page.source=(LedgerScreen *)vc;
    if(expireTrash(stamp([NSDate date]))){[page.source reload];refreshPage();}
    pushPage(vc,page);
}
