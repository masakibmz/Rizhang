#pragma once
#import "Inventory.h"
#import "Workbook.h"
#import "PersonalBalances.h"

static void runLocal(void (^job)(void)){
    static NSOperationQueue *jobs;
    if(!jobs){jobs=[NSOperationQueue new];jobs.maxConcurrentOperationCount=1;}
    [jobs addOperationWithBlock:job];
}
static void runUI(void (^job)(void)){[[NSOperationQueue mainQueue] addOperationWithBlock:job];}

@interface SourceDifferences:LedgerScreen{
@public NSDictionary *plan; NSArray *differences;
}
@end
@implementation SourceDifferences
- (void)draw{
    double w=width-2*RZInset,y=top+RZSpaceM;
    y=noteLine(scroll,y,width,@"上下两行分别为本机和文件内容。同步前请确认要保留的版本。",NO);
    NSUInteger displayed=0;
    for(NSDictionary *r in differences){
        if(displayed++>=100){y=noteLine(scroll,y,width,@"变更较多，仅显示前 100 条。可以分时段导出以便逐一检查。",YES);break;}
        UIView *v=block(scroll,box(RZInset,y,w,159),PAPER,RZRadiusCard);
        label(v,box(15,8,w-30,23),F(@"ID   %@",r[@"id"]),13,.14,MUTED,0);
        for(int i=0;i<2;i++){
            NSDictionary *a=i?r:plan[@"old"][r[@"id"]];double topY=31+60*i;
            if(i)separator(v,15,topY);
            label(v,box(15,topY+6,51,21),i?@"文件":@"本机",14,.38,i?ORANGE:INK,0);
            label(v,box(68,topY+6,w-83,21),F(@"%@  %@  %@",a[@"date"],a[@"type"],money(CENTS(a))),14,.23,INK,2);
            label(v,box(15,topY+30,w-31,22),F(@"%@ %@  %@  %@  %@",a[@"category"],a[@"sub"],a[@"from"],a[@"to"],a[@"note"]),13,.12,MUTED,0);
        }
        y+=170;
    }
    [self finish:y];
}
@end

