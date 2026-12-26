#pragma once
#import "WalletLayout.h"
#import "SavingsSheet.h"
#import "Goals.h"
// One view per account throughout folding, inspecting and reordering.
@interface RZPass:UIButton {
@public
    RZWalletBody body;
    RZWalletPath path;
    int shownSide;
}
@property(copy) NSString *key;
@property(strong) UIView *art,*full,*mini,*shadow,*peek,*glint,*backFace;
@property(strong) UILabel *valueLabel;
@end
@implementation RZPass
@end
// The plane spans the entire scroll view, with no mask or background.
// Only real cards intercept touches. Buttons below the plane remain live.
@interface RZCardPlane:UIView
@end
@implementation RZCardPlane
- (UIView *)hitTest:(CGPoint)p withEvent:(UIEvent *)event{
    UIView *hit=[super hitTest:p withEvent:event];
    return hit==self?nil:hit;
}
@end

@interface LedgerWallet:LedgerScreen<UIGestureRecognizerDelegate,RZSavingsResult> {
    NSArray *names;
    NSMutableArray *passes;
    UIView *worth,*panel;
    UIButton *fold,*footer;
    NSString *opened,*added,*focused;
    BOOL expanded,settling,hasFooter;
    double firstY,cardH,scrollY;
    RZWalletGrid grid;
    RZCardPlane *pile;
    RZPass *held;
    long destination;
    CGPoint finger,anchor,lastFinger,grip;
    double previousTime,liftTime,sortOrigin,scrollAfter,gripScale;
    double pitch,roll,yaw,pitchRate,rollRate,yawRate;
    BOOL dragBegan;
    UIView *insertion;
    CADisplayLink *edgeClock;
    RZWalletStack stack;
    RZWalletGrip deckGrip;
    RZPass *gripped;
    NSArray *movingCards;
    CGPoint deckFinger,deckSpeed;
    CADisplayLink *deckClock;
    double deckTime,lastMove;
    long front,grabbed;
    BOOL deckMoving,transferred,gripRaised,overTrash,dragFolded,visitedTrash;
    UILabel *trashTitle;
    BOOL horizontal;
    UIView *turnStage,*shadeLayer,*curtain;
    RZPass *turnCard;
    CADisplayLink *turnClock;
    RZStackPose turnSource;
    double turnProgress,turnInitial,turnGoal,turnStart,turnDuration,detailOffset,turnOffset;
    NSArray *turnPeers;
    BOOL turningGrid,turnRaised;
    UIView *trash;
    CGPoint trashCenter;
    double trashWidth;
    RZPass *departing;
    CADisplayLink *removalClock;
    UIImpactFeedbackGenerator *removalImpact;
    CGPoint park;
    double departureTime,departureScale;
}
- (void)stopDeck;
- (void)focusAccount:(long)index velocity:(double)speed;
- (void)cancelHold;
- (void)discardTurn;
- (void)arrange:(BOOL)animate;
- (void)collapse;
@end
@implementation LedgerWallet
- (void)viewDidLoad{[super viewDidLoad];[self installReturnPan];}
- (BOOL)canSwipeBack{return opened&&!held&&!settling&&!turnStage;}
- (void)swipeBack{[self collapse];}
- (BOOL)scrollBelowStatusBar{return YES;}
- (void)contents:(RZPass *)b{
    NSString *a=b.key,*badge=badgeName(a),*name=accountDisplay(a);
    long kind=accountKind(a);
    NSString *title=kindTitle(kind),*value=cardBalance(a),*unit=cardCurrency(a);
    NSString *count=F(@"%ld 笔",N(catalog()[@"names"][a]));
    NSDictionary *bill=creditStatement(a);
    if(text(bill[@"due"]).length&&outstandingCredit(a,bill)>0)count=creditDueCaption(bill,today());
    NSString *mark=kind==3?@"banknote":kind==1?@"building.columns":@"creditcard";
    NSDictionary *spec=accountInfo(a);
    UIImage *cover=photoForCard(spec);
    UIColor *ink=passInk(spec,a,cover),*muted=alpha(ink,.85);
    NSString *caption=everydayAccount(a)?@"可支配余额":fundName(kind);
    double w=W(b),h=H(b),sw=grid.w,sh=grid.h;
    void (^brand)(UIView *,double,double,double)=^(UIView *host,double x,double y,double side){
        if(RZLibrary[@"logos"][badge])tile(host,x,y,side,badge);
        else glyph(host,box(x,y,side,side),mark,side*.70,ink);
    };
    b.shadow=block(b,b.bounds,material(spec,a),22);b.shadow.userInteractionEnabled=NO;
    roundedShadow(b.shadow,22,9,4,.19);
    b.art=passArtwork(b,b.bounds,spec,a,cover);
    UIView *face=block(b.art,b.bounds,CLEAR,0);face.userInteractionEnabled=NO;b.full=face;
    brand(face,20,15,32);
    label(face,box(62,10,w*.44-34,41),name,19,.56,ink,0);
    if(!EQ(name,title))label(face,box(w-117,12,63,36),title,13,.27,muted,2);
    glyph(face,box(w-47,10,31,40),@"wave.3.right",19,ink);
    if(kind==1||kind==2)picture(face,box(w*.059,h*.337,w*.105,w*.079),[UIImage imageNamed:@"chip"],0);
    label(face,box(21,h-83,w-42,20),caption,14,.15,muted,0);
    label(face,box(21,h-49,39,24),unit,15,.5,muted,0);
    b.valueLabel=label(face,box(64,h-63,w-161,46),value,knownAccount(a)?30:22,.55,ink,0);
    b.valueLabel.minimumScaleFactor=.50;
    b.valueLabel.font=[UIFont monospacedDigitSystemFontOfSize:knownAccount(a)?30:22 weight:.55];
    label(face,box(w-93,h-53,73,30),count,13,.25,ink,2);

    // A rear pass has one compact heading at its exposed corner. Keep its
    // chip, counts and main balance out of the overlapping part of the fan.
    b.peek=block(b.art,box(0,6,walletPeekWidth(w),48),CLEAR,0);
    brand(b.peek,7,8,32);
    label(b.peek,box(46,1,W(b.peek)-50,46),name,18,.52,ink,0);
    b.peek.alpha=0;
    b.glint=block(b.art,box(-w,0,w,h),CLEAR,0);
    CAGradientLayer *shine=gradient(b.glint,CLEAR,CLEAR,0);
    shine.colors=@[(__bridge id)CLEAR.CGColor,(__bridge id)alpha(WHITE,.22).CGColor,(__bridge id)CLEAR.CGColor];
    shine.startPoint=(CGPoint){.25,.36};shine.endPoint=(CGPoint){.75,.64};
    b.glint.alpha=0;
    b.accessibilityLabel=F(@"%@，%@",name,cardBalanceWithCode(a));
    UIView *mini=block(b,box((w-sw)*.5,(h-sh)*.5,sw,sh),CLEAR,0);
    mini.userInteractionEnabled=NO;b.mini=mini;
    double icon=sh>=100?26:22,left=sw>=175?14:11;
    brand(mini,left,left,icon);
    label(mini,box(left+icon+7,left,sw-2*left-icon-7,icon),name,sw>=170?16:15,.5,ink,0);
    BOOL known=knownAccount(a);
    label(mini,box(left,sh-left-23,30,22),unit,11.5,.45,muted,0);
    UILabel *compact=label(mini,box(left+33,sh-left-30,sw-2*left-33,32),value,known?(sw>=170?20:17):15,.53,known?ink:muted,0);
    compact.minimumScaleFactor=.52;
    mini.transform=transform(0,w/sw,0,0);
}
- (void)draw{
    if(turnStage&&turnProgress<.5)opened=nil;
    [self discardTurn];
    [removalClock invalidate];removalClock=nil;departing=nil;removalImpact=nil;
    scroll.userInteractionEnabled=YES;
    [self stopDeck];[trash removeFromSuperview];trash=nil;overTrash=NO;
    [edgeClock invalidate];edgeClock=nil;held=nil;settling=NO;insertion=nil;
    [self showHeader:RZWalletTab title:@"钱包"];names=accounts();passes=[NSMutableArray new];
    if(opened&&![names containsObject:opened])opened=nil;
    if(names.count<2)expanded=NO;
    else if(added)expanded=YES;
    double w=width-38;
    RZWalletTotals totals=walletTotals(names);
    cardH=w/1.605;
    double extra=savingsSpace(height,bottom,cardH);
    firstY=top+RZPageTop+128+extra;
    grid=walletGrid(width,firstY);
    stack=walletStack(firstY,cardH,height,bottom,(long)names.count);
    if(![names containsObject:focused?:@""])focused=names.firstObject;
    front=focused?(long)[names indexOfObject:focused]:0;
    long urgent=0;NSString *todayDate=today();
    for(NSString *name in names){
        NSDictionary *bill=creditStatement(name);
        if(text(bill[@"due"]).length&&civilDay(bill[@"due"])-civilDay(todayDate)<=3&&outstandingCredit(name,bill)>0)urgent++;
    }
    worth=block(scroll,box(19,top+RZPageTop,w,128+extra),CLEAR,0);
    double column=w*.5-12;
    block(worth,box(floor(w*.5),12,.5,58),[UIColor separatorColor],0);
    for(int i=0;i<2;i++){
        RZFundGroup group=i?totals.credit:totals.balance;
        double x=i?w*.5+12:1;
        NSString *title=i?@"信用待还":@"可支配余额";
        BOOL hasValue=group.count>group.missing;
        NSString *value=hasValue?money(group.cents):group.count?(i?@"待填写":@"未填写"):@"—";
        NSString *note=group.count?F(@"%ld 个账户",group.count):@"暂无账户";
        if(hasValue&&group.missing)note=F(@"%@ · %ld 个未填写",note,group.missing);
        if(i&&urgent)note=F(@"%ld 个账户 · %ld 笔临期或逾期",group.count,urgent);
        label(worth,box(x,4,column,22),title,14,.14,MUTED,0);
        UILabel *number=label(worth,box(x,25,column,34),value,hasValue?27:19,.52,hasValue?(i&&group.cents<0&&!Hidden?receiptTint(NO):INK):MUTED,0);
        number.minimumScaleFactor=.45;
        label(worth,box(x,58,column,19),note,12,.08,i&&urgent?ORANGE:MUTED,0);
    }
    UIButton *eye=tap(worth,box(0,0,108,42),Hidden?@"显示金额":@"隐藏金额",self,@selector(hide),0);
    glyph(eye,box(76,4,23,22),Hidden?@"eye.slash":@"eye",15,MUTED);
    if(extra){
        double h=hi(44,extra-6);
        UIButton *strip=tap(worth,box(0,79,w,h),@"存钱目标",self,@selector(goals),0);
        strip.backgroundColor=plain();roundView(strip,RZSectionRadius);roundedShadow(strip,RZSectionRadius,8,3,.055);
        glyph(strip,box(11,0,27,h),@"target",20,ORANGE);
        label(strip,box(44,0,40,h),@"存钱",16,.39,INK,0);
        NSString *saved=money(totalInGoals());
        label(strip,box(87,0,w-190,h),saved,18,.48,INK,0);
        NSString *note=savingGoals().count?F(@"%lu 个目标",savingGoals().count):@"新建目标";
        for(NSDictionary *p in savingPlans())if([text(p[@"reason"]) containsString:@"跳过"]){note=@"计划有跳过";break;}
        label(strip,box(w-100,0,71,h),note,14,.21,ORANGE,2);
        glyph(strip,box(w-26,0,16,h),@"chevron.right",13,ORANGE);
        strip.accessibilityLabel=F(@"存钱，已存 %@，%@",saved,note);
    }
    double actionX=pageActionsX(width)-worth.frame.origin.x,actionY=H(worth)-RZSectionHeight+4;
    sectionTitle(worth,RZPageInset-worth.frame.origin.x,actionY,actionX-8,@"我的账户");
    fold=sectionIcon(worth,actionX,actionY,@"square.grid.2x2",@"展开全部账户",self,@selector(toggleDeck),0);
    fold.hidden=names.count<2;
    sectionIcon(worth,actionX+RZActionStep,actionY,@"plus",@"新建账户",self,@selector(newAccount),0);
    panel=block(scroll,box(0,0,width,1),pageTint(),0);panel.hidden=YES;panel.alpha=0;
    pile=[[RZCardPlane alloc]initWithFrame:scroll.bounds];
    [scroll addSubview:pile];pile.clipsToBounds=NO;
    for(long i=0;i<names.count;i++){
       RZPass *b=[[RZPass alloc]initWithFrame:box(19,firstY,w,cardH)];
       b.key=names[i];b.tag=i;[b addTarget:self action:@selector(tapped:) forControlEvents:tapEvent];
       [pile addSubview:b];[passes addObject:b];
       [self contents:b];
       UILongPressGestureRecognizer *lp=[[UILongPressGestureRecognizer alloc]initWithTarget:self action:@selector(reorder:)];
       lp.minimumPressDuration=.32;lp.allowableMovement=10;lp.delegate=self;[b addGestureRecognizer:lp];
    }
    // Keep the active drag on a stable viewport as passes leave the stack.
    UIPanGestureRecognizer *drag=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(slide:)];
    drag.maximumNumberOfTouches=1;drag.delegate=self;[pile addGestureRecognizer:drag];
    [scroll.panGestureRecognizer requireGestureRecognizerToFail:drag];
    footer=button(scroll,box(19,0,w,46),@"收起卡片",ORANGE,15,self,@selector(toggleDeck),0);
    if(!names.count)label(scroll,box(22,firstY+38,width-44,44),@"暂无账户",16,.18,MUTED,1);
    if(opened)[self drawInfo];
    if(added&&[names containsObject:added]){
        long ix=[names indexOfObject:added];
        scrollY=hi(0,walletSlot(grid,ix).y+grid.h*.5+bottom+22-height);
    }
    [self arrange:NO];
    if(added&&[names containsObject:added]){
        RZPass *b=passes[[names indexOfObject:added]];added=nil;
        if(easeOn()){
            CATransform3D destinationTransform=b.transform3D;
            b.transform3D=walletMatrix(cardH,.94*grid.w/w,.15,0,-.02);b.alpha=0;
            [UIView animateWithDuration:.36 delay:0 usingSpringWithDamping:.8 initialSpringVelocity:0 options:6 animations:^{
                b.transform3D=destinationTransform;b.alpha=1;
            } completion:nil];
        }
    }
}
- (void)hide{scrollY=scroll.contentOffset.y;Hidden=!Hidden;Generation++;[self reload];}
- (void)newAccount{
    if(held||settling||opened||self.presentedViewController)return;
    feedback();
    editFunds(self,nil,^(NSString *a){
       NSMutableArray *order=[self->names mutableCopy];[order removeObject:a];[order addObject:a];
       commit(@{@"cardOrder":order});self->added=a;
    });
}
- (void)repay{openRepayment(self,opened);}
- (void)goals{openGoals(self);}
- (void)showSavings:(NSString *)key from:(long)before to:(long)after{
    opened=key;focused=key;[self reload];
    if(!opened||front>=passes.count)return;
    RZSavingsMotion *motion=[RZSavingsMotion new];
    motion->value=((RZPass *)passes[front]).valueLabel;
    motion->onAccountCard=YES;
    motion->initial=before;motion->final=after;[motion start];
}
- (void)savings:(UIButton *)button{
    NSArray *targets=savingsOptions(YES);
    NSString *key=opened&&[targets containsObject:opened]?opened:targets.firstObject;
    openSavings(self,key,button.tag!=0);
}
- (void)updateAccount{if(opened)editFunds(self,opened,nil);}
- (NSArray *)related:(NSUInteger)limit{
    NSMutableArray *rs=[NSMutableArray new];
    if(limit)for(NSDictionary *r in ROWS)if(EQ(r[@"from"],opened)||EQ(r[@"to"],opened)){
        [rs addObject:r];if(rs.count>=limit)break;
    }
    return rs;
}
- (void)showAll{openList(self,[self related:ROWS.count],accountDisplay(opened));}
- (void)drawInfo{
    empty(panel);panel.hidden=NO;
    NSUInteger count=N(catalog()[@"names"][opened]);
    NSArray *rs=[self related:(NSUInteger)lo(15,count)];
    double y=0;
    if(savingsType(accountKind(opened))){
        button(panel,box(129,y,width-246,42),@"存入",ORANGE,16,self,@selector(savings:),0);
    }else if(creditType(accountKind(opened))){
        UIButton *pay=button(panel,box(129,y,width-246,42),@"记还款",ORANGE,16,self,@selector(repay),0);
        pay.backgroundColor=alpha(ORANGE,.10);roundView(pay,20);
    }else label(panel,box(129,y,width-246,42),kindTitle(accountKind(opened)),14,.1,MUTED,1);
    button(panel,box(width-111,y,94,42),@"编辑账户",ORANGE,15,self,@selector(updateAccount),0);y+=50;
    if(creditType(accountKind(opened))){
        NSDictionary *bill=creditStatement(opened);
        long rest=outstandingCredit(opened,bill);
        NSString *due=creditDueCaption(bill,today());
        BOOL near=rest>0&&text(bill[@"due"]).length&&civilDay(bill[@"due"])-civilDay(today())<=3;
        UIButton *info=tap(panel,box(18,y,width-36,84),@"设置账单与还款日",self,@selector(updateAccount),0);
        info.backgroundColor=alpha(near?[UIColor systemRedColor]:ORANGE,.08);roundView(info,18);
        double iw=W(info);
        label(info,box(15,7,84,36),@"本期应还",15,.23,MUTED,0);
        label(info,box(102,7,iw-137,36),bill[@"amount"]?money(-rest):@"待填写",20,.49,rest?receiptTint(NO):INK,2);
        glyph(info,box(iw-30,10,18,30),@"chevron.right",14,MUTED);
        label(info,box(15,43,iw*.49,26),N(bill[@"day"])?F(@"每月 %ld 日出账",N(bill[@"day"])):@"未设置账单日",13,.14,MUTED,0);
        label(info,box(iw*.51,43,iw*.49-15,26),bill[@"amount"]&&!rest?@"本期已还清":due,13,.21,near?[UIColor systemRedColor]:MUTED,2);
        y+=94;
    }
    if(savingsType(accountKind(opened))||savedAt(opened)>0){
        BOOL goal=savingsType(accountKind(opened));
        UIView *allocation=block(panel,box(18,y,width-36,78),alpha(ORANGE,.075),18);
        double col=W(allocation)*.5;
        for(int j=0;j<2;j++){
            double x=14+j*col;
            NSString *title=goal?(j?@"实际转入余额":@"原账户留存"):(j?@"已存金额":@"实际余额");
            long value=goal?(j?payableFunds(opened):savedIn(opened)):(j?savedAt(opened):actualFunds(opened));
            label(allocation,box(x,9,col-23,23),title,13,.15,MUTED,0);
            label(allocation,box(x,33,col-23,31),money(value),18,.43,INK,0);
        }
        y+=86;
        if(goal){
            button(panel,box(18,y,width-36,44),@"取回存款",ORANGE,16,self,@selector(savings:),1);y+=48;
        }
    }
    sectionTitle(panel,RZPageInset,y+4,160,@"最近流水");
    if(rs.count)sectionIcon(panel,width-RZPageInset-RZAction,y+4,@"list.bullet.rectangle",F(@"全部 %lu 笔",count),self,@selector(showAll),0);
    y+=RZSectionHeight;
    if(!rs.count)label(panel,box(21,y+35,width-42,33),@"暂无流水",15,.09,MUTED,1);
    for(long i=0;i<rs.count;i++){
       UIView *v=block(panel,box(6,y,width-12,69),CLEAR,0);[self row:rs[i] inView:v offset:0 split:i>0];y+=69;
    }
    if(!rs.count)y+=103;
    // Setting a frame with the prior 24pt translation in place buries
    // the controls under the card on the next inspection.
    panel.transform=transform(0,1,0,0);
    panel.frame=box(0,top+82+cardH,width,y+6);
    panel.transform=transform(0,1,0,24);
    UIButton *back=button(panel,box(12,0,117,42),@"‹  全部账户",ORANGE,15,self,@selector(collapse),0);
    back.accessibilityLabel=@"返回全部账户";
}
// All three states use the same account button and its original artwork.
// No image loads, text measurement or path construction in the display loop.
- (void)renderPass:(RZPass *)b pose:(RZStackPose)p mini:(double)mini back:(BOOL)back{
    b->body.pose=p;
    if(b.alpha!=p.alpha)b.alpha=p.alpha;
    if(p.alpha<=0)return;
    if(p.side&&b->shownSide!=(int)p.side){
        b->shownSide=(int)p.side;
        b.peek.center=(CGPoint){walletPeekCenter(W(b),b->shownSide),30};
    }
    b.center=(CGPoint){width*.5+p.dx,p.center};
    // At a quarter turn show a hairline of edge instead of a singular plane.
    double a=p.yaw;
    if(fabs(cos(a))<.003)a+=sin(a)>0?.004:-.004;
    b.transform3D=walletMatrix(cardH,p.scale,p.pitch,a,p.roll);
    if(b.backFace&&b.backFace.hidden==back)b.backFace.hidden=!back;
    double full=back?0:walletRange(p.face,.45,.96),small=back?0:mini;
    double peek=back?0:1-walletRange(p.face+small,.04,.44);
    if(b.full.alpha!=full)b.full.alpha=full;
    if(b.mini.alpha!=small)b.mini.alpha=small;
    if(b.peek.alpha!=peek)b.peek.alpha=peek;
    double shine=back?0:lo(1,p.lift+fabs(sin(p.yaw))*.35);
    if(shine>0)b.glint.center=(CGPoint){W(b)*(.48+sin(p.yaw)*.54+p.roll*.55),H(b)*.5};
    if(b.glint.alpha!=shine)b.glint.alpha=shine;
    // Fixed shadow path and blur. Only the displacement and density vary.
    b.shadow.layer.shadowOpacity=.12+.085*full+.085*p.lift;
    b.shadow.layer.shadowOffset=(CGSize){-sin(p.yaw)*5,3+3*full+8*p.lift};
}
- (void)stackPass:(RZPass *)b slot:(long)slot position:(long)index{
    b->body.rate=(RZStackPose){0};
    [self renderPass:b pose:walletPose(stack,slot,index,easeOn()) mini:0 back:NO];
}
- (void)orderStack{
    if(!passes.count)return;
    if(stack.count>2)[pile bringSubviewToFront:passes[walletWrap(front-1,stack.count)]];
    if(stack.count>1)[pile bringSubviewToFront:passes[walletWrap(front+1,stack.count)]];
    [pile bringSubviewToFront:passes[front]];
}
- (void)stopDeck{
    [deckClock invalidate];deckClock=nil;deckMoving=NO;
    gripped=nil;movingCards=nil;
}
- (void)resetDeck:(long)index{
    [self stopDeck];
    if(!passes.count||opened||expanded)return;
    front=walletWrap(index,stack.count);focused=names[front];
    [self orderStack];
    for(RZPass *b in passes)[self stackPass:b slot:b.tag position:front];
}
- (void)dragFanAt:(double)time{
    double dt=hi(0,time-deckTime);deckTime=hi(time,deckTime);
    CGPoint delta={deckFinger.x-deckGrip.origin.x,deckFinger.y-deckGrip.origin.y};
    if(time-lastMove>.065)deckSpeed=(CGPoint){0,0};
    RZStackPose pinned=walletFollow(stack,&gripped->body,deckGrip,deckFinger,deckSpeed,dt);
    if(gripped.tag!=front){
        // Keep the rear card tucked beneath the main pass for small movements,
        // including a reversal that puts it back before the user lets go.
        BOOL raise=pinned.face>.7;
        if(raise!=gripRaised){
            if(raise)[pile bringSubviewToFront:gripped];else [self orderStack];
            gripRaised=raise;
        }
    }
    [self renderPass:gripped pose:pinned mini:0 back:NO];
    for(RZPass *b in movingCards)if(b!=gripped){
        walletNudge(stack,&b->body,b->path.to,deckGrip.start,delta,dt);
        [self renderPass:b pose:b->body.pose mini:0 back:NO];
    }
}
- (void)showLanding:(double)t{
    if(!transferred&&t>=.5){transferred=YES;[self orderStack];}
    for(RZPass *b in movingCards){
        RZStackPose pose=walletSettle(stack,b->path,t);
        [self renderPass:b pose:pose mini:0 back:NO];
        if(t>=1)b->body.rate=(RZStackPose){0};
    }
}
- (void)advanceDeck:(CADisplayLink *)clock{
    if(clock!=deckClock)return;
    if(!scroll.window||expanded||opened||held){[self stopDeck];return;}
    if(deckMoving){[self dragFanAt:clock.targetTimestamp];return;}
    double t=walletElapsed(deckTime,clock.targetTimestamp,walletLandingSeconds);
    [self showLanding:t];
    if(t>=1){
        [self stopDeck];
        if(!Demo&&front!=grabbed){feedback();soundCue(RZCardLanded);}
    }
}
- (void)focusAccount:(long)index velocity:(double)speed{
    if(!passes.count||opened||expanded)return;
    long old=front;
    index=walletWrap(index,stack.count);
    long dir=walletSide(stack,index,old);
    if(dir==2)dir=speed<0?-1:1;
    BOOL direct=gripped&&gripped.tag!=old&&gripped.tag==index;
    if(!easeOn()){
        [self resetDeck:index];
        if(!Demo&&front!=grabbed){feedback();soundCue(RZCardLanded);}
        return;
    }
    // Freeze the actual displacement and velocities at release. Even when
    // re-grabbing mid-flight, the next frame starts at that exact position.
    NSMutableArray *live=[NSMutableArray new];
    for(RZPass *b in passes){
        RZStackPose a=b->body.pose,goal=walletPose(stack,b.tag,index,YES);
        if(!a.alpha&&!goal.alpha)continue;
        int edge=old==index?0:b.tag==old?-(int)dir:b.tag==index?(int)dir:0;
        if(edge&&!a.alpha){
            a=walletPose(stack,walletWrap(old+dir,stack.count),old,YES);
            a.alpha=0;
        }
        b->path=(RZWalletPath){a,goal,b->body.rate,edge,direct&&edge};
        [live addObject:b];
    }
    front=index;focused=names[index];gripped=nil;
    movingCards=live;deckMoving=NO;transferred=direct;
    if(direct)[self orderStack];
    deckTime=CACurrentMediaTime();
    if(!deckClock)deckClock=motionClock(self,@selector(advanceDeck:));
}
- (void)position:(RZPass *)b compact:(BOOL)compact inspecting:(BOOL)on{
    BOOL active=on&&EQ(b.key,opened),small=compact&&!active;
    if(!on&&!compact){[self stackPass:b slot:b.tag position:front];return;}
    RZStackPose p=small?walletMiniPose(grid,b.tag,width):
        (RZStackPose){0,top+RZPageTop+4+cardH*.5,1,0,0,0,1,0,1,0};
    if(on&&!active)p.alpha=0;
    b->body.rate=(RZStackPose){0};
    [self renderPass:b pose:p mini:small?1:0 back:NO];
}
- (void)arrange:(BOOL)animate{
    [self stopDeck];
    BOOL on=opened!=nil,deck=expanded&&names.count>1,folded=!deck&&names.count>1;
    BOOL foldMotion=!on&&panel.hidden&&animate;
    long last=(long)hi(0,(long)names.count-1);
    if(focused&&[names containsObject:focused])front=(long)[names indexOfObject:focused];
    double end=deck?walletSlot(grid,last).y+grid.h*.5:stack.end;
    double oldY=scroll.contentOffset.y;
    hasFooter=deck&&end+bottom+16>height;
    [self finish:on?top+82+cardH+H(panel):end+(hasFooter?54:0)];
    scroll.scrollEnabled=on||!folded;
    placeScroll(scroll,on||folded?0:scrollY);
    double shiftY=scroll.contentOffset.y-oldY;
    footer.frame=box(19,end+5,width-38,46);
    [fold setImage:symbol(deck?@"rectangle.stack":@"square.grid.2x2",18) forState:0];
    fold.accessibilityLabel=deck?@"收起为叠卡":F(@"展开全部 %lu 个账户",names.count);
    if(!on&&!deck)[self orderStack];
    if(on)panel.hidden=NO;
    double time=animate&&easeOn()?(foldMotion?.415:.36):0;
    pile.frame=box(0,0,width,hi(height,scroll.contentSize.height));
    [UIView animateWithDuration:time delay:0 usingSpringWithDamping:.9 initialSpringVelocity:0 options:6 animations:^{
        self->worth.alpha=on?0:1;
        self->footer.alpha=self->hasFooter&&!on?1:0;
        self->panel.alpha=on?1:0;
        self->panel.transform=transform(0,1,0,on?0:24);
    } completion:^(BOOL ok){if(ok&&!self->opened)self->panel.hidden=YES;}];
    for(RZPass *b in passes){
        BOOL active=EQ(b.key,opened);
        if(on&&active)[pile bringSubviewToFront:b];
        b.userInteractionEnabled=!on||active;
        if(animate&&shiftY)b.center=(CGPoint){b.center.x,b.center.y+shiftY};
        double ordinal=lo(8,b.tag),delay=0;
        if(time&&foldMotion)delay=.016*(deck?ordinal:lo(8,last)-ordinal);
        if(!time){[self position:b compact:deck inspecting:on];continue;}
        [UIView animateWithDuration:time delay:delay usingSpringWithDamping:.88 initialSpringVelocity:0 options:6 animations:^{
            [self position:b compact:deck inspecting:on];
        } completion:nil];
    }
}
- (void)toggleDeck{
    if(held||settling||opened||names.count<2)return;
    expanded=!expanded;
    scrollY=expanded?hi(0,walletSlot(grid,front).y+grid.h*.5+bottom+18-height):0;
    [self arrange:YES];feedback();
}
// The selected pass stays in the same plane, under the original recognizer.
// Only the detail panel changes parents, and only at transition boundaries.
- (void)discardTurn{
    [turnClock invalidate];turnClock=nil;
    [turnStage removeFromSuperview];turnStage=curtain=shadeLayer=nil;
    turnCard=nil;turnPeers=nil;worth.transform=transform(0,1,0,0);
}
- (void)renderTurn:(double)progress{
    turnProgress=walletClamp(progress);
    double target=top+RZPageTop+4+cardH*.5-detailOffset;
    RZWalletTurn turn=walletTurnAt(turnSource,target,turnProgress,YES);
    // A rear card starts out *under* the main one. Switch depth at the first
    // edge-on frame instead of exposing its whole face on touch-down.
    BOOL raised=turningGrid||!turnSource.side||turn.raised;
    if(raised!=turnRaised){
        if(raised)[pile bringSubviewToFront:turnCard];
        else{[self orderStack];[pile bringSubviewToFront:turnStage];}
        turnRaised=raised;
    }
    RZStackPose p=turn.pose;p.center+=turnOffset;
    double small=turningGrid?1-walletRange(turnProgress,.34,.46):0;
    [self renderPass:turnCard pose:p mini:small back:turn.back];
    double dim=walletRange(turnProgress,.26,.76);
    shadeLayer.alpha=turn.shade;curtain.alpha=dim;
    worth.transform=transform(0,turn.retreat,0,0);
    for(RZPass *peer in turnPeers){
        RZStackPose origin=peer->path.from;
        double y=origin.center-turnOffset-height*.5;
        peer.center=(CGPoint){width*.5+origin.dx*turn.retreat,turnOffset+height*.5+y*turn.retreat};
        peer.transform3D=walletMatrix(cardH,origin.scale*turn.retreat,origin.pitch,origin.yaw,origin.roll);
    }
    panel.alpha=turn.reveal;
    panel.transform=transform(0,1,0,(1-turn.reveal)*23-detailOffset);
}
- (void)finishTurn:(BOOL)on{
    if(!turnStage)return;
    if(!on)opened=nil;
    [scroll insertSubview:panel belowSubview:pile];
    panel.userInteractionEnabled=YES;
    [self discardTurn];
    [self arrange:NO];
    if(on&&detailOffset>0)placeScroll(scroll,detailOffset);
}
- (void)stepTurn:(CADisplayLink *)link{
    if(link!=turnClock)return;
    double u=walletElapsed(turnStart,link.targetTimestamp,turnDuration);
    if(u>=1||!easeOn()||!scroll.window){[self finishTurn:turnGoal==1];return;}
    [self renderTurn:walletMix(turnInitial,turnGoal,u)];
}
- (void)settleTurn:(BOOL)on{
    turnGoal=on?1:0;
    if(!easeOn()||fabs(turnGoal-turnProgress)<.001){[self finishTurn:on];return;}
    turnInitial=turnProgress;turnStart=CACurrentMediaTime();
    turnDuration=hi(.105,fabs(turnGoal-turnInitial)*(on?walletOpenSeconds:walletCloseSeconds));
    if(!turnClock)turnClock=motionClock(self,@selector(stepTurn:));
}
- (void)prepareTurn:(RZPass *)card opening:(BOOL)opening{
    [self stopDeck];
    if(opening){
        scrollY=scroll.contentOffset.y;detailOffset=0;
        opened=card.key;[self drawInfo];
    }else{
        // Reconstruct the source behind the still-opaque detail, including
        // the former scroll position of a long two-column account grid.
        detailOffset=scroll.contentOffset.y;
        opened=nil;[self arrange:NO];
        if(!expanded&&!card->body.pose.alpha)[self resetDeck:card.tag];
        opened=card.key;
    }
    scroll.scrollEnabled=NO;
    turnOffset=scroll.contentOffset.y;turningGrid=expanded&&passes.count>1;
    turnSource=card->body.pose;turnSource.center-=turnOffset;
    turnCard=card;
    if(!card.backFace){
        UIView *reverse=block(card,card.bounds,material(accountInfo(card.key),card.key),22);
        card.backFace=reverse;reverse.userInteractionEnabled=NO;reverse.clipsToBounds=YES;
        gradient(reverse,alpha([UIColor blackColor],.12),alpha([UIColor blackColor],.58),22);
        block(reverse,box(0,cardH*.12,W(card),cardH*.22),rgb(0x161820),0);
        block(reverse,box(W(card)*.10,cardH*.43,W(card)*.8,cardH*.16),alpha(WHITE,.82),3);
        reverse.hidden=YES;
    }
    NSMutableArray *peers=[NSMutableArray new];
    for(RZPass *b in passes){
        if(b==card||b.alpha<.01||fabs(b.center.y-turnOffset-height*.5)>(height+cardH)*.5)continue;
        b->path.from=b->body.pose;[peers addObject:b];
    }
    turnPeers=peers;
    turnStage=block(pile,box(0,turnOffset,width,height),CLEAR,0);
    shadeLayer=block(turnStage,turnStage.bounds,[UIColor blackColor],0);
    curtain=block(turnStage,turnStage.bounds,pageTint(),0);
    [turnStage addSubview:panel];panel.hidden=NO;panel.userInteractionEnabled=NO;
    turnRaised=NO;
    [self renderTurn:opening?0:1];
}
- (void)tapped:(RZPass *)b{
    if(held||settling||![passes containsObject:b])return;
    if(turnStage){[self settleTurn:turnGoal==0];return;}
    if(opened){[self collapse];return;}
    feedback();
    [self prepareTurn:b opening:YES];[self settleTurn:YES];
}
- (void)collapse{
    if(!opened)return;
    if(!turnStage){
        NSUInteger i=[names indexOfObject:opened];
        if(i>=passes.count){opened=nil;[self reload];return;}
        [self prepareTurn:passes[i] opening:NO];
    }
    [self settleTurn:NO];feedback();
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)touch{
    if(held||settling)return NO;
    if([g isKindOfClass:[UIPanGestureRecognizer class]]&&!expanded&&!opened&&passes.count>1){
        UIView *v=touch.view;
        while(v&&v!=pile&&![v isKindOfClass:[RZPass class]])v=v.superview;
        if(![v isKindOfClass:[RZPass class]])return NO;
        [self stopDeck];gripped=(RZPass *)v;grabbed=front;
        gripped->body.rate=(RZStackPose){0};
        CGPoint down=[touch locationInView:pile],local=[touch locationInView:gripped];
        deckGrip=(RZWalletGrip){down,{local.x-W(gripped)*.5,local.y-H(gripped)*.5},gripped->body.pose};
        deckFinger=down;deckSpeed=(CGPoint){0,0};
    }
    return YES;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    if(held||settling)return NO;
    if([g isKindOfClass:[UILongPressGestureRecognizer class]])return !opened&&!deckMoving;
    CGPoint v=[(UIPanGestureRecognizer *)g velocityInView:self.view];
    horizontal=fabs(v.x)>fabs(v.y);
    if(!expanded&&!opened&&passes.count>1)return gripped!=nil;
    if(turnStage)return YES;
    if(!opened||scroll.contentOffset.y>.5)return NO;
    return v.y>fabs(v.x);
}
- (void)slide:(UIPanGestureRecognizer *)g{
    if(held||settling)return;
    CGPoint velocity=[g velocityInView:self.view];
    if(!opened&&!expanded&&passes.count>1){
        if(!gripped)return;
        if(g.state==1){
            deckMoving=YES;deckTime=CACurrentMediaTime();
            NSMutableArray *live=[NSMutableArray new];
            for(RZPass *v in passes){
                v->path.to=walletPose(stack,v.tag,front,YES);
                if(!v->path.to.alpha&&v!=gripped){
                    if(v.alpha>0)[self stackPass:v slot:v.tag position:front];
                    continue;
                }
                v->body.rate=(RZStackPose){0};
                [live addObject:v];
            }
            movingCards=live;
            gripRaised=gripped.tag==front;
            if(gripRaised)[pile bringSubviewToFront:gripped];
            if(easeOn())deckClock=motionClock(self,@selector(advanceDeck:));
        }
        if(!deckMoving)return;
        deckFinger=[g locationInView:pile];deckSpeed=velocity;lastMove=CACurrentMediaTime();
        if(g.state<=2){
            // Consume coalesced pointer updates only once per refresh, with
            // immediate response on the first accepted touch.
            if(g.state==1&&deckClock)[self dragFanAt:lastMove];
            return;
        }
        if(deckClock)[self dragFanAt:lastMove];
        double delta=horizontal?deckFinger.x-deckGrip.origin.x:deckFinger.y-deckGrip.origin.y;
        double speed=horizontal?velocity.x:velocity.y;
        long dest=g.state==3?walletLanding(stack,front,gripped.tag,delta,speed):front;
        [self focusAccount:dest velocity:g.state==3?-speed:0];return;
    }
    if(!opened)return;
    if(g.state==1){
        if(!turnStage){
            NSUInteger idx=[names indexOfObject:opened];
            if(idx>=passes.count)return;
            [self prepareTurn:passes[idx] opening:NO];
        }
        [turnClock invalidate];turnClock=nil;turnInitial=turnProgress;
    }
    if(!turnStage)return;
    CGPoint translation=[g translationInView:self.view];
    double delta=horizontal?fabs(translation.x):translation.y;
    double speed=horizontal?(translation.x<0?-velocity.x:velocity.x):velocity.y;
    double progress=walletTurnDrag(turnInitial,delta,lo(310,width*.70));
    if(g.state<=2){
        if(easeOn())[self renderTurn:progress];
        return;
    }
    BOOL close=g.state==3&&walletTurnClose(progress,speed);
    if(close)feedback();[self settleTurn:!close];
}
- (void)placeHeld{
    if(!held)return;
    double lift=walletEase((CACurrentMediaTime()-liftTime)/.17);
    double scale=(dragFolded?stack.span:grid.w)/(width-38);
    if(easeOn())scale=gripScale+(scale*(dragFolded?1.018:1.045)-gripScale)*lift;
    CATransform3D pose=walletMatrix(cardH,scale,pitch,yaw,roll);
    CGPoint offset=walletProject(pose,anchor);
    held.transform3D=pose;
    held.center=(CGPoint){finger.x-offset.x,scroll.contentOffset.y+finger.y-offset.y};
}
- (void)previewOrder{
    long focus=destination;
    if(dragFolded){
        RZStackPose pose=walletPose(stack,destination,focus,easeOn());
        insertion.center=(CGPoint){width*.5+pose.dx,pose.center+stack.span/3.21+8};
        insertion.alpha=dragBegan&&!overTrash&&!visitedTrash?1:0;
        for(long i=0;i<passes.count;i++){
            RZPass *other=passes[i];
            if(other!=held)[pile bringSubviewToFront:other];
        }
        for(long i=passes.count-1;i>=0;i--){
            RZPass *other=passes[i];
            if(other!=held&&walletNeighbor(i,held.tag,destination)>=focus)[pile bringSubviewToFront:other];
        }
        [pile bringSubviewToFront:held];
    }
    [UIView animateWithDuration:easeOn()?.26:0 delay:0 usingSpringWithDamping:.88 initialSpringVelocity:0 options:6 animations:^{
        for(RZPass *other in self->passes)if(other!=self->held){
            long slot=walletNeighbor(other.tag,self->held.tag,self->destination);
            if(self->dragFolded)[self stackPass:other slot:slot position:focus];
            else other.center=walletSlot(self->grid,slot);
        }
    } completion:nil];
}
- (void)moveHeld{
    if(!held)return;
    [self placeHeld];
    if(!dragBegan&&fabs(finger.y-grip.y)+fabs(finger.x-grip.x)<6)return;
    BOOL began=!dragBegan;dragBegan=YES;
    BOOL hover=walletInDrop(finger,trashCenter,trashWidth);
    if(hover!=overTrash){
        overTrash=hover;trashTitle.text=hover?@"松开后确认删除":@"拖到这里删除账户";
        if(hover){visitedTrash=YES;insertion.alpha=0;impact();}
        [UIView animateWithDuration:easeOn()?.17:0 delay:0 usingSpringWithDamping:.84 initialSpringVelocity:0 options:6 animations:^{
            self->trash.transform=transform(0,hover?1.07:1,0,0);
            self->trash.backgroundColor=rgb(hover?0xC62F40:0x39272F);
        } completion:nil];
    }
    if(hover||visitedTrash||passes.count<2)return;
    long index;
    if(dragFolded){
        double row=held.tag+sortOrigin+(finger.x-grip.x)/stack.band;
        index=walletSortIndex(stack,row,destination);
    }else index=walletDestination(grid,passes.count,destination,held.center);
    if(index==destination){
        if(began&&dragFolded)[self previewOrder];
        return;
    }
    scrollAfter=CACurrentMediaTime()+.4;
    destination=index;feedback();[self previewOrder];
}
- (void)edgeScroll:(CADisplayLink *)clock{
    if(!held||!self.view.window){[self releaseCard:NO];return;}
    double dt=hi(.001,clock.targetTimestamp-previousTime);previousTime=clock.targetTimestamp;
    double vx=(finger.x-lastFinger.x)/dt,vy=(finger.y-lastFinger.y)/dt;
    lastFinger=finger;
    if(easeOn()){
        walletAngle(&pitch,&pitchRate,hi(-.20,lo(.20,.00016*vy-.12*anchor.y/cardH)),dt);
        walletAngle(&yaw,&yawRate,hi(-.13,lo(.13,-.0001*vx+.11*anchor.x/width)),dt);
        walletAngle(&roll,&rollRate,hi(-.075,lo(.075,.000065*vx-.00005*vy*anchor.x/width)),dt);
    }else pitch=yaw=roll=0;
    [self placeHeld];
    if(overTrash||visitedTrash||!dragBegan)return;
    if(dragFolded){
        if(previousTime<scrollAfter)return;
        int direction=finger.x<36?-1:finger.x>width-36?1:0;
        if((direction<0&&destination>0)||(direction>0&&destination<stack.count-1)){
            sortOrigin+=direction;
            [self moveHeld];scrollAfter=previousTime+.32;
        }
    }else if(scrollLimit(scroll)>0){
        double speed=hi(0,finger.y-(height-bottom-50))-hi(0,top+RZPageTop+50-finger.y);
        if(speed){
            placeScroll(scroll,scroll.contentOffset.y+lo(.10,dt)*lo(680,hi(-680,speed*8)));
            [self moveHeld];
        }
    }
}
- (void)liftCard:(RZPass *)b at:(CGPoint)point{
    if(held||settling||opened||self.presentedViewController)return;
    [self stopDeck];dragFolded=!expanded||names.count<2;
    held=b;destination=b.tag;finger=grip=lastFinger=point;
    CGPoint local=[scroll convertPoint:(CGPoint){point.x,point.y+scroll.contentOffset.y} toView:b];
    anchor=(CGPoint){local.x-W(b)*.5,local.y-H(b)*.5};
    liftTime=previousTime=CACurrentMediaTime();scrollAfter=liftTime+.55;
    pitchRate=rollRate=yawRate=roll=yaw=0;
    dragBegan=NO;sortOrigin=0;
    if(dragFolded){
        RZStackPose pose=b->body.pose;
        pitch=pose.pitch;yaw=pose.yaw;roll=pose.roll;gripScale=pose.scale;
        insertion=block(scroll,box(0,0,38,4),ORANGE,2);insertion.userInteractionEnabled=NO;insertion.alpha=0;
    }else{pitch=0;gripScale=grid.w/(width-38);}
    trashWidth=lo(232,width-60);overTrash=visitedTrash=NO;
    trashCenter=(CGPoint){width*.5,dragFolded||point.y>height*.46?RZPageTop+38:height-hi(82,bottom)-43};
    trash=block(self.view,box((width-trashWidth)*.5,scroll.frame.origin.y+trashCenter.y-27,trashWidth,54),rgb(0x39272F),27);
    trash.userInteractionEnabled=NO;roundedShadow(trash,27,12,4,.24);
    glyph(trash,box(19,0,28,54),@"trash.fill",19,rgb(0xff949b));
    trashTitle=label(trash,box(50,0,trashWidth-65,54),@"拖到这里删除账户",16,.42,WHITE,1);
    appear(trash,trashCenter.y>height*.5?14:-14);
    // Raise the original view. No snapshot, second card or ghost label.
    [pile bringSubviewToFront:b];impact();
    [UIView animateWithDuration:easeOn()?.19:0 animations:^{
        b.alpha=1;b.full.alpha=self->dragFolded?1:0;b.peek.alpha=0;b.glint.alpha=.38;
        b.shadow.layer.shadowOpacity=.34;
        b.shadow.layer.shadowOffset=(CGSize){0,13};
    }];
    [self placeHeld];
    edgeClock=motionClock(self,@selector(edgeScroll:));
}
- (void)finishRemoval{
    [removalClock invalidate];removalClock=nil;
    if(!departing)return;
    [departing removeFromSuperview];departing=nil;
    if(!Demo&&self.view.window)[removalImpact impactOccurred];
    removalImpact=nil;
    UIView *zone=trash;trash=nil;trashTitle=nil;
    NSArray *current=passes;
    [UIView animateWithDuration:easeOn()?.14:0 animations:^{
        zone.alpha=0;zone.transform=transform(0,.92,0,0);
    } completion:^(BOOL ok){
        [zone removeFromSuperview];
        if(current==self->passes)[self reload];
    }];
}
- (void)animateRemoval:(CADisplayLink *)clock{
    if(removalClock!=clock)return;
    if(!self.view.window||!easeOn()){[self finishRemoval];return;}
    RZWalletExit pose=walletExitAt(clock.targetTimestamp-departureTime,trashCenter.y<height*.5);
    double targetY=scroll.contentOffset.y+trashCenter.y;
    departing.center=(CGPoint){park.x,park.y+pose.progress*(targetY-park.y)};
    departing.transform3D=walletMatrix(cardH,departureScale*pose.scale,pose.pitch,0,0);
    departing.alpha=pose.alpha;
    if(pose.progress>=1)[self finishRemoval];
}
- (void)removePass:(RZPass *)card{
    // The alert owns the only path into this method. Do not operate on a
    // stale card after the wallet has been rebuilt in the background.
    if(![passes containsObject:card])return;
    if(!setAccountRemoved(card.key,YES)){
        [self reload];notice(self,@"未能删除",ReadError?:@"账户已变动，请重试。");return;
    }
    soundCue(RZRemoved);
    scroll.userInteractionEnabled=NO;scrollY=scroll.contentOffset.y;
    departing=card;
    removalImpact=[[UIImpactFeedbackGenerator alloc]initWithStyle:1];
    if(!Demo)[removalImpact prepare];
    NSArray *left=accounts();
    if(![left containsObject:focused?:@""])focused=left.count?left[(long)lo(front,left.count-1)]:nil;
    if(left.count<2)expanded=NO;
    if(!easeOn()||!self.view.window){[self finishRemoval];return;}
    NSMutableArray *order=[NSMutableArray new];
    for(NSString *key in left){
        for(RZPass *b in passes)if(EQ(b.key,key)){
            b.tag=order.count;[order addObject:b];break;
        }
    }
    if(order.count!=left.count){[self finishRemoval];return;}
    passes=order;names=left;
    front=focused?(long)[names indexOfObject:focused]:0;
    stack=walletStack(firstY,cardH,height,bottom,names.count);
    if(!expanded)[self orderStack];
    [pile bringSubviewToFront:card];
    departureTime=CACurrentMediaTime()+.08;
    removalClock=motionClock(self,@selector(animateRemoval:));
    // Close the gap with the existing neighbours, keeping the departing
    // card above them until the final impact.
    for(RZPass *v in order){
        double delay=.13+.024*lo(4,fabs((double)v.tag-card.tag));
        [UIView animateWithDuration:.29 delay:delay usingSpringWithDamping:.91 initialSpringVelocity:0 options:6 animations:^{
            [self position:v compact:self->expanded inspecting:NO];
        } completion:nil];
    }
}
- (void)confirmRemoval:(RZPass *)card{
    NSString *key=card.key;
    if(![accounts() containsObject:key]||self.presentedViewController||!self.view.window){[self reload];return;}
    // Keep the actual pass in sight while the user decides. The same
    // view either returns to its slot or turns into the deletion target.
    settling=YES;scrollY=scroll.contentOffset.y;
    overTrash=NO;trashTitle.text=@"确认移出钱包";
    departureScale=(dragFolded?stack.span:grid.w)/(width-38);
    int side=trashCenter.y<height*.5?1:-1;
    park=(CGPoint){width*.5,scrollY+trashCenter.y+side*(45+cardH*departureScale*.5)};
    [UIView animateWithDuration:easeOn()?.21:0 delay:0 usingSpringWithDamping:.94 initialSpringVelocity:0 options:6 animations:^{
        card.center=self->park;
        card.transform3D=walletMatrix(self->cardH,self->departureScale,easeOn()?side*.09:0,0,0);
        self->trash.transform=transform(0,1,0,0);
    } completion:nil];
    NSString *body=F(@"%@ %@ · %ld 笔历史流水\n删除后不再计入钱包汇总，历史账单会保留。可在设置中恢复。",savedAt(key)>0?@"可支配":fundName(accountKind(key)),cardBalanceWithCode(key),N(catalog()[@"names"][key]));
    if(savedAt(key)>0||savedIn(key)>0)body=F(@"%@\n关联留存不会自动释放，请先取回或恢复后调整。",body);
    UIAlertController *confirm=[UIAlertController alertControllerWithTitle:F(@"删除「%@」？",accountDisplay(key)) message:body preferredStyle:1];
    [confirm addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:^(UIAlertAction *a){
        if(![self->passes containsObject:card])return;
        self->held=card;[self releaseCard:NO];
    }]];
    [confirm addAction:[UIAlertAction actionWithTitle:@"删除账户" style:2 handler:^(UIAlertAction *a){
        [self removePass:card];
    }]];
    [self presentViewController:confirm animated:YES completion:nil];
}
- (void)cancelHold{
    [trash removeFromSuperview];trash=nil;trashTitle=nil;
    [self releaseCard:NO];
}
- (void)releaseCard:(BOOL)save{
    [edgeClock invalidate];edgeClock=nil;
    if(!held)return;
    [insertion removeFromSuperview];insertion=nil;
    BOOL folded=dragFolded;
    double y=finger.y+scroll.contentOffset.y;
    BOOL inList=folded?(y>=stack.top-50&&y<=height-bottom+15):
        (y>=firstY-12&&y<=walletSlot(grid,passes.count-1).y+grid.h*.5+12);
    int action=walletDropAction(save&&dragBegan,overTrash,visitedTrash,inList);
    RZPass *b=held;held=nil;
    if(action==RZWalletAskDelete){[self confirmRemoval:b];return;}
    UIView *zone=trash;trash=nil;trashTitle=nil;overTrash=NO;
    [UIView animateWithDuration:easeOn()?.15:0 animations:^{zone.alpha=0;} completion:^(BOOL ok){[zone removeFromSuperview];}];
    save=action==RZWalletSort;
    long from=b.tag,to=save?destination:from;
    NSArray *prior=passes;
    if(from!=to){
        passes=[passes mutableCopy];[passes removeObjectAtIndex:from];[passes insertObject:b atIndex:to];
        for(long i=0;i<passes.count;i++)((RZPass *)passes[i]).tag=i;
    }
    settling=YES;scrollY=scroll.contentOffset.y;
    if(folded){
        if(from!=to){front=to;focused=b.key;}
        [self orderStack];
    }
    NSArray *ordered=passes;
    [UIView animateWithDuration:easeOn()?.34:0 delay:0 usingSpringWithDamping:.87 initialSpringVelocity:0 options:6 animations:^{
       for(RZPass *v in ordered)[self position:v compact:!folded inspecting:NO];
    } completion:^(BOOL ok){
       // Geometry has settled before the ledger is serialized. No z-order
       // change, snapshot replacement or view rebuild on the landing frame.
       if(self->passes!=ordered)return;
       if(from!=to){
           NSMutableArray *order=[NSMutableArray new];for(RZPass *v in ordered)[order addObject:v.key];
           if(commit(@{@"cardOrder":order})){
               soundCue(RZCardLanded);
               if(self->passes==ordered){
                   self->names=order;self->generation=Generation;
               }
           }else if(self->passes==ordered){
               self->passes=[prior mutableCopy];
               for(long i=0;i<prior.count;i++)((RZPass *)prior[i]).tag=i;
               [self arrange:YES];notice(self,@"排序未保存",ReadError);
           }
       }
       if(self->passes==ordered||[self->passes containsObject:b])self->settling=NO;
    }];
    if(save&&from!=to)feedback();
}
- (void)reorder:(UILongPressGestureRecognizer *)g{
    if(opened)return;
    CGPoint point=[g locationInView:self.view];point.y-=scroll.frame.origin.y;
    if(g.state==1){[self liftCard:(RZPass *)g.view at:point];return;}
    if(!held||held!=g.view)return;
    if(g.state==2||g.state==3){finger=point;[self moveHeld];if(g.state==2)return;}
    [self releaseCard:g.state==3];
}
- (void)viewDidDisappear:(BOOL)animated{
    [super viewDidDisappear:animated];[self stopDeck];
    if(turnStage)[self finishTurn:turnProgress>=.5];
    if(departing){[self finishRemoval];return;}
    if(!settling)[self cancelHold];
    if(!expanded&&!opened&&!settling)[self resetDeck:front];
}
@end
