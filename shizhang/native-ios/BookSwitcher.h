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
        UIView *row=block(scroll,box(RZInset,y,w,74),PAPER,RZRadiusCard);
        UIButton *open=tap(row,box(0,0,w-54,74),F(@"%@，%@",item[@"name"],current?@"当前账本":@"切换到此账本"),self,@selector(selectBook:),i);
        glyph(open,box(10,0,39,74),current?@"checkmark.circle.fill":@"book.closed",22,current?ORANGE:MUTED);
        label(open,box(52,11,w-110,26),item[@"name"],RZTypeBody,RZSemibold,INK,0);
        NSString *detail=current?(ReadError?@"暂时无法读取":F(@"正在使用 · %lu 笔",ROWS.count)):F(@"创建于 %@",prefix(item[@"createdAt"],10));
        label(open,box(52,38,w-110,23),detail,RZTypeCaption,RZRegular,MUTED,0);
        UIButton *rename=tap(row,box(w-54,8,54,58),F(@"重命名%@",item[@"name"]),self,@selector(renameBook:),i);
        glyph(rename,rename.bounds,@"pencil",18,ORANGE);
        y+=74+RZSpaceS;
    }
    UIButton *add=button(scroll,box(RZInset,y,w,RZFormRow),@"＋  新建账本",ORANGE,RZTypeBody,self,@selector(newBook),0);
    surfaceStyle(add,RZRadiusCard);
    y+=RZFormRow+RZSpaceM;
    UILabel *info=label(scroll,box(RZInset+4,y,w-8,68),@"每个账本独立保存流水、账户、预算和备份。新建后将切换到空账本。自动计划和还款提醒仅处理当前账本。",RZTypeCaption,RZRegular,MUTED,0);
    info.numberOfLines=4;
    [self finish:y+85];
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
