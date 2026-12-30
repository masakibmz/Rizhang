#pragma once
static NSString *savingsCaption(long amount,long target){
    if(!target||Hidden)return @"已存金额";
    return amount>=target?@"已达成":F(@"%.1f%% · 还差 %@",amount*100./target,money(target-amount));
}
// The saved value is already committed. Only the visible labels and
// progress rail interpolate, and a reload detaches them from the clock.
@interface RZSavingsMotion:NSObject{
 @public __weak UILabel *value,*caption;
    __weak UIView *fill;
    BOOL onAccountCard;
    long initial,final,target;
    double began;
}
- (void)start;
@end
@implementation RZSavingsMotion
- (void)paint:(long)n{
    value.text=onAccountCard?cardDigits(n):money(n);
    if(fill){
        fill.frame=box(0,0,W(fill.superview)*savingsProgress(n,target),7);
        caption.text=savingsCaption(n,target);
        caption.textColor=n>=target?GREEN:MUTED;
    }
}
- (void)tick:(CADisplayLink *)clock{
    if(!value.window){[self paint:final];[clock invalidate];return;}
    double t=clock.targetTimestamp-began;
    if(t>=.48||Hidden||!easeOn()||!saveFeedbackEnabled()){
        [self paint:final];
        [clock invalidate];return;
    }
    [self paint:savingsAmountAt(initial,final,t)];
}
- (void)start{
    if(!saveFeedbackEnabled()||Hidden||!easeOn()||!value.window||initial==final)return;
    [self paint:initial];began=CACurrentMediaTime();
    motionClock(self,@selector(tick:));
}
@end
@protocol RZSavingsResult
- (void)showSavings:(NSString *)key from:(long)before to:(long)after;
@end
// A part is edited locally. Swiping down or closing the sheet leaves even
// an existing allocation intact. Only confirmation can replace that row.
@interface RZSavingsAmount:LedgerScreen{
 @public NSString *account,*goalID,*target;
    BOOL withdrawal,physical,reveal;
    NSMutableDictionary *parts;
    __weak LedgerScreen *owner;
 @private NSString *digits;
    BOOL replace,finished;
    UILabel *amount,*hint;
    UIButton *confirm,*all;
}
@end
@implementation RZSavingsAmount
- (void)viewDidLoad{
    [super viewDidLoad];
    self.title=withdrawal?@"取回金额":@"存入金额";
    replace=parts[account]!=nil;
    digits=replace?decimal(N(parts[account])):@"";
}
- (void)privacy{reveal=!reveal;[self reload];feedback();}
- (NSInteger)maximum{return savingsPartLimit(account,goalID,target,withdrawal,physical,parts);}
- (void)updateInput{
    BOOL mask=Hidden&&!reveal;
    NSInteger n=digits.length?parseAmount(digits):0,cap=[self maximum];
    NSString *problem=savingsPartError(account,n,goalID,target,withdrawal,physical,parts);
    NSString *value=savingsInputText(digits,reveal);
    amount.text=value;amount.accessibilityLabel=mask?@"金额已隐藏":value;
    amount.textColor=!digits.length?MUTED:problem?semantic(RZNegative):INK;
    BOOL clearing=!n&&parts[account]!=nil;
    if(!problem&&!clearing&&!withdrawal&&!knownAccount(account))problem=@"请先在钱包填写账户余额。";
    hint.textColor=problem?semantic(RZNegative):MUTED;
    hint.text=problem?:clearing?@"确认后将清空该账户的填写金额":mask?@"金额已隐藏，点右上角眼睛查看":
        F(@"最多可%@ %@",withdrawal?@"取回":@"存入",moneyWithPrivacy(cap,NO));
    all.enabled=cap>0&&cap<=999999999999LL;
    all.alpha=all.enabled?1:.48;
    BOOL ready=!problem&&(n>0||clearing);
    confirm.enabled=ready;
    confirm.backgroundColor=ready?ORANGE:semantic(RZFunctionKey);
    [confirm setTitleColor:ready?onAccent():MUTED forState:0];
}
- (void)fill{
    NSInteger cap=[self maximum];
    if(cap<=0||cap>999999999999LL||finished)return;
    digits=decimal(cap);replace=YES;[self updateInput];feedback();
}
- (void)confirmPart{
    if(finished||!confirm.enabled||!owner)return;
    NSString *error=nil;
    if(!setSavingsPart(parts,account,digits,goalID,target,withdrawal,physical,&error)){
        [self updateInput];hint.text=error;return;
    }
    finished=YES;feedback();
    LedgerScreen *page=owner;
    [self dismissViewControllerAnimated:easeOn() completion:^{[page reload];}];
}
- (void)key:(UIButton *)b{
    if(finished)return;
    [HapticsManager amountKey:b];
    if(b.tag==7)digits=@"";
    else if(b.tag==3){if(digits.length)digits=prefix(digits,digits.length-1);}
    else digits=appendAmountDigit(replace?@"":digits,b.accessibilityLabel);
    replace=NO;[self updateInput];
}
- (void)draw{
    if(Hidden){
        UIBarButtonItem *eye=navButton(reveal?@"eye":@"eye.slash",self,@selector(privacy));
        eye.accessibilityLabel=reveal?@"隐藏本页金额":@"临时显示本页金额";
        self.navigationItem.rightBarButtonItem=eye;
    }
    double w=width-2*RZInset;
    UIView *card=block(scroll,box(RZInset,top+6,w,136),PAPER,RZRadiusCard);
    tile(card,14,14,30,badgeName(account));
    NSString *title=savingsFillTitle([self maximum],reveal);
    double span=lo(w*.49,hi(72,[title sizeWithAttributes:@{NSFontAttributeName:rzFont(14,RZMedium)}].width+22));
    label(card,box(53,7,w-span-69,44),accountDisplay(account),RZTypeBody,RZSemibold,INK,0);
    all=button(card,box(w-span-10,7,span,44),@"",ORANGE,RZTypeNote,self,@selector(fill),0);
    all.accessibilityLabel=title;
    UIView *pill=block(all,box(0,5,span,34),selectionTint(),17);pill.userInteractionEnabled=NO;
    label(pill,box(7,0,span-14,34),title,RZTypeNote,RZSemibold,ORANGE,1);
    amount=amountLabel(card,box(14,50,w-28,49),@"",RZTypeHero,RZHeavy,INK,1);
    hint=label(card,box(12,99,w-24,26),@"",RZTypeCaption,RZRegular,MUTED,1);
    NSArray *keys=entryAmountKeys();double end=0;
    for(int j=0;j<15;j++){
        RZKeyFrame f=partKeyFrame(w,height-top-bottom,j);
        CGRect frame=box(RZInset+f.x,top+f.y,f.w,f.h);
        NSString *key=j==7?@"清空":j==11?@"确认":keys[j];
        RZKeyStyle style=j==11?RZActionKey:j%4==3?RZToolKey:RZDigitKey;
        UIButton *b=amountKeyButton(scroll,frame,key,style,self,j==11?@selector(confirmPart):@selector(key:),j);
        if(j==11)confirm=b;
        end=hi(end,top+f.y+f.h);
    }
    scroll.delaysContentTouches=NO;[self updateInput];[self finish:end];
}
@end
@interface RZSavingsSheet:LedgerScreen{
 @public NSString *target,*goalID,*sourceAccount;
    BOOL withdrawal;
 @private NSArray *sources;
    NSMutableDictionary *parts;
    BOOL physical,done,reveal;
    UIBarButtonItem *saveButton;
    NSString *date;
}
@property(weak) LedgerScreen<RZSavingsResult> *resultPage;
@end
@implementation RZSavingsSheet
- (void)viewDidLoad{
    [super viewDidLoad];
    if(!withdrawal)prepareCues();
    parts=[NSMutableDictionary new];date=stamp([NSDate date]);
    physical=!sourceAccount&&!goalID&&withdrawal&&!savedIn(target);
    self.title=goalID?(withdrawal?@"取回":@"存入目标"):(withdrawal?@"取回存款":@"存入存款");
    saveButton=[[UIBarButtonItem alloc]initWithTitle:@"记账" style:2 target:self action:@selector(save)];
    saveButton.enabled=NO;
    [self updateNavigation];
}
- (void)updateNavigation{
    if(!Hidden){self.navigationItem.rightBarButtonItem=saveButton;return;}
    UIBarButtonItem *eye=navButton(reveal?@"eye":@"eye.slash",self,@selector(privacy));
    eye.accessibilityLabel=reveal?@"隐藏本页金额":@"临时显示本页金额";
    self.navigationItem.rightBarButtonItems=@[saveButton,eye];
}
- (void)privacy{
    reveal=!reveal;[self updateNavigation];[self reload];feedback();
}
- (NSString *)figure:(NSInteger)value{return moneyWithPrivacy(value,Hidden&&!reveal);}
- (void)fillAll{
    if(!withdrawal||physical||done)return;
    parts=allSavingsParts(sources,goalID,target);
    [self reload];feedback();
}
- (void)draw{
    double w=width-2*RZInset,y=top+RZSpaceM;
    long total=savingsTotal(parts);
    UIButton *summary=tap(scroll,box(RZInset,y,w,106),@"选择存款账户",self,@selector(pickTarget),0);
    surfaceStyle(summary,RZRadiusCard);
    if(sourceAccount)summary.userInteractionEnabled=NO;
    if(goalID){
        glyph(summary,box(12,8,34,36),@"target",22,ORANGE);
        summary.userInteractionEnabled=NO;
    }else tile(summary,14,12,30,badgeName(target));
    label(summary,box(54,6,w-94,42),goalID?savingItem(savingGoals(),goalID)[@"name"]:accountDisplay(target),17,.42,INK,0);
    if(!sourceAccount&&!goalID&&savingsOptions(YES).count>1)glyph(summary,box(w-39,9,25,34),@"chevron.down",14,MUTED);
    label(summary,box(15,49,w*.48-18,19),withdrawal?@"本次取回":@"本次存入",13,.12,MUTED,0);
    amountLabel(summary,box(14,68,w*.52-20,31),[self figure:total],21,.51,ORANGE,0);
    label(summary,box(w*.53,49,w*.47-15,19),@"记账后存款",13,.12,MUTED,2);
    long balance=goalID?goalSaved(goalID):currentFunds(target);
    amountLabel(summary,box(w*.53,68,w*.47-15,31),[self figure:balance+(withdrawal?-total:total)],19,.43,INK,2);
    y+=118;
    if(!goalID&&!sourceAccount){
        UISegmentedControl *mode=segments(@[withdrawal?@"释放留存":@"留在原账户",withdrawal?@"已实际转回":@"已实际转出"],@"存取方式");
        mode.frame=box(RZInset,y,w,36);mode.selectedSegmentIndex=physical;
        [mode addTarget:self action:@selector(method:) forControlEvents:changedEvent];[scroll addSubview:mode];y+=43;
    }
    NSString *help=physical?@"适用于已经实际划转的资金。日账只记账，不会发起银行转账。":withdrawal?@"释放各账户的留存，增加可支配余额，实际余额不变。":@"资金仍在原账户。已存部分从可支配余额中扣除，只在存款里统计一次。";
    UILabel *tip=label(scroll,box(RZInset,y,w,41),help,13,.06,MUTED,0);tip.numberOfLines=2;y+=51;
    NSMutableArray *list=[NSMutableArray new];
    for(NSString *a in (goalID?goalSources(goalID,withdrawal):savingsOptions(NO))){
        if(sourceAccount&&!EQ(sourceAccount,a))continue;
        if(!goalID&&withdrawal&&!physical&&savedPair(a,target)<=0)continue;
        [list addObject:a];
    }
    sources=list;
    BOOL fill=withdrawal&&!physical&&sources.count;
    label(scroll,box(RZInset,y,fill?68:w-132-RZSpaceS,36),fill?@"取回账户":withdrawal?@"取回到哪些账户":@"从哪些账户存入",16,.43,INK,0);
    if(fill){
        UIButton *all=button(scroll,box(RZInset+68,y-4,78,44),@"全部取回",ORANGE,14,self,@selector(fillAll),0);
        all.accessibilityLabel=@"填入所有账户的可取回金额";
    }
    chevronButton(scroll,box(width-RZInset-132,y-4,132,44),prefix(date,10),@"chevron.right",ORANGE,14,self,@selector(changeDate),0);y+=41;
    if(sources.count){
        UIView *card=block(scroll,box(RZInset,y,w,sources.count*67),PAPER,RZRadiusCard);
        for(long i=0;i<sources.count;i++){
            NSString *key=sources[i];
            UIButton *row=tap(card,box(0,i*67,w,67),F(@"%@，填写金额",accountDisplay(key)),self,@selector(editPart:),i);
            if(i)separator(row,59,0);
            tile(row,13,16,35,badgeName(key));
            label(row,box(59,7,w-195,27),accountDisplay(key),16,.31,INK,0);
            NSString *caption=withdrawal&&!physical?F(@"已存 %@",[self figure:goalID?goalPair(goalID,key):savedPair(key,target)]):
                F(@"可支配 %@",knownAccount(key)?[self figure:payableFunds(key)]:@"未填写");
            label(row,box(59,33,w-195,23),caption,13,.05,MUTED,0);
            amountLabel(row,box(w-131,9,102,49),parts[key]?[self figure:N(parts[key])]:@"填写金额",parts[key]?17:14,.28,parts[key]?ORANGE:MUTED,2);
            disclosure(row,box(w-26,0,16,67));
        }
        y+=H(card)+16;
    }else{
        UILabel *emptyLabel=label(scroll,box(RZInset,y,w,75),withdrawal?@"当前没有可取回的留存。已删除的原账户可在设置中恢复。":@"请先新建日常账户并填写余额。",14,.15,MUTED,1);
        emptyLabel.numberOfLines=0;y+=86;
    }
    NSString *cta=parts.count?(goalID?F(@"确认%@ · %lu 个账户",withdrawal?@"取回":@"存入",parts.count):F(@"记录 %lu 笔转账",parts.count)):@"请选择账户并填写金额";
    UIButton *ok=button(scroll,box(RZInset,y,w,52),cta,parts.count?onAccent():MUTED,17,self,@selector(save),0);
    [ok addTarget:[HapticsManager class] action:@selector(prepareSave) forControlEvents:1<<0];
    ok.backgroundColor=parts.count?ORANGE:PAPER;roundView(ok,RZRadiusItem);
    ok.enabled=saveButton.enabled=parts.count>0&&!done;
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
    if(done||b.tag<0||b.tag>=sources.count||self.presentedViewController)return;
    RZSavingsAmount *editor=[RZSavingsAmount new];
    editor->account=sources[b.tag];editor->goalID=goalID;editor->target=target;
    editor->withdrawal=withdrawal;editor->physical=physical;editor->reveal=reveal;
    editor->parts=parts;editor->owner=self;
    presentSheet(self,editor,RZPartSheetHeight);
}
- (void)save{
    if(done||!parts.count)return;
    [HapticsManager prepareSave]; // also covers the navigation item and VoiceOver
    NSString *error=nil,*priorDay=Day;
    NSDictionary *prior=Book;
    if(goalID&&[prefix(date,10) compare:today()]>0){notice(self,@"请选择今天或更早日期",@"未来的存入请使用自动计划。");return;}
    long previous=goalID?goalSaved(goalID):currentFunds(target);
    BOOL saved=goalID?saveToGoal(goalID,parts,withdrawal,date,&error):depositSavings(target,parts,withdrawal,physical,date,&error);
    if(!saved){
        notice(self,@"尚未记账",error);return;
    }
    done=YES;
    savedFeedback(RZStashed,!withdrawal);
    NSDictionary *after=Book;
    long current=goalID?goalSaved(goalID):currentFunds(target);
    LedgerScreen<RZSavingsResult> *page=self.resultPage;
    NSString *key=goalID?:target,*action=withdrawal?@"撤销取回":@"撤销存入";
    BOOL goal=goalID!=nil;
    [self dismissViewControllerAnimated:easeOn() completion:^{
        // A withdrawal opened from an everyday card stays on that card.
        // Its destination may be a goal id, which is never a wallet key.
        if(self->sourceAccount){
            refreshPage();showSaveConfirmation(@"已取回",prior,after,priorDay,nil,action);return;
        }
        if(!page||Book!=after){[page reload];refreshPage();return;}
        if(goal)refreshPage();
        [page showSavings:key from:previous to:current];
        showSaveConfirmation(nil,prior,after,priorDay,goal?page:nil,action);
    }];
}
@end
static void openGoalMovement(LedgerScreen<RZSavingsResult> *owner,NSString *uid,BOOL withdrawal){
    if(!uid.length||owner.presentedViewController)return;
    [saveConfirmation expire];
    RZSavingsSheet *vc=[RZSavingsSheet new];vc->goalID=uid;vc->withdrawal=withdrawal;vc.resultPage=owner;
    showSheet(owner,vc);
}
static void openSavings(LedgerScreen<RZSavingsResult> *owner,NSString *key,BOOL withdrawal){
    if(!key.length||owner.presentedViewController)return;
    [saveConfirmation expire];
    RZSavingsSheet *vc=[RZSavingsSheet new];vc->target=key;vc->withdrawal=withdrawal;vc.resultPage=owner;
    showSheet(owner,vc);
}
