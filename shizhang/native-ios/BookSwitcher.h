#pragma once
@interface RZBookSwitcher:LedgerScreen @end
@implementation RZBookSwitcher
- (void)viewDidLoad{[super viewDidLoad];self.title=@"我的账本";}
- (void)draw{
    double y=top+RZSpaceL,w=width-2*RZInset;
    NSArray *items=BookIndex[@"books"];
    for(NSInteger i=0;i<items.count;i++){
        NSDictionary *item=items[i];
        BOOL current=EQ(item[@"id"],ActiveBookID);
        BOOL removable=canDeleteLedgerBook(item[@"id"]);
        double actionX=w-(removable?2*RZAction:RZAction)-RZSpaceS;
        UIView *row=block(scroll,box(RZInset,y,w,74),PAPER,RZRadiusCard);
        UIButton *open=tap(row,box(0,0,actionX,74),F(@"%@，%@",item[@"name"],current?@"当前账本":@"切换到此账本"),self,@selector(selectBook:),i);
        glyph(open,box(10,0,39,74),current?@"checkmark.circle.fill":@"book.closed",22,current?ORANGE:MUTED);
        label(open,box(52,11,actionX-56,26),item[@"name"],RZTypeBody,RZSemibold,INK,0);
        NSString *detail=current?(ReadError?@"暂时无法读取":F(@"正在使用 · %lu 笔",ROWS.count)):F(@"创建于 %@",prefix(item[@"createdAt"],10));
        label(open,box(52,38,actionX-56,23),detail,RZTypeCaption,RZRegular,MUTED,0);
        UIButton *rename=tap(row,box(actionX,RZSpaceS,RZAction,RZFormRow),F(@"重命名%@",item[@"name"]),self,@selector(renameBook:),i);
        glyph(rename,rename.bounds,@"pencil",18,ORANGE);
        if(removable){
            UIButton *remove=tap(row,box(actionX+RZAction,RZSpaceS,RZAction,RZFormRow),F(@"删除账本%@",item[@"name"]),self,@selector(askDeleteBook:),i);
            glyph(remove,remove.bounds,@"trash",17,semantic(RZNegative));
        }
        y+=74+RZSpaceS;
    }
    UIButton *add=button(scroll,box(RZInset,y,w,RZFormRow),@"＋  新建账本",ORANGE,RZTypeBody,self,@selector(newBook),0);
    surfaceStyle(add,RZRadiusCard);
    y+=RZFormRow+RZSpaceM;
    UILabel *info=label(scroll,box(RZInset,y,w,68),@"每个账本独立保存流水、账户、预算和备份。新建后将切换到空账本。自动计划和还款提醒仅处理当前账本。",RZTypeCaption,RZRegular,MUTED,0);
    info.numberOfLines=4;
    [self finish:y+85];
}
- (void)askDeleteBook:(UIButton *)sender{
    NSDictionary *index=BookIndex;
    if(self.presentedViewController||sender.tag<0||sender.tag>=[index[@"books"] count])return;
    NSDictionary *item=index[@"books"][sender.tag];
    NSString *uid=item[@"id"];
    if(!canDeleteLedgerBook(uid))return;
    BOOL current=EQ(uid,ActiveBookID);
    NSString *message=F(@"%@此账本在本机的流水、账户、照片、备份和偏好将永久删除，无法恢复。已导出的文件和云端数据不受影响。",
                         current?@"删除后将切换到其他账本。\n":@"");
    UIAlertController *ask=[UIAlertController alertControllerWithTitle:F(@"删除账本「%@」？",item[@"name"]) message:message preferredStyle:1];
    [ask addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [ask addAction:[UIAlertAction actionWithTitle:@"永久删除" style:2 handler:^(UIAlertAction *action){
        if(!deleteLedgerBook(index,uid)){
            [self reload];notice(self,@"未删除账本",ReadError?:@"请等待备份完成，并检查其他账本能否正常打开和本机剩余空间。");return;
        }
        feedback();
        if(!current){[self reload];refreshPage();showResult(@"账本已删除");}
    }]];
    [HapticsManager send:RZWarning];[self presentViewController:ask animated:easeOn() completion:nil];
}
- (void)selectBook:(UIButton *)sender{
    NSString *uid=BookIndex[@"books"][sender.tag][@"id"];
    if(!ReadError&&EQ(uid,ActiveBookID)){[self close];return;}
    if(!switchLedgerBook(uid)){
        notice(self,@"未切换账本",@"请等待备份结束，或检查账本文件和剩余空间。原账本已保留。");return;
    }
    feedback();
}
- (void)editName:(NSDictionary *)item{
    inputText(self,item?@"重命名账本":@"新建账本",item[@"name"]?:@"",NO,^(NSString *s){
        if(!(item?renameLedgerBook(item[@"id"],s):createLedgerBook(s))){
            notice(self,@"账本未更改",@"请输入不重复的 1 至 32 字名称。备份期间请稍后再试，并检查本机空间。");return;
        }
        feedback();
        if(item){[self reload];refreshPage();}
    });
}
- (void)renameBook:(UIButton *)sender{[self editName:BookIndex[@"books"][sender.tag]];}
- (void)newBook{[self editName:nil];}
@end
