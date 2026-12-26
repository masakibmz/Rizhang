#pragma once
static UIButton *goalButton(UIView *host,CGRect f,NSString *name,id target,SEL selector,long tag,BOOL primary){
    UIButton *b=button(host,f,name,primary?(isNight()?plain():WHITE):ORANGE,16,target,selector,tag);
    b.backgroundColor=primary?ORANGE:alpha(ORANGE,.10);roundView(b,16);return b;
}
static void goalOption(UIView *host,double y,NSString *caption,NSString *value,id owner,NSInteger tag){
    double w=W(host);
    UIButton *b=tap(host,box(0,y,w,57),F(@"%@，%@",caption,value),owner,@selector(field:),tag);
    if(y)separator(b,15,0);
    label(b,box(16,0,92,57),caption,16,.19,INK,0);
    label(b,box(105,0,w-143,57),value,15,.21,MUTED,2);
    glyph(b,box(w-32,0,18,57),@"chevron.right",14,MUTED);
}
@interface RZGoalForm:LedgerScreen{
 @public NSString *uid,*goal;
 @private BOOL plan,enabled,working;
    long cycle;
    NSString *name,*first,*deadline,*amountText,*source;
}
@property(weak) LedgerScreen *hostPage;
@end
@implementation RZGoalForm
- (void)viewDidLoad{
    [super viewDidLoad];plan=goal.length>0;
    self.title=plan?(uid?@"编辑计划":@"自动存钱"):(uid?@"编辑目标":@"新建存钱目标");
    NSDictionary *obj=uid?savingItem(plan?savingPlans():savingGoals(),uid):nil;
    enabled=!obj||N(obj[@"enabled"]);name=text(obj[@"name"]);
    NSInteger n=N(obj[plan?@"amount":@"target"]);amountText=n?decimal(n):@"";
    source=text(obj[@"account"]);deadline=text(obj[@"deadline"]);
    first=text(obj[@"first"]);cycle=obj?N(obj[@"cycle"]):GoalMonthly;
    if(!first.length)first=F(@"%@ 09:00:00",shift(today(),1,NO));
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"保存" style:2 target:self action:@selector(save)];
}
- (void)draw{
    double w=width-36,y=top+15;
    UIView *card=block(scroll,box(18,y,w,plan?228:171),PAPER,21);
    if(plan){
        goalOption(card,0,@"来源账户",source.length?accountDisplay(source):@"选择账户",self,0);
        goalOption(card,57,@"每次存入",amountText.length?money(parseAmount(amountText)):@"填写金额",self,1);
        goalOption(card,114,@"起始日期",prefix(first,10),self,2);
        goalOption(card,171,@"执行时间",piece(first,11,5),self,3);
    }else{
        goalOption(card,0,@"目标名称",name.length?name:@"例如，旅行基金",self,0);
        goalOption(card,57,@"目标金额",amountText.length?money(parseAmount(amountText)):@"不限金额",self,1);
        goalOption(card,114,@"目标日期",deadline.length?deadline:@"不限日期",self,2);
    }
    y+=H(card)+15;
    if(plan){
        UISegmentedControl *choice=[[UISegmentedControl alloc]initWithItems:@[@"一次",@"每天",@"每周",@"每月"]];
        choice.frame=box(18,y,w,39);choice.selectedSegmentIndex=cycle;
        [choice addTarget:self action:@selector(frequency:) forControlEvents:changedEvent];[scroll addSubview:choice];y+=54;
        UIView *toggle=block(scroll,box(18,y,w,74),PAPER,19);
        label(toggle,box(15,7,w-93,29),@"启用计划",16,.26,INK,0);
        NSString *next=goalFirstTime(first,cycle,stamp([NSDate date]));
        label(toggle,box(15,36,w-92,24),enabled?(next.length?F(@"下次 %@",prefix(next,16)):@"请选择未来时间"):@"已暂停",13,.12,MUTED,0);
        UISwitch *sw=[UISwitch new];sw.frame=box(w-65,22,51,31);sw.onTintColor=ORANGE;sw.on=enabled;sw.accessibilityLabel=@"启用计划";
        [sw addTarget:self action:@selector(toggle:) forControlEvents:changedEvent];[toggle addSubview:sw];y+=85;
        NSString *rule=cycle==GoalMonthly?@"每月按起始日执行，短月用月末。":cycle==GoalWeekly?F(@"每%@执行。",weekday(prefix(first,10))):@"";
        UILabel *hint=label(scroll,box(23,y,w-10,98),F(@"%@只在日账中留存，不会从支付平台扣款。应用关闭时下次打开补记，余额不足则跳过。达到目标金额后自动暂停。",rule),13,.08,MUTED,0);
        hint.numberOfLines=0;y+=109;
    }else{
        if(deadline.length){button(scroll,box(18,y,w,38),@"清除目标日期",ORANGE,14,self,@selector(clearDate),0);y+=43;}
        UILabel *hint=label(scroll,box(22,y,w-8,58),@"目标金额与日期可选。可以从多个账户存入，实际余额不变，只减少可支配金额。",14,.08,MUTED,0);
        hint.numberOfLines=0;y+=72;
    }
    if(uid){
        UIButton *b=button(scroll,box(18,y,w,50),plan?@"删除计划":@"删除目标",[UIColor systemRedColor],16,self,@selector(remove),0);
        b.backgroundColor=PAPER;roundView(b,16);y+=59;
    }
    [self finish:y];
}
- (void)toggle:(UISwitch *)sw{enabled=sw.on;[self reload];}
- (void)frequency:(UISegmentedControl *)choice{cycle=choice.selectedSegmentIndex;[self reload];feedback();}
- (void)clearDate{deadline=@"";[self reload];}
- (void)field:(UIButton *)button{
    long key=button.tag;
    if(key==0&&plan){
        NSArray *opts=savingsOptions(NO);
        if(!opts.count){notice(self,@"请先在钱包添加日常账户",nil);return;}
        choices(self,@"选择留存来源",opts,source,YES,^(NSString *s){self->source=s;[self reload];});
    }else if(!key){
        inputText(self,@"目标名称",name,NO,^(NSString *s){self->name=cleanCategoryName(s);[self reload];});
    }else if(key==1){
        inputText(self,plan?@"每次存入金额":@"目标金额（留空表示不限）",amountText,YES,^(NSString *s){
            long n=parseAmount(s);
            if(s.length&&n<=0){notice(self,@"请输入大于零的金额",nil);return;}
            self->amountText=n>0?decimal(n):@"";[self reload];
        });
    }else{
        NSString *initial=plan?first:F(@"%@ 09:00:00",deadline.length?deadline:today());
        entryPicker(self,initial,key==3,^(NSString *v){
            if(self->plan)self->first=F(@"%@:00",prefix(v,16));else self->deadline=prefix(v,10);
            [self reload];
        });
    }
}
- (void)complete{
    working=YES;LedgerScreen *presenter=self.hostPage;
    [self dismissViewControllerAnimated:YES completion:^{[presenter reload];refreshPage();}];feedback();
}
- (void)save{
    if(working)return;
    NSString *identifier=uid?:[[NSUUID UUID] UUIDString];
    NSInteger number=amountText.length?parseAmount(amountText):0;
    NSDictionary *record;
    if(plan){
        if(!savingItem(savingGoals(),goal)){notice(self,@"目标已变化",nil);return;}
        if(![savingsOptions(NO) containsObject:source]||!knownAccount(source)){notice(self,@"请选择已填写余额的日常账户",nil);return;}
        if(number<=0){notice(self,@"请填写每次存入金额",nil);return;}
        NSString *next=goalFirstTime(first,cycle,stamp([NSDate date]));
        if(enabled&&!next.length){notice(self,@"请选择未来的执行时间",nil);return;}
        record=@{@"id":identifier,@"goal":goal,@"account":source,@"amount":@(number),@"first":first,
                 @"cycle":@(cycle),@"next":next,@"enabled":@(enabled)};
    }else{
        if(!name.length){notice(self,@"请填写目标名称",nil);return;}
        for(NSDictionary *g in savingGoals())if(!EQ(g[@"id"],uid)&&sameCategoryName(g[@"name"],name)){
            notice(self,@"已有同名目标",nil);return;
        }
        record=@{@"id":identifier,@"name":name,@"deadline":deadline,@"target":@(number)};
    }
    if(!saveGoalItem(plan?@"savingPlans":@"savingGoals",record,NO)){notice(self,@"未能保存",ReadError);return;}
    [self complete];
}
- (void)remove{
    if(!plan&&goalSaved(uid)){notice(self,@"请先取回目标内的存款",@"取回后资金会恢复为原账户的可支配余额。");return;}
    UIAlertController *a=[UIAlertController alertControllerWithTitle:plan?@"删除这条自动计划？":@"删除目标和它的计划？" message:@"已有账户余额不会改变。" preferredStyle:1];
    [a addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [a addAction:[UIAlertAction actionWithTitle:@"删除" style:2 handler:^(UIAlertAction *action){
        BOOL ok=self->plan?saveGoalItem(@"savingPlans",@{@"id":self->uid},YES):closeSavingGoal(self->uid);
        if(ok)[self complete];else notice(self,@"删除失败",ReadError);
    }]];
    [self presentViewController:a animated:YES completion:nil];
}
@end
static void goalForm(LedgerScreen *page,NSString *identifier,NSString *planGoal){
    RZGoalForm *editor=[RZGoalForm new];editor->uid=identifier;editor->goal=planGoal;editor.hostPage=page;
    showSheet(page,editor);
}
@interface RZGoalCenter:LedgerScreen<RZSavingsResult>{
    NSString *selectedGoal;
    __weak UILabel *amountView,*progressLabel;
    __weak UIView *progressFill;
    NSArray *listedPlans;
    long limit;
}
@end
@implementation RZGoalCenter
- (void)viewDidLoad{
    [super viewDidLoad];limit=30;
}
- (void)go:(NSString *)uid{
    [saveConfirmation expire];
    selectedGoal=uid;limit=30;placeScroll(scroll,0);[self reload];appear(scroll,10);feedback();
}
- (void)showSavings:(NSString *)key from:(long)before to:(long)after{
    if(!EQ(key,selectedGoal))return;
    placeScroll(scroll,0);[self reload];
    RZSavingsMotion *motion=[RZSavingsMotion new];
    motion->value=amountView;motion->caption=progressLabel;motion->fill=progressFill;
    motion->target=N(savingItem(savingGoals(),key)[@"target"]);
    motion->initial=before;motion->final=after;[motion start];
}
- (void)close{if(selectedGoal)[self go:nil];else [super close];}
- (BOOL)closesSheetOnBack{return !selectedGoal;}
- (void)add{goalForm(self,nil,nil);}
- (void)edit{goalForm(self,selectedGoal,nil);}
- (void)open:(UIButton *)b{
    if(b.tag>=0&&b.tag<savingGoals().count)[self go:savingGoals()[b.tag][@"id"]];
}
- (void)movement:(UIButton *)b{
    if(b.tag&&!goalSaved(selectedGoal)){notice(self,@"尚未存入",nil);return;}
    openGoalMovement(self,selectedGoal,b.tag!=0);
}
- (void)plan:(UIButton *)b{
    NSString *key=b.tag>=0&&b.tag<listedPlans.count?listedPlans[b.tag][@"id"]:nil;
    goalForm(self,key,selectedGoal);
}
- (void)moreRecords{limit+=50;[self reload];}
- (double)summary:(NSDictionary *)goal y:(double)y index:(long)index{
    BOOL detail=index<0;
    double w=width-36;
    NSString *title=goal[@"name"],*deadline=text(goal[@"deadline"]);
    long n=goalSaved(goal[@"id"]),target=N(goal[@"target"]);
    BOOL reached=target>0&&n>=target;
    UIButton *c=tap(scroll,box(18,y,w,142),F(@"%@，已存 %@",title,money(n)),self,detail?@selector(edit):@selector(open:),index);
    c.backgroundColor=PAPER;roundView(c,22);
    UIView *disc=block(c,box(15,13,35,35),alpha(ORANGE,.11),12);disc.userInteractionEnabled=NO;
    glyph(disc,disc.bounds,reached?@"checkmark":@"target",20,ORANGE);
    label(c,box(60,10,w-100,39),title,18,.44,INK,0);
    glyph(c,box(w-37,11,26,36),detail?@"pencil":@"chevron.right",16,MUTED);
    UILabel *amount=label(c,box(16,50,w*.55-18,40),money(n),25,.55,INK,0);
    amount.font=[UIFont monospacedDigitSystemFontOfSize:25 weight:.55];
    label(c,box(w*.55,55,w*.45-16,32),target?F(@"目标 %@",money(target)):@"自由存钱",14,.16,MUTED,2);
    UIView *line=block(c,box(16,94,w-32,7),alpha(ORANGE,.1),3.5);line.userInteractionEnabled=NO;
    UIView *fill=!Hidden&&target>0?block(line,box(0,0,W(line)*savingsProgress(n,target),7),ORANGE,3.5):nil;
    UILabel *caption=label(c,box(16,105,w*.58-18,28),savingsCaption(n,target),13,.22,reached?GREEN:MUTED,0);
    if(detail){amountView=amount;progressLabel=caption;progressFill=fill;}
    label(c,box(w*.58,105,w*.42-16,28),deadline.length?F(@"%@ 前",deadline):@"不限日期",13,.12,MUTED,2);
    return y+154;
}
- (void)draw{
    double y=top+12,w=width-36;
    NSArray *goals=savingGoals();
    NSDictionary *g=selectedGoal?savingItem(goals,selectedGoal):nil;
    if(!g)selectedGoal=nil;
    self.title=g?@"目标详情":@"存钱";
    self.navigationItem.leftBarButtonItem=navButton(g?@"chevron.left":@"xmark",self,@selector(close));
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:g?@"编辑":@"新建目标" style:0 target:self action:g?@selector(edit):@selector(add)];
    if(!g){
        label(scroll,box(22,y,w-8,24),@"目标已存合计",14,.17,MUTED,0);
        label(scroll,box(21,y+23,w-6,51),money(totalInGoals()),34,.56,INK,0);
        y+=86;
        for(long i=0;i<goals.count;i++)y=[self summary:goals[i] y:y index:i];
        if(!goals.count){
            UIView *emptyState=block(scroll,box(18,y,w,220),PAPER,24);
            glyph(emptyState,box(15,19,w-30,55),@"target",39,ORANGE);
            label(emptyState,box(14,75,w-28,32),@"设定第一个存钱目标",19,.43,INK,1);
            UILabel *tip=label(emptyState,box(24,108,w-48,46),@"可以从多个账户留存，钱还在原处。支持一次存入和定时计划。",14,.09,MUTED,1);tip.numberOfLines=2;
            goalButton(emptyState,box(24,161,w-48,45),@"新建目标",self,@selector(add),0,YES);
            y+=235;
        }
        if(savingsOptions(YES).count){
            label(scroll,box(22,y,w,33),@"已有存款账户",16,.4,INK,0);y+=40;
            for(NSString *key in savingsOptions(YES)){
                UIView *line=block(scroll,box(18,y,w,60),PAPER,17);
                label(line,box(14,0,w*.5-18,60),accountDisplay(key),15,.23,INK,0);
                label(line,box(w*.5,0,w*.5-14,60),fundText(key),16,.39,INK,2);y+=68;
            }
        }
        [self finish:y];return;
    }
    y=[self summary:g y:y index:-1];
    goalButton(scroll,box(18,y,(w-10)*.5,49),@"存入",self,@selector(movement:),0,YES);
    goalButton(scroll,box(28+(w-10)*.5,y,(w-10)*.5,49),@"取回",self,@selector(movement:),1,NO);
    y+=65;
    label(scroll,box(21,y,w-123,42),@"自动存钱",18,.45,INK,0);
    button(scroll,box(width-126,y,108,42),@"＋ 添加计划",ORANGE,15,self,@selector(plan:),-1);y+=47;
    listedPlans=matchingRecords(savingPlans(),@"goal",selectedGoal);
    if(!listedPlans.count){
        UILabel *intro=label(scroll,box(22,y,w-8,47),@"按天、周、月或指定时间自动留存。只调整日账中的可支配余额。",14,.1,MUTED,0);intro.numberOfLines=2;y+=56;
    }
    for(long i=0;i<listedPlans.count;i++){
        NSDictionary *p=listedPlans[i];NSString *key=p[@"account"];
        NSString *status=N(p[@"enabled"])?F(@"下次 %@",prefix(p[@"next"],16)):(N(p[@"cycle"])?@"已暂停":@"已结束");
        if(text(p[@"reason"]).length)status=p[@"reason"];
        UIButton *b=tap(scroll,box(18,y,w,96),F(@"编辑%@计划",accountDisplay(key)),self,@selector(plan:),i);
        b.backgroundColor=PAPER;roundView(b,18);
        tile(b,13,13,34,badgeName(key));
        label(b,box(57,8,w-186,33),accountDisplay(key),16,.34,INK,0);
        label(b,box(w-132,8,99,33),money(N(p[@"amount"])),16,.44,INK,2);
        glyph(b,box(w-31,8,17,34),@"chevron.right",13,MUTED);
        label(b,box(57,38,w-73,23),planLabel(p),14,.14,MUTED,0);
        label(b,box(57,61,w-73,24),status,13,.12,text(p[@"reason"]).length?ORANGE:MUTED,0);
        y+=104;
    }
    NSArray *origins=goalSources(selectedGoal,YES);
    if(origins.count){
        label(scroll,box(21,y,w,42),@"存款来源",17,.42,INK,0);y+=43;
        for(NSString *key in origins){
            tile(scroll,23,y+8,29,badgeName(key));
            label(scroll,box(62,y,w-155,45),accountDisplay(key),15,.22,INK,0);
            label(scroll,box(width-151,y,128,45),money(goalPair(selectedGoal,key)),15,.39,INK,2);y+=45;
        }
    }
    NSArray *events=matchingRecords(savingJournal(),@"goal",selectedGoal);
    if(events.count){
        y+=10;label(scroll,box(21,y,w,40),@"存取记录",17,.42,INK,0);y+=43;
        long shown=0;
        for(NSDictionary *e in events){
            if(shown++>=limit){button(scroll,box(18,y,w,48),@"更多记录",ORANGE,15,self,@selector(moreRecords),0);y+=52;break;}
            long delta=N(e[@"delta"]);
            NSString *op=!delta?@"跳过":delta<0?@"取回":text(e[@"plan"]).length?@"自动存入":@"存入";
            label(scroll,box(22,y,w-117,28),F(@"%@ · %@",op,accountDisplay(e[@"account"])),15,.28,INK,0);
            label(scroll,box(width-135,y,112,28),delta?money(delta):@"—",15,.38,delta>0?ORANGE:INK,2);
            label(scroll,box(22,y+26,w-4,22),F(@"%@  %@",prefix(e[@"date"],16),text(e[@"reason"])),13,.05,MUTED,0);
            y+=56;
        }
    }
    [self finish:y+10];
}
@end
static void openGoals(UIViewController *vc){
    [saveConfirmation expire];showSheet(vc,[RZGoalCenter new]);
}
