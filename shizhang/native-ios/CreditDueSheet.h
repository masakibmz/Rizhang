#pragma once
// A single foreground prompt groups the day's bills. Notification permission
// is unrelated to this in-app check. Dismissal never touches the ledger.
static NSString *const duePromptPreference=@"RZLastPresentedDueDay";
@interface RZTodayCredit:LedgerScreen {
 @public NSString *day;
 @private NSString *recipient;
    NSArray *due,*payers,*history;
    NSDictionary *shownBook;
    long amount;
    BOOL busy,reveal,completed;
}
@end
@implementation RZTodayCredit
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"今日还款";
    prepareCues();
    self.navigationItem.leftBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"暂不还" style:0 target:self action:@selector(close)];
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(!Demo&&EQ(day,today())&&due.count)
        [[NSUserDefaults standardUserDefaults] setInteger:civilDay(day) forKey:bookPreference(duePromptPreference)];
}
- (NSString *)figure:(long)n{
    return moneyWithPrivacy(n,Hidden&&!reveal);
}
- (void)privacy{reveal=!reveal;[self reload];}
- (void)pickBill:(UIButton *)b{
    if(busy||b.tag>=due.count||EQ(recipient,due[b.tag]))return;
    recipient=due[b.tag];amount=0;[self reload];feedback();
}
- (void)editAmount{
    if(busy||self.presentedViewController)return;
    NSDictionary *snapshot=shownBook;
    NSString *key=recipient,*date=day;
    inputText(self,@"本次还款金额",amount&&(!Hidden||reveal)?decimal(amount):@"",YES,^(NSString *s){
        if(snapshot!=Book||!EQ(key,self->recipient)||!EQ(date,today())){
            [self reload];notice(self,@"账期或账本已变化",@"刚才输入的金额未采用，请重新核对后填写。");return;
        }
        long n=parseAmount(s);
        if(n<=0){notice(self,@"请输入大于零的金额",@"金额最多保留两位小数。");return;}
        NSDictionary *bill=creditPromptBill(self->recipient,self->day);
        if(bill[@"amount"]&&n>outstandingCredit(self->recipient,bill)){
            notice(self,@"超过本期剩余应还",@"请核对金额后再记录。");return;
        }
        self->amount=n;[self reload];
    });
}
- (void)records{
    if(history.count)openList(self,history,@"还款记录");
}
- (void)confirmFrom:(UIButton *)sender{
    if(busy||self.presentedViewController||sender.tag<0||sender.tag>=payers.count)return;
    if(!amount){[self editAmount];return;}
    if(Hidden&&!reveal){notice(self,@"请先核对还款金额",@"点右上角的眼睛，可暂时查看本页金额。");return;}
    NSString *payer=payers[sender.tag],*key=recipient;
    NSDictionary *snapshot=shownBook;
    long value=amount;
    NSDictionary *preview=nil;
    NSString *problem=prepareDuePayment(snapshot,day,key,payer,value,stamp([NSDate date]),&preview);
    if(problem){[self reload];notice(self,@"暂时无法记录",problem);return;}
    [HapticsManager prepareSave];
    NSString *info=F(@"%@ → %@\n还款 %@\n仅记录已发生的还款，不会发起银行扣款。",
        accountDisplay(payer),accountDisplay(key),[self figure:value]);
    RZReleaseChoice post=^(NSArray *sources){
        if(self->busy)return;
        self->busy=YES;
        [HapticsManager prepareSave];
        NSString *priorDay=Day;
        NSString *posted=nil;
        NSString *now=stamp([NSDate date]);
        NSString *error=postDuePaymentWithSources(snapshot,self->day,key,payer,value,now,sources,&posted);
        if(error){
            self->busy=NO;[self reload];notice(self,@"未记录还款",error);return;
        }
        NSDictionary *saved=Book;
        NSString *title=sources.count?@"已取回差额并记还款":@"已记还款";
        NSString *undo=sources.count?@"撤销还款和取回":@"撤销还款";
        savedFeedback(RZRecorded,YES);
        [saveConfirmation expire];
        // For several cards leave the remaining choices in the same sheet.
        NSArray *left=self->due.count>1?todayCreditKeys(self->day):nil;
        if(left.count&&(![left containsObject:key]||left.count>1)){
            self->recipient=nil;self->amount=0;self->busy=NO;self->completed=YES;
            [self reload];placeScroll(self->scroll,0);refreshPage();
            showSaveConfirmation(title,snapshot,saved,priorDay,self,undo);
            return;
        }
        lastSavedRecord=posted;
        returnToDay();
        [self dismissViewControllerAnimated:easeOn() completion:^{
            refreshPage();showSaveConfirmation(title,snapshot,saved,priorDay,nil,undo);
        }];
    };
    NSDictionary *issue=entryShortfalls(nil,preview).firstObject;
    if(issue){warnBalance(self,issue,info,Hidden&&!reveal,nil,post);return;}
    UIAlertController *confirm=[UIAlertController alertControllerWithTitle:@"确认已还款？" message:info preferredStyle:1];
    [confirm addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [confirm addAction:[UIAlertAction actionWithTitle:@"确认记还款" style:0 handler:^(UIAlertAction *a){post(nil);}]];
    [self presentViewController:confirm animated:easeOn() completion:nil];
}
- (void)draw{
    double w=width-2*RZInset,y=top+9;
    due=EQ(day,today())?todayCreditKeys(day):[NSArray array];
    if(!due.count){
        label(scroll,box(RZInset,y+30,w,48),@"请回钱包核对最新账单",16,.25,MUTED,1);
        button(scroll,box(RZInset,y+86,w,46),@"关闭",ORANGE,16,self,@selector(close),0);
        [self finish:y+144];return;
    }
    if(![due containsObject:recipient?:@""]){recipient=due.firstObject;amount=0;}
    if(!amount||shownBook!=Book)amount=outstandingCredit(recipient,creditPromptBill(recipient,day));
    shownBook=Book;
    self.navigationItem.leftBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:completed?@"完成":@"暂不还" style:0 target:self action:@selector(close)];
    if(Hidden){
        self.navigationItem.rightBarButtonItem=navButton(reveal?@"eye":@"eye.slash",self,@selector(privacy));
        self.navigationItem.rightBarButtonItem.accessibilityLabel=reveal?@"隐藏本页金额":@"临时显示本页金额";
    }
    label(scroll,box(RZInset,y,w,32),F(@"今天有 %lu 个账户到还款日",due.count),18,.5,INK,0);y+=39;
    UIView *bills=block(scroll,box(RZInset,y,w,56*due.count),PAPER,RZRadiusCard);
    for(long i=0;i<due.count;i++){
        NSString *key=due[i];BOOL selected=EQ(recipient,key);
        NSDictionary *bill=creditPromptBill(key,day);
        NSString *balance=bill[@"amount"]?[self figure:outstandingCredit(key,bill)]:@"待核对";
        UIButton *b=tap(bills,box(0,56*i,w,56),F(@"%@，本期剩余 %@",accountDisplay(key),balance),self,@selector(pickBill:),i);
        tile(b,13,13,30,badgeName(key));
        label(b,box(52,0,w*.45-36,56),accountDisplay(key),16,.33,INK,0);
        amountLabel(b,box(w*.45+19,0,w*.55-62,56),balance,RZTypeBody,RZBold,INK,2);
        if(selected)selectionMark(b,box(w-36,0,22,56));
        else glyph(b,box(w-36,0,22,56),@"circle",RZTypeSection,MUTED);
        if(i)separator(bills,52,i*56);
    }
    y+=H(bills)+12;
    history=cardPayments(recipient);
    UIButton *edit=tap(scroll,box(RZInset,y,w,56),@"修改本次还款金额",self,@selector(editAmount),0);
    surfaceStyle(edit,RZRadiusItem);
    label(edit,box(15,0,99,56),@"本次还款",16,.24,INK,0);
    trailingValue(edit,box(111,0,w-126,56),amount?[self figure:amount]:@"填写金额",18,.48,ORANGE);
    y+=62;
    if(history.count){
        NSString *last=prefix(history.firstObject[@"date"],10);
        UIButton *see=tap(scroll,box(RZInset,y,w,44),@"查看还款记录",self,@selector(records),0);
        label(see,box(4,0,w-121,44),F(@"上次还款  %@",last),13,.08,MUTED,0);
        trailingValue(see,box(w-115,0,111,44),@"还款记录",14,.16,ORANGE);y+=45;
    }
    label(scroll,box(RZInset,y,w,34),@"选择付款账户",16,.42,INK,0);y+=37;
    NSMutableArray *options=[NSMutableArray new];
    for(NSString *a in accounts())if(!creditType(accountKind(a)))[options addObject:a];
    payers=options;
    if(!payers.count){
        label(scroll,box(RZInset,y,w,48),@"请先在钱包添加付款账户",15,.18,MUTED,1);y+=50;
    }else{
        UIView *choices=block(scroll,box(RZInset,y,w,payers.count*57),PAPER,RZRadiusCard);
        for(long i=0;i<payers.count;i++){
            NSString *key=payers[i];BOOL known=knownAccount(key);
            long available=known?payableFunds(key):0;
            BOOL low=known&&amount>0&&available<amount;
            BOOL covered=low&&actualFunds(key)>=amount;
            NSString *detail=known?F(@"%@ %@",covered?@"可取回补足":low?@"实际余额不足":@"可支付",
                [self figure:covered?amount-available:low?actualFunds(key):available]):@"未填写余额";
            UIButton *row=tap(choices,box(0,57*i,w,57),F(@"%@，%@",accountDisplay(key),detail),self,@selector(confirmFrom:),i);
            tile(row,14,14,29,badgeName(key));
            label(row,box(53,0,w*.43-40,57),accountDisplay(key),15,.25,INK,0);
            trailingValue(row,box(w*.43+16,0,w*.57-31,57),detail,14,.14,covered?ORANGE:low?semantic(RZNegative):MUTED);
            if(i)separator(choices,53,i*57);
        }
        y+=H(choices);
    }
    UILabel *hint=label(scroll,box(23,y+8,w-10,50),@"只记录已发生的还款。已记过的流水无需重复添加，暂不还可稍后在钱包处理。",13,.08,MUTED,0);
    hint.numberOfLines=0;
    [self finish:y+108];
}
@end
