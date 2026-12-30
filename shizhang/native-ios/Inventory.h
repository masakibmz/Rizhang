#pragma once
#import "Pages.h"

// This summary is shared by the import preview and the active ledger. The
// preview counts the entire input file, not just the records to be inserted.
static double bookSummary(UIView *parent,double y,double width,NSDictionary *stats,NSArray *rows){
    double w=width-2*RZInset;
    UIView *card=block(parent,box(RZInset,y,w,185),PAPER,RZRadiusCard);
    NSDictionary *books=stats[@"books"];
    NSString *bookName=books.count==1?books.allKeys.firstObject:books.count?F(@"%lu 个账本",books.count):@"本机账本";
    label(card,box(16,13,w-119,27),bookName,18,.43,INK,0);
    label(card,box(w-128,13,111,27),F(@"%ld 笔",N(stats[@"count"])),18,.49,ORANGE,2);
    label(card,box(16,43,w-32,22),F(@"%@   至   %@",prefix(stats[@"first"],10),prefix(stats[@"last"],10)),14,.1,MUTED,0);
    label(card,box(16,67,w-32,23),F(@"跨度 %ld 天   ·   %ld 天有记录   ·   %lu 个月",N(stats[@"span"]),N(stats[@"days"]),[(NSDictionary *)stats[@"months"] count]),14,.13,INK,0);
    separator(card,16,102);
    Totals t=sum(rows,nil);double half=(w-32)/2;
    for(int i=0;i<2;i++){
        label(card,box(16+i*half,113,half,20),i?@"净支出":@"收入",13,.13,MUTED,i?2:0);
        amountLabel(card,box(16+i*half,136,half,33),money(i?t.out:t.in),20,.48,i?INK:GREEN,i?2:0);
    }
    return y+199;
}
static double infoLine(UIView *card,double y,NSString *k,NSString *v,BOOL arrow){
    double w=W(card);
    if(y>0)separator(card,15,y);
    label(card,box(16,y,w*.49,46),k,15,.16,INK,0);
    label(card,box(w*.49+10,y,w*.51-(arrow?42:26),46),v,15,.21,MUTED,2);
    if(arrow)disclosure(card,box(w-28,y+8,16,30));
    return y+46;
}
static double captionLine(UIView *host,double y,double width,NSString *s){
    label(host,box(RZInset,y,width-2*RZInset,29),s,17,.45,INK,0);return y+37;
}
static double noteLine(UIView *host,double y,double width,NSString *s,BOOL warning){
    double n=hi(1,floor((width-52)/14));
    double height=hi(28,(1+floor(s.length/n))*22+10);
    UILabel *l=label(host,box(RZInset,y,width-2*RZInset,height),s,14,.05,warning?semantic(RZNegative):MUTED,0);l.numberOfLines=0;
    return y+height+5;
}
static void summaryLine(UIView *card,double *y,NSString *key,NSString *textValue,id vc,SEL action,long tag){
    double begin=*y;
    *y=infoLine(card,*y,key,textValue,action!=0);
    if(action)tap(card,box(0,begin,W(card),46),key,vc,action,tag);
}
static NSArray *kinds(void){return @[@"支出",@"收入",@"转账",@"退款",@"还款",@"报销"];}
static double typePanel(UIView *host,double y,double width,NSDictionary *stats,id target,SEL action){
    UIView *card=block(host,box(RZInset,y,width-2*RZInset,1),PAPER,RZRadiusCard);double cy=0;
    for(NSString *type in kinds()){
        long n=N(stats[@"types"][type]);if(!n)continue;
        NSString *v=F(@"%ld 笔",n);
        if(EQ(type,@"退款"))v=F(@"%ld 笔 · 关联 %ld 笔",n,N(stats[@"linked"]));
        summaryLine(card,&cy,type,v,target,action,[kinds() indexOfObject:type]);
    }
    card.frame=box(RZInset,y,width-2*RZInset,cy);return y+cy+15;
}
@interface BookOverview:LedgerScreen{
    NSInteger mode;
    NSMutableArray *links;
}
@end
@implementation BookOverview
- (void)viewDidLoad{[super viewDidLoad];self.title=@"账本概览";}
- (void)switchView:(UISegmentedControl *)seg{
    mode=seg.selectedSegmentIndex;[self reload];[scroll setContentOffset:(CGPoint){0,0} animated:NO];
}
- (void)draw{
    links=[NSMutableArray new];
    NSDictionary *stats=catalog();
    double y=top+RZSpaceM,w=width-2*RZInset;
    UISegmentedControl *seg=segments(@[@"概览",@"分类",@"按月",@"账户"],@"概览范围");
    seg.selectedSegmentIndex=mode;seg.frame=box(RZInset,y,w,37);[seg addTarget:self action:@selector(switchView:) forControlEvents:changedEvent];[scroll addSubview:seg];
    y+=51;
    if(mode==0){
        y=bookSummary(scroll,y,width,stats,ROWS);
        y=typePanel(scroll,y,width,stats,self,@selector(showType:));
        UIView *card=block(scroll,box(RZInset,y,w,1),PAPER,RZRadiusCard);double cy=0;
        infoLine(card,cy,@"一级分类",F(@"%lu 个",[(NSDictionary *)stats[@"categories"] count]),NO);cy+=46;
        summaryLine(card,&cy,@"二级分类",F(@"%lu 个 · %ld 笔",[(NSDictionary *)stats[@"children"] count],N(stats[@"withSub"])),self,@selector(special:),0);
        summaryLine(card,&cy,@"有备注",F(@"%ld 笔",N(stats[@"notes"])),self,@selector(special:),1);
        summaryLine(card,&cy,@"含优惠券",F(@"%ld 笔",N(stats[@"coupons"])),self,@selector(special:),2);
        summaryLine(card,&cy,@"未指定账户",F(@"%ld 笔",N(stats[@"noAccount"])),self,@selector(special:),3);
        if(N(stats[@"linked"])){
            summaryLine(card,&cy,@"全额退款",F(@"%ld 笔",N(stats[@"full"])),self,@selector(special:),4);
            summaryLine(card,&cy,@"部分退款",F(@"%ld 笔",N(stats[@"partial"])),self,@selector(special:),5);
            summaryLine(card,&cy,@"跨月退款",F(@"%ld 笔",N(stats[@"crossMonth"])),self,@selector(special:),6);
        }
        card.frame=box(RZInset,y,w,cy);y+=cy+12;
        y=noteLine(scroll,y,width,@"退款按到账日抵减支出，转账和还款只将手续费计入支出。",NO);
    }else if(mode==1){
        for(NSString *type in @[@"支出",@"收入"]){
            NSArray *names=categoriesFor(type);if(!names.count)continue;
            y=captionLine(scroll,y,width,F(@"%@ · %lu 个一级分类",type,names.count));
            UIView *card=block(scroll,box(RZInset,y,w,names.count*54),PAPER,RZRadiusCard);
            for(NSUInteger j=0;j<names.count;j++){
                NSString *key=names[j];double p=j*54;
                if(j)separator(card,56,p);
                tile(card,14,p+10,34,key);
                NSString *title=categoryTitle(type,nil,key);
                label(card,box(59,p,w-174,54),title,16,.29,INK,0);
                trailingValue(card,box(w-112,p,96,54),F(@"%ld 笔",N(stats[@"byCategory"][type][key])),14,.15,MUTED);
                tap(card,box(0,p,w,54),title,self,@selector(category:),links.count);[links addObject:@[type,key]];
            }
            y+=H(card)+14;
        }
    }else if(mode==2){
        NSArray *months=[[(NSDictionary *)stats[@"months"] allKeys] sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){return [b compare:a];}];
        UIView *card=block(scroll,box(RZInset,y,w,months.count*73),PAPER,RZRadiusCard);
        for(NSUInteger j=0;j<months.count;j++){
            NSString *key=months[j];NSDictionary *record=stats[@"months"][key];double p=j*73;
            if(j)separator(card,15,p);
            label(card,box(15,p+8,w*.60,25),key,17,.43,INK,0);
            trailingValue(card,box(w-120,p+8,104,25),F(@"%ld 笔",N(record[@"count"])),14,.17,MUTED);
            amountLabel(card,box(15,p+36,w-28,25),F(@"收入 %@    支出 %@",money(N(record[@"income"])),money(N(record[@"expense"]))),14,.16,MUTED,0);
            tap(card,box(0,p,w,73),key,self,@selector(month:),j);
        }
        y+=H(card)+12;
        y=noteLine(scroll,y,width,@"每月按自然月统计。点月份查看该月全部明细。",NO);
    }else{
        NSArray *names=rankedNames(stats[@"names"]);
        for(NSString *name in names){
            UIView *v=block(scroll,box(RZInset,y,w,68),PAPER,RZRadiusItem);
            label(v,box(15,9,w*.47,23),name,16,.36,INK,0);
            label(v,box(15,33,w*.47,23),F(@"%ld 笔流水",N(stats[@"names"][name])),13,.1,MUTED,0);
            trailingValue(v,box(w*.49,12,w*.51-15,43),money(N(stats[@"flows"][name])),17,.35,INK);
            tap(v,v.bounds,name,self,@selector(account:),0);y+=78;
        }
        if(N(stats[@"noAccount"])){
            UIButton *b=button(scroll,box(RZInset,y,w,52),F(@"未指定账户 · %ld 笔",N(stats[@"noAccount"])),INK,15,self,@selector(special:),3);
            surfaceStyle(b,RZRadiusItem);y+=63;
        }
        y=noteLine(scroll,y,width,@"显示流水净变动。导出表不含期初余额，空账户不并入其他账户。",NO);
    }
    [self finish:y];
}
- (void)showType:(UIButton *)sender{
    NSString *type=kinds()[sender.tag];openList(self,matchingRecords(ROWS,@"type",type),type);
}
- (void)special:(UIButton *)sender{
    NSMutableArray *list=[NSMutableArray new];
    for(NSDictionary *r in ROWS){
        NSDictionary *original=catalog()[@"byId"][r[@"ref"]];
        BOOL linked=original&&EQ(r[@"type"],@"退款");
        if((sender.tag==0&&text(r[@"sub"]).length)||(sender.tag==1&&text(r[@"note"]).length)||
           (sender.tag==2&&N(r[@"coupon"]))||(sender.tag==3&&!text(r[@"from"]).length)||
           (sender.tag==4&&linked&&CENTS(original)==CENTS(r))||(sender.tag==5&&linked&&CENTS(original)>CENTS(r))||
           (sender.tag==6&&linked&&!EQ(prefix(r[@"date"],7),prefix(original[@"date"],7))))[list addObject:r];
    }
    openList(self,list,sender.accessibilityLabel);
}
- (void)category:(UIButton *)sender{
    NSArray *pair=links[sender.tag];NSString *type=pair[0],*key=pair[1];
    NSArray *list=matchingRecords(matchingRecords(ROWS,@"type",type),@"category",key);
    NSArray *nested=subcategoriesFor(type,key);
    NSString *name=categoryTitle(type,nil,key),*title=F(@"%@ · %@",type,name);
    BOOL income=EQ(type,@"收入");
    if(!nested.count){openCategoryList(self,list,title,key,nil,income,nil);return;}
    NSMutableArray *options=[NSMutableArray new];
    for(NSString *sub in nested)[options addObject:categoryTitle(type,key,sub)];
    [options insertObject:@"全部明细" atIndex:0];[options addObject:@"无二级分类"];
    choose(self,title,options,^(NSString *choice){
        if(EQ(choice,@"全部明细"))openCategoryList(self,list,title,key,nil,income,nil);
        else{
            NSString *child=EQ(choice,@"无二级分类")?@"":nested[[options indexOfObject:choice]-1];
            openCategoryList(self,matchingRecords(list,@"sub",child),F(@"%@ / %@",name,choice),key,child,income,nil);
        }
    });
}
- (void)month:(UIButton *)sender{
    NSString *period=sender.accessibilityLabel;
    openFilteredList(self,rowsFor(period),period,^BOOL(NSDictionary *row){return matchesListPeriod(row,period,nil);});
}
- (void)account:(UIButton *)sender{
    NSString *name=sender.accessibilityLabel;
    openList(self,rowsForAccount(name),name);
}
@end
static void openProfile(UIViewController *vc){pushPage(vc,[BookOverview new]);}

