#pragma once
enum { RZHistoryBatch=20 };
@interface RZReconcileSheet:LedgerScreen {
 @public NSString *account;
 @private NSDictionary *snapshot;
    UISegmentedControl *mode,*sign;
    UITextField *input;
    UILabel *difference,*hint,*fieldTitle;
    UIButton *confirm;
    BOOL credit,reveal,busy;
    NSInteger limit;
    double end,fieldY;
}
@end
@implementation RZReconcileSheet
- (void)viewDidLoad{
    [super viewDidLoad];
    limit=RZHistoryBatch;
    mode=segments(@[@"余额校准",@"校准历史"],@"账户对账");
    mode.frame=box(0,0,lo(212,W(self.view)-130),34);mode.selectedSegmentIndex=0;
    [mode addTarget:self action:@selector(changeMode) forControlEvents:changedEvent];
    self.navigationItem.titleView=mode;
    sign=segments(@[@"待还",@"溢缴"],@"信用账户余额方向");
    sign.selectedSegmentIndex=knownAccount(account)&&actualFunds(account)>0?1:0;
    [sign addTarget:self action:@selector(changed) forControlEvents:changedEvent];
    input=[UITextField new];amountFieldStyle(input,RZTypeAmount);input.textAlignment=2;
    input.placeholder=@"0.00";
    [input addTarget:self action:@selector(changed) forControlEvents:1<<17];
    [input addTarget:self action:@selector(editingChanged) forControlEvents:(1<<16)|(1<<18)];
}
- (void)endInput{[input resignFirstResponder];}
- (void)editingChanged{
    UIBarButtonItem *item=nil;
    if(input.firstResponder){
        item=navButton(@"keyboard.chevron.compact.down",self,@selector(endInput));
        item.accessibilityLabel=@"收起键盘";
    }else if(Hidden){
        item=navButton(reveal?@"eye":@"eye.slash",self,@selector(privacy));
        item.accessibilityLabel=reveal?@"隐藏本页金额":@"临时显示本页金额";
    }
    self.navigationItem.rightBarButtonItem=item;
    [self.view setNeedsLayout];
}
- (void)changeMode{
    [input resignFirstResponder];[self reload];placeScroll(scroll,0);feedback();
}
- (void)privacy{
    reveal=!reveal;
    if(!reveal){[input resignFirstResponder];input.text=@"";}
    [self reload];feedback();
}
- (NSString *)figure:(NSInteger)value{
    if(!Hidden||!reveal)return money(value);
    return F(@"%@¥%@",value<0?@"−":@"",decimal(value<0?-value:value));
}
- (NSString *)balance:(NSInteger)value credit:(BOOL)isCredit{
    if(!isCredit||(Hidden&&!reveal))return [self figure:value];
    return F(@"%@ %@",value>0?@"溢缴":@"待还",[self figure:value<0?-value:value]);
}
- (NSString *)change:(NSInteger)delta{
    return delta>0&&(!Hidden||reveal)?F(@"+%@",[self figure:delta]):[self figure:delta];
}
- (void)changed{
    BOOL over=credit&&sign.selectedSegmentIndex==1;
    fieldTitle.text=credit?(over?@"实际溢缴":@"实际待还"):@"实际余额";
    input.accessibilityLabel=fieldTitle.text;
    RZBalanceCheck check;
    NSString *error=checkActualBalance(snapshot,account,input.text,over,&check);
    BOOL valid=!error;
    NSString *value=valid?(check.known?[self change:check.delta]:@"首次设置"):@"—";
    rollAmount(difference,value,check.delta>=0);
    hint.text=input.text.length&&error?error:credit?@"按正数填写。只调整账户余额，不抵扣本期应还。":
        savedAt(account)>0?F(@"余额应包含留存的 %@。留存金额不会改变。",[self figure:savedAt(account)]):
        savedIn(account)>0?@"只填实际转入的存款，留在其他账户的金额无需计入。":@"只调整账户余额，不计入收支和预算。";
    confirm.userInteractionEnabled=valid;
    confirm.backgroundColor=valid?ORANGE:PAPER;
    [confirm setTitleColor:valid?onAccent():MUTED forState:0];
}
- (void)verify{
    if(busy||self.presentedViewController||(Hidden&&!reveal))return;
    [input resignFirstResponder];
    NSString *typed=[input.text copy];
    BOOL surplus=credit&&sign.selectedSegmentIndex==1;
    NSDictionary *prior=snapshot;
    RZBalanceCheck check;
    NSString *error=checkActualBalance(prior,account,typed,surplus,&check);
    if(error){[self reload];notice(self,@"请重新核对",error);return;}
    NSString *before=check.known?[self balance:check.before credit:credit]:@"未设置";
    NSString *summary=F(@"%@\n%@ → %@\n仅修改日账中的余额并保留历史，不产生收支。",accountDisplay(account),
                        before,[self balance:check.after credit:credit]);
    UIAlertController *dialog=[UIAlertController alertControllerWithTitle:check.known?@"确认校准余额？":@"确认设置余额？"
        message:summary preferredStyle:1];
    [dialog addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [dialog addAction:[UIAlertAction actionWithTitle:@"确认" style:0 handler:^(UIAlertAction *action){
        if(self->busy)return;
        self->busy=YES;
        NSString *problem=postAdjustment(prior,self->account,typed,surplus,stamp([NSDate date]));
        if(problem){
            self->busy=NO;[self reload];notice(self,@"未校准",problem);return;
        }
        [saveConfirmation expire];[HapticsManager send:RZSuccess];
        [self dismissViewControllerAnimated:easeOn() completion:^{refreshPage();}];
    }]];
    [self presentViewController:dialog animated:easeOn() completion:nil];
}
- (double)historyAt:(double)y width:(double)w{
    NSArray *items=adjustmentsForAccount(account);
    if(!items.count){
        UIView *card=block(scroll,box(RZInset,y,w,RZEmptyHeight),PAPER,RZRadiusCard);
        emptyState(card,card.bounds,@"clock.arrow.circlepath",@"还没有校准记录",@"核对余额后，可在这里查看每次变动。",@"去对账",self,@selector(backToCheck));
        return y+H(card);
    }
    NSInteger count=items.count<limit?items.count:limit;
    double row=RZRecordRow+RZSpaceM;
    UIView *card=block(scroll,box(RZInset,y,w,row*count),PAPER,RZRadiusCard);
    for(NSInteger i=0;i<count;i++){
        NSDictionary *event=items[i];
        BOOL debt=N(event[@"credit"]),known=N(event[@"known"]);
        double origin=row*i,inner=w-2*RZSpaceL;
        if(i)separator(card,RZSpaceL,origin);
        label(card,box(RZSpaceL,origin+RZSpaceS,inner*.56,26),event[@"date"],RZTypeCaption,RZRegular,MUTED,0);
        amountLabel(card,box(RZSpaceL+inner*.56,origin+RZSpaceS,inner*.44,26),
                    known?[self change:N(event[@"delta"])]:@"首次设置",RZTypeBody,RZSemibold,INK,2);
        NSString *from=known?[self balance:N(event[@"before"]) credit:debt]:@"未设置";
        NSString *to=[self balance:N(event[@"after"]) credit:debt];
        amountLabel(card,box(RZSpaceL,origin+36,inner,32),F(@"%@  →  %@",from,to),RZTypeValue,RZMedium,INK,0);
    }
    y+=H(card);
    if(count<items.count){
        button(scroll,box(RZInset,y,w,RZAction),@"显示更多",ORANGE,RZTypeValue,self,@selector(moreHistory),0);y+=RZAction;
    }
    return y;
}
- (void)moreHistory{limit+=RZHistoryBatch;[self reload];}
- (void)backToCheck{mode.selectedSegmentIndex=0;[self changeMode];}
- (void)draw{
    snapshot=Book;credit=creditType(accountKind(account));
    [self editingChanged];
    double w=width-2*RZInset,y=top+RZSpaceS;
    tile(scroll,RZInset,y+RZSpaceXS,36,badgeName(account));
    label(scroll,box(RZInset+RZAction,y,w-RZAction,RZAction),accountDisplay(account),RZTypeSection,RZBold,INK,0);
    y+=RZAction+RZSpaceM;
    if(mode.selectedSegmentIndex==1)y=[self historyAt:y width:w];
    else if(Hidden&&!reveal){
        UIView *card=block(scroll,box(RZInset,y,w,RZEmptyHeight),PAPER,RZRadiusCard);
        emptyState(card,card.bounds,@"eye.slash",@"金额已隐藏",@"仅在本次对账中显示余额。",@"临时显示并核对",self,@selector(privacy));
        y+=H(card);
    }else{
        double row=RZFormRow,pad=RZSpaceL,split=96;
        UIView *card=block(scroll,box(RZInset,y,w,3*row),PAPER,RZRadiusCard);
        label(card,box(pad,0,split-pad,row),@"账面余额",RZTypeValue,RZMedium,MUTED,0);
        NSString *now=knownAccount(account)?[self balance:actualFunds(account) credit:credit]:@"未设置";
        amountLabel(card,box(split,0,w-split-pad,row),now,RZTypeLead,RZSemibold,INK,2);
        separator(card,pad,row);
        fieldTitle=label(card,box(pad,row,split-pad,row),@"实际余额",RZTypeValue,RZMedium,INK,0);
        fieldY=y+row;input.frame=box(split,row,w-split-pad,row);[card addSubview:input];
        separator(card,pad,2*row);
        label(card,box(pad,2*row,split-pad,row),@"余额差额",RZTypeValue,RZMedium,MUTED,0);
        difference=amountLabel(card,box(split,2*row,w-split-pad,row),@"",RZTypeLead,RZSemibold,ORANGE,2);
        y+=H(card)+RZSpaceS;
        if(credit){sign.frame=box(RZInset,y,w,36);[scroll addSubview:sign];y+=RZAction;}
        hint=label(scroll,box(RZInset+RZSpaceXS,y,w-2*RZSpaceXS,RZAction),@"",RZTypeCaption,RZRegular,MUTED,0);
        hint.numberOfLines=2;y+=RZAction+RZSpaceS;
        confirm=button(scroll,box(RZInset,y,w,50),@"核对并确认",ORANGE,RZTypeLead,self,@selector(verify),0);
        roundView(confirm,RZRadiusItem);y+=H(confirm);
        [self changed];
    }
    end=y+RZSpaceL;[self finish:y];
}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    if(!width)return;
    double keyboard=self.view.keyboardLayoutGuide.layoutFrame.origin.y;
    double inset=keyboard>top&&keyboard<height-bottom?height-keyboard:bottom;
    scroll.contentSize=(CGSize){width,hi(height,end+inset)};
    if(input.firstResponder&&inset>bottom)placeScroll(scroll,lo(fieldY-top,hi(0,end-keyboard)));
    else placeScroll(scroll,scroll.contentOffset.y);
}
@end
static void openBalanceCheck(UIViewController *owner,NSString *key){
    if(!key.length||owner.presentedViewController)return;
    RZReconcileSheet *page=[RZReconcileSheet new];page->account=key;
    showSheet(owner,page);
}