@interface SyncReview:LedgerScreen{
@public
    NSDictionary *plan,*snapshot,*stats;
    NSString *file;
    BOOL saving,changed,overwrite,linkReturns;
}
@end
@implementation SyncReview
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"核对钱迹账单";changed=YES;overwrite=NO;
}
- (void)draw{
    NSDictionary *selected=linkReturns?planLinkingConfirmedReturns(plan):plan;
    NSArray *newRows=selected[@"rows"],*updates=plan[@"updates"],*conflicts=plan[@"conflicts"];
    BOOL ok=canSync(plan);double w=width-2*RZInset;
    NSInteger skipped=N(plan[@"trashSkipped"]),related=N(plan[@"relatedSkipped"]);
    if(skipped&&!N(plan[@"total"])){
        UIView *card=block(scroll,box(RZInset,top+RZSpaceM,w,RZEmptyHeight),PAPER,RZRadiusCard);
        emptyState(card,card.bounds,@"trash",F(@"已跳过 %ld 笔",(long)skipped),@"账单或关联原单已有删除标记，未写入。",@"完成",self,@selector(close));
        [self finish:top+RZSpaceM+H(card)];return;
    }
    double y=bookSummary(scroll,top+RZSpaceM,width,stats,plan[@"incoming"]);
    UIView *counts=block(scroll,box(RZInset,y,w,80),PAPER,RZRadiusCard);
    NSArray *names=@[@"新增",@"相同",@"有变更",@"本机已改"];
    NSArray *values=@[@(newRows.count),plan[@"repeat"],@(updates.count),@(conflicts.count)];
    for(int j=0;j<4;j++){
        double span=(w-16)/4;
        label(counts,box(8+j*span,10,span,31),[values[j] description],23,.45,j==0?GREEN:((j>1&&N(values[j]))?ORANGE:INK),1);
        label(counts,box(8+j*span,43,span,22),names[j],13,.16,MUTED,1);
    }
    y+=90;
    NSMutableArray *rates=[NSMutableArray new];
    for(NSDictionary *row in plan[@"incoming"])if(row[@"fxRate"]){
        NSString *info=F(@"%@ × %@",row[@"currency"],fxText(row[@"fxRate"]));
        if(![rates containsObject:info])[rates addObject:info];
        if(rates.count==6)break;
    }
    if(rates.count)y=noteLine(scroll,y,width,F(@"按人民币汇总，汇率示例为 %@。请核对交易日实际汇率。",[rates componentsJoinedByString:@"、"]),NO);
    if(skipped){
        NSString *reason=related?F(@"，其中 %ld 笔的关联原单已删除",(long)related):@"";
        y=noteLine(scroll,y,width,F(@"已跳过 %ld 笔已删除记录%@。以上合计不含这些记录，需恢复时请先打开回收站。",(long)skipped,reason),NO);
    }
    if(!ok){
        y=noteLine(scroll,y,width,F(@"文件共 %ld 行，异常 %ld 行，关联缺失 %ld 笔。本次未写入，请核对原始表格。",N(plan[@"total"])+skipped,N(plan[@"errors"]),N(plan[@"broken"])),YES);
        for(NSString *msg in plan[@"issues"])y=noteLine(scroll,y,width,msg,YES);
    }
    if(![plan[@"identified"] boolValue])
        y=noteLine(scroll,y,width,@"文件没有原始 ID，按时间、分类、金额、账户等字段逐笔匹配。不能识别已修改的旧账单。",NO);
    if(N(plan[@"hydrate"]))
        y=noteLine(scroll,y,width,F(@"有 %ld 笔由旧版导入。会补齐原始字段，金额和笔数不变。",N(plan[@"hydrate"])),NO);
    if(ok&&(updates.count||conflicts.count)){
        if(updates.count){
            chevronButton(scroll,box(RZInset,y,w,44),F(@"查看 %lu 笔钱迹变更",updates.count),@"chevron.right",ORANGE,15,self,@selector(diff:),0);
            y+=47;
            UISegmentedControl *seg=segments(@[@"只补新增",@"同步钱迹变更"],@"同步方式");
            seg.frame=box(RZInset,y,w,36);seg.selectedSegmentIndex=changed?1:0;
            [seg addTarget:self action:@selector(choice:) forControlEvents:changedEvent];[scroll addSubview:seg];y+=43;
        }
        if(conflicts.count){
            chevronButton(scroll,box(RZInset,y,w,44),F(@"查看 %lu 笔本机冲突",conflicts.count),@"chevron.right",ORANGE,15,self,@selector(diff:),1);
            y+=47;
            UISegmentedControl *seg=segments(@[@"保留本机修改",@"用文件覆盖"],@"同步方式");
            seg.tag=1;seg.frame=box(RZInset,y,w,36);seg.selectedSegmentIndex=overwrite?1:0;
            [seg addTarget:self action:@selector(choice:) forControlEvents:changedEvent];[scroll addSubview:seg];y+=43;
        }
        y=noteLine(scroll,y,width,@"仅匹配同一原始 ID。不在文件中的账单和本机新增账单会继续保留。",NO);
    }
    if(ok&&[plan[@"candidates"] count]){
        NSUInteger n=[plan[@"candidates"] count];
        y=noteLine(scroll,y,width,F(@"%lu 笔和已标记回导的本机账单完全匹配。有关联时会沿用钱迹 ID，避免金额重复累计。",n),NO);
        chevronButton(scroll,box(RZInset,y,w,44),@"核对可能回导的账单",@"chevron.right",ORANGE,15,self,@selector(diff:),2);y+=47;
        UISegmentedControl *seg=segments(@[@"视为不同账单",@"关联已回导账单"],@"同步方式");
        seg.tag=2;seg.frame=box(RZInset,y,w,36);seg.selectedSegmentIndex=linkReturns?1:0;
        [seg addTarget:self action:@selector(choice:) forControlEvents:changedEvent];[scroll addSubview:seg];y+=45;
    }
    NSInteger num=updateCount(plan,changed,overwrite);
    if(ok){
        NSString *title=num?F(@"新增 %lu 笔，更新 %ld 笔",newRows.count,num):
          newRows.count?F(@"确认导入 %lu 笔",newRows.count):N(plan[@"hydrate"])?@"补齐原始字段":@"完成核对，不作更改";
        if(linkReturns)title=F(@"确认同步，关联 %lu 笔回导",[(NSArray *)plan[@"candidates"] count]);
        UIButton *save=button(scroll,box(RZInset,y+4,w,52),title,onAccent(),RZTypeLead,self,@selector(confirm),0);
        save.backgroundColor=ORANGE;roundView(save,RZRadiusItem);y+=72;
        y=noteLine(scroll,y,width,[plan[@"identified"] boolValue]?@"按原始 ID 核对，同一秒发生的不同消费会分别保留。":@"同一文件重复导入不增加相同账单。",NO);
    }
    y=captionLine(scroll,y,width,skipped?@"本次核对内容":@"文件内容");
    y=typePanel(scroll,y,width,stats,nil,0);
    UIView *meta=block(scroll,box(RZInset,y,w,230),PAPER,RZRadiusCard);
    infoLine(meta,0,@"原表字段",F(@"%lu 列",[(NSArray *)plan[@"header"] count]),NO);
    infoLine(meta,46,@"一级 / 二级分类",F(@"%lu / %lu",[(NSDictionary *)stats[@"categories"] count],[(NSDictionary *)stats[@"children"] count]),NO);
    infoLine(meta,92,@"账户 / 未指定",F(@"%lu 个 / %ld 笔",[(NSDictionary *)stats[@"names"] count],N(stats[@"noAccount"])),NO);
    infoLine(meta,138,@"全额 / 部分退款",F(@"%ld / %ld 笔",N(stats[@"full"]),N(stats[@"partial"])),NO);
    infoLine(meta,184,@"优惠 / 备注",F(@"%ld / %ld 笔",N(stats[@"coupons"]),N(stats[@"notes"])),NO);
    y+=243;
    y=noteLine(scroll,y,width,@"按退款到账时间抵减支出。转账与还款不重复计入消费，优惠不会重复扣减。",NO);
    y=noteLine(scroll,y,width,file,NO);[self finish:y];
}
- (void)choice:(UISegmentedControl *)s{
    if(s.tag==2)linkReturns=s.selectedSegmentIndex==1;else if(s.tag)overwrite=s.selectedSegmentIndex==1;else changed=s.selectedSegmentIndex==1;
    [self reload];
}
- (void)diff:(UIButton *)sender{
    SourceDifferences *d=[SourceDifferences new];d->plan=plan;d->differences=plan[sender.tag==2?@"candidates":sender.tag?@"conflicts":@"updates"];
    d.title=sender.tag==2?@"核对已回导记录":sender.tag?@"本机改动":@"钱迹改动";showSheet(self,d);
}
- (void)confirm{
    if(saving||!canSync(plan))return;
    if(![plan[@"rows"] count]&&!updateCount(plan,changed,overwrite)&&!N(plan[@"hydrate"])){[self close];return;}
    if(overwrite&&[plan[@"conflicts"] count]){
        UIAlertController *a=[UIAlertController alertControllerWithTitle:@"覆盖本机修改？" message:F(@"有 %lu 笔在本机编辑过。同步后将采用文件中的内容。",[(NSArray *)plan[@"conflicts"] count]) preferredStyle:1];
        [a addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
        [a addAction:[UIAlertAction actionWithTitle:@"使用文件内容" style:2 handler:^(UIAlertAction *x){[self write];}]];
        [self presentViewController:a animated:easeOn() completion:nil];return;
    }
    [self write];
}
- (void)write{
    if(saving)return;
    if(snapshot!=Book){notice(self,@"账本已发生变化",@"请重新选择文件后核对。");return;}
    if(ReadError){notice(self,@"未能保存",ReadError);return;}
    saving=YES;self.navigationController.modalInPresentation=YES;
    self.navigationItem.leftBarButtonItem=nil;self.title=@"正在核对并保存…";scroll.userInteractionEnabled=NO;
    BOOL change=changed,force=overwrite;
    NSDictionary *selected=linkReturns?planLinkingConfirmedReturns(plan):plan;
    runLocal(^{
        NSDictionary *patch=mergePatch(selected,self->snapshot,self->file,change,force);
        runUI(^{
            self->saving=NO;self.navigationController.modalInPresentation=NO;
            self.navigationItem.leftBarButtonItem=navButton(@"xmark",self,@selector(close));self.title=@"核对钱迹账单";self->scroll.userInteractionEnabled=YES;
            if(!patch||self->snapshot!=Book||!commit(patch)){
                notice(self,@"同步未完成",ReadError?:@"账单校验或本机写入失败，原账本未替换。");return;
            }
            NSString *marked=matchPersonalClaims(YES);
            Day=today();impact();
            NSDictionary *summary=[Book[@"history"] lastObject];
            NSString *message=F(@"新增 %ld 笔，更新 %ld 笔，相同 %ld 笔，保留本机 %ld 笔。\n当前账本共 %lu 笔，已写入并回读核对。",N(summary[@"count"]),N(summary[@"updates"]),N(summary[@"matched"]),N(summary[@"preserved"]),ROWS.count);
            if(N(summary[@"paired"]))message=F(@"%@\n已关联回导记录 %ld 笔。",message,N(summary[@"paired"]));
            if(N(self->plan[@"trashSkipped"]))message=F(@"%@\n已跳过回收站相关记录 %ld 笔。",message,N(self->plan[@"trashSkipped"]));
            if(marked)message=F(@"%@\n%@",message,marked);
            [Tabs dismissViewControllerAnimated:easeOn() completion:^{
                returnToDay();refreshPage();
                UIAlertController *a=[UIAlertController alertControllerWithTitle:@"同步完成" message:message preferredStyle:1];
                [a addAction:[UIAlertAction actionWithTitle:@"查看账本概览" style:0 handler:^(UIAlertAction *x){openProfile(Tabs);}]];
                [a addAction:[UIAlertAction actionWithTitle:@"完成" style:1 handler:nil]];
                [Tabs presentViewController:a animated:easeOn() completion:nil];
            }];
        });
    });
}
@end
