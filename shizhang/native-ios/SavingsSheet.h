#pragma once
@interface RZSavingsSheet:LedgerScreen{
 @public NSString *target,*goalID;
    BOOL withdrawal;
 @private NSArray *sources;
    NSMutableDictionary *parts;
    BOOL physical,done;
    NSString *date;
}
@end
@implementation RZSavingsSheet
- (void)viewDidLoad{
    [super viewDidLoad];
    parts=[NSMutableDictionary new];date=stamp([NSDate date]);
    physical=!goalID&&withdrawal&&!savedIn(target);
    self.title=goalID?(withdrawal?@"取回":@"存入目标"):(withdrawal?@"取回存款":@"存入存款");
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"记账" style:2 target:self action:@selector(save)];
}
- (void)draw{
    double w=width-36,y=top+12;
    long total=savingsTotal(parts);
    UIButton *summary=tap(scroll,box(18,y,w,106),@"选择存款账户",self,@selector(pickTarget),0);
    summary.backgroundColor=PAPER;roundView(summary,20);
    if(goalID){
        glyph(summary,box(12,8,34,36),@"target",22,ORANGE);
        summary.userInteractionEnabled=NO;
    }else tile(summary,14,12,30,badgeName(target));
    label(summary,box(54,6,w-94,42),goalID?savingItem(savingGoals(),goalID)[@"name"]:accountDisplay(target),17,.42,INK,0);
    if(!goalID&&savingsOptions(YES).count>1)glyph(summary,box(w-39,9,25,34),@"chevron.down",14,MUTED);
    label(summary,box(15,49,w*.48-18,19),withdrawal?@"本次取回":@"本次存入",13,.12,MUTED,0);
    label(summary,box(14,68,w*.52-20,31),money(total),21,.51,ORANGE,0);
    label(summary,box(w*.53,49,w*.47-15,19),@"记账后存款",13,.12,MUTED,2);
    long balance=goalID?goalSaved(goalID):currentFunds(target);
    label(summary,box(w*.53,68,w*.47-15,31),money(balance+(withdrawal?-total:total)),19,.43,INK,2);
    y+=118;
    if(!goalID){
        UISegmentedControl *mode=[[UISegmentedControl alloc]initWithItems:@[withdrawal?@"释放留存":@"留在原账户",withdrawal?@"已实际转回":@"已实际转出"]];
        mode.frame=box(18,y,w,36);mode.selectedSegmentIndex=physical;
        [mode addTarget:self action:@selector(method:) forControlEvents:changedEvent];[scroll addSubview:mode];y+=43;
    }
    NSString *help=physical?@"适用于已经实际划转的资金。日账只记账，不会发起银行转账。":withdrawal?@"释放各账户的留存，增加可支配余额，实际余额不变。":@"资金仍在原账户。已存部分从可支配余额中扣除，只在存款里统计一次。";
    UILabel *tip=label(scroll,box(22,y,w-8,41),help,13,.06,MUTED,0);tip.numberOfLines=2;y+=51;
    label(scroll,box(20,y,w*.51,36),withdrawal?@"取回到哪些账户":@"从哪些账户存入",16,.43,INK,0);
    button(scroll,box(width-150,y,132,36),F(@"%@  ›",prefix(date,10)),ORANGE,14,self,@selector(changeDate),0);y+=41;
    NSMutableArray *list=[NSMutableArray new];
    for(NSString *a in (goalID?goalSources(goalID,withdrawal):savingsOptions(NO))){
        if(!goalID&&withdrawal&&!physical&&savedPair(a,target)<=0)continue;
        [list addObject:a];
    }
    sources=list;
    if(sources.count){
        UIView *card=block(scroll,box(18,y,w,sources.count*67),PAPER,20);
        for(long i=0;i<sources.count;i++){
            NSString *key=sources[i];
            UIButton *row=tap(card,box(0,i*67,w,67),F(@"%@，填写金额",accountDisplay(key)),self,@selector(editPart:),i);
            if(i)separator(row,59,0);
            tile(row,13,16,35,badgeName(key));
            label(row,box(59,7,w-195,27),accountDisplay(key),16,.31,INK,0);
            NSString *caption=withdrawal&&!physical?F(@"已存 %@",money(goalID?goalPair(goalID,key):savedPair(key,target))):F(@"可支配 %@",fundText(key));
            label(row,box(59,33,w-179,23),caption,13,.05,MUTED,0);
            label(row,box(w-131,9,102,49),parts[key]?money(N(parts[key])):@"填写金额",parts[key]?17:14,.28,parts[key]?ORANGE:MUTED,2);
            glyph(row,box(w-26,0,16,67),@"chevron.right",12,MUTED);
        }
        y+=H(card)+16;
    }else{
        UILabel *emptyLabel=label(scroll,box(22,y,w-8,75),withdrawal?@"当前没有可取回的留存。已删除的原账户可在设置中恢复。":@"请先新建日常账户并填写余额。",14,.15,MUTED,1);
        emptyLabel.numberOfLines=0;y+=86;
    }
    NSString *cta=parts.count?(goalID?F(@"确认%@ · %lu 个账户",withdrawal?@"取回":@"存入",parts.count):F(@"记录 %lu 笔转账",parts.count)):@"请选择账户并填写金额";
    UIButton *ok=button(scroll,box(18,y,w,52),cta,parts.count?(dark?plain():WHITE):MUTED,17,self,@selector(save),0);
    ok.backgroundColor=parts.count?ORANGE:PAPER;roundView(ok,17);ok.userInteractionEnabled=parts.count>0;
    [self finish:y+55];
}
- (void)pickTarget{
    NSArray *opts=savingsOptions(YES);if(opts.count<2)return;
    choices(self,@"选择存款账户",opts,target,YES,^(NSString *name){
        if(EQ(self->target,name))return;
        self->target=name;[self->parts removeAllObjects];
        self->physical=self->withdrawal&&!savedIn(name);[self reload];
    });
}
- (void)changeDate{
    entryPicker(self,date,NO,^(NSString *v){self->date=v;[self reload];});
}
- (void)method:(UISegmentedControl *)sender{
    physical=sender.selectedSegmentIndex==1;
    if(withdrawal)[parts removeAllObjects];
    [self reload];feedback();
}
- (void)editPart:(UIButton *)b{
    if(b.tag<0||b.tag>=sources.count)return;
    NSString *key=sources[b.tag];
    NSString *title=F(@"%@ · %@金额",accountDisplay(key),withdrawal?@"取回":@"存入");
    inputText(self,title,parts[key]?decimal(N(parts[key])):@"",YES,^(NSString *value){
        long n=value.length?parseAmount(value):0;
        if(n<0){notice(self,@"请检查金额",@"最多保留两位小数。");return;}
        if(n)self->parts[key]=@(n);else [self->parts removeObjectForKey:key];
        [self reload];feedback();
    });
}
- (void)save{
    if(done)return;
    NSString *error=nil,*priorDay=Day;
    NSDictionary *prior=Book;
    if(goalID&&[prefix(date,10) compare:today()]>0){notice(self,@"请选择今天或更早日期",@"未来的存入请使用自动计划。");return;}
    NSInteger limit=goalID?N(savingItem(savingGoals(),goalID)[@"target"]):0,previous=goalSaved(goalID);
    BOOL saved=goalID?saveToGoal(goalID,parts,withdrawal,date,&error):depositSavings(target,parts,withdrawal,physical,date,&error);
    if(!saved){
        notice(self,@"尚未记账",error);return;
    }
    done=YES;
    NSDictionary *after=Book;
    BOOL reached=limit>0&&previous<limit&&goalSaved(goalID)>=limit;
    NSString *title=saveFeedbackEnabled()?(withdrawal?@"已取回":reached?@"目标达成！":@"又存下一笔！"):nil;
    [Tabs dismissViewControllerAnimated:YES completion:^{
        refreshPage();showSaveConfirmation(title,prior,after,priorDay,!self->withdrawal,reached);
    }];
}
@end
static void openGoalMovement(UIViewController *owner,NSString *uid,BOOL withdrawal){
    if(!uid.length||owner.presentedViewController)return;
    [saveConfirmation expire];
    RZSavingsSheet *vc=[RZSavingsSheet new];vc->goalID=uid;vc->withdrawal=withdrawal;
    showSheet(owner,vc);
}
static void openSavings(UIViewController *owner,NSString *key,BOOL withdrawal){
    if(!key.length||owner.presentedViewController)return;
    [saveConfirmation expire];
    RZSavingsSheet *vc=[RZSavingsSheet new];vc->target=key;vc->withdrawal=withdrawal;
    showSheet(owner,vc);
}
