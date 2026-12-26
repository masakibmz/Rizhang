#pragma once
#import "WalletLayout.h"
#import "SavingsSheet.h"
#import "Goals.h"
// One view per account throughout folding, inspecting and reordering.
@interface RZPass:UIButton
@property(copy) NSString *key;
@property(strong) UIView *art,*full,*mini,*shadow,*upright,*printing,*leftMark,*rightMark;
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
    UILabel *foldLabel;
    UIImageView *chevron;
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
    RZWalletPull pull;
    RZDeckMotion deckMotion;
    CADisplayLink *deckClock;
    double deckPosition,deckStart,touchY,deckTime;
    long front,grabbed;
    BOOL deckMoving,interrupted,overTrash,dragFolded,visitedTrash;
    UILabel *pageIndex,*trashTitle;
    UIScrollView *rail;
    NSMutableArray *railItems;
    double railStep,touchX;
    BOOL horizontal;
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
@end
@implementation LedgerWallet
- (void)viewDidLoad{[super viewDidLoad];[self installReturnPan];}
- (BOOL)canSwipeBack{return opened&&!held&&!settling;}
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
    brand(face,20,15,31);
    label(face,box(61,10,w-195,39),name,18,.6,ink,0);
    if(!EQ(name,title))label(face,box(w-126,12,56,35),title,12,.17,muted,2);
    label(face,box(w-64,10,44,39),unit,15,.52,ink,2);
    if(kind==1||kind==2)picture(face,box(w*.064,h*.34,w*.10,w*.077),[UIImage imageNamed:@"chip"],0);
    label(face,box(22,h-81,w-44,19),caption,13,.1,muted,0);
    b.valueLabel=label(face,box(21,h-62,w-129,43),value,28,.55,ink,0);
    b.valueLabel.font=[UIFont monospacedDigitSystemFontOfSize:28 weight:.55];
    label(face,box(w-108,h-50,85,30),count,14,.22,ink,2);

    // Grid labels are sized in screen points, separately from the foil.
    UIView *mini=block(b,box((w-sw)*.5,(h-sh)*.5,sw,sh),CLEAR,0);
    mini.userInteractionEnabled=NO;b.mini=mini;
    double icon=sh>=100?26:22,left=sw>=175?14:11;
    brand(mini,left,left,icon);
    label(mini,box(left+icon+7,left,sw-2*left-icon-42,icon),name,sw>=170?16:15,.5,ink,0);
    label(mini,box(sw-left-33,left,33,icon),unit,sw>=170?12.5:11,.42,muted,2);
    BOOL known=knownAccount(a);
    label(mini,box(left,sh-left-30,sw-2*left,32),value,known?(sw>=170?21:18):15,.53,known?ink:muted,0);
    mini.transform=transform(0,w/sw,0,0);

    // Portrait printing on the same rigid card. The outer view rotates
    // back to landscape when inspected. Its frame is never stretched.
    UIView *upright=passArtwork(b,box((w-h)*.5,(h-w)*.5,h,w),spec,a,cover);
    upright.transform=transform(90,1,0,0);b.upright=upright;
    UIView *print=block(upright,upright.bounds,CLEAR,0);b.printing=print;
    double inset=20;
    brand(print,inset,20,37);
    label(print,box(h-87,19,67,38),unit,16,.55,ink,2);
    label(print,box(inset,67,h-2*inset,32),name,22,.55,ink,0);
    if(!EQ(name,title))label(print,box(inset,99,h-2*inset,20),title,14,.18,muted,0);
    if(kind==1||kind==2){
        picture(print,box(inset,w*.42,43,32),[UIImage imageNamed:@"chip"],0);
        glyph(print,box(inset+48,w*.42,27,32),@"wave.3.right",18,muted);
    }
    label(print,box(inset,w-106,h-2*inset,22),caption,14,.15,muted,0);
    UILabel *number=label(print,box(inset-1,w-83,h-2*inset+2,43),value,known?30:23,.55,ink,0);
    number.minimumScaleFactor=.5;
    label(print,box(inset,w-40,h-2*inset,22),count,13,.24,muted,0);
    b.leftMark=block(upright,box(10,17,32,32),CLEAR,0);
    b.rightMark=block(upright,box(h-42,17,32,32),CLEAR,0);
    brand(b.leftMark,0,0,32);brand(b.rightMark,0,0,32);
}
- (void)draw{
    [removalClock invalidate];removalClock=nil;departing=nil;removalImpact=nil;
    scroll.userInteractionEnabled=YES;
    [self stopDeck];[trash removeFromSuperview];trash=nil;overTrash=NO;interrupted=NO;
    [edgeClock invalidate];edgeClock=nil;held=nil;settling=NO;insertion=nil;
    self.view.backgroundColor=plain();
    pageHeading(self,@"钱包");names=accounts();passes=[NSMutableArray new];
    if(opened&&![names containsObject:opened])opened=nil;
    if(added)expanded=YES;
    double w=width-38;
    RZWalletTotals totals=walletTotals(names);
    cardH=w/1.605;
    double extra=savingsSpace(height,bottom,cardH);
    firstY=top+188+extra;
    grid=walletGrid(width,firstY);
    stack=walletStack(firstY,cardH,height,bottom,(long)names.count);
    if(![names containsObject:focused?:@""])focused=names.firstObject;
    front=focused?(long)[names indexOfObject:focused]:0;deckPosition=front;
    long urgent=0;NSString *todayDate=today();
    for(NSString *name in names){
        NSDictionary *bill=creditStatement(name);
        if(text(bill[@"due"]).length&&civilDay(bill[@"due"])-civilDay(todayDate)<=3&&outstandingCredit(name,bill)>0)urgent++;
    }
    worth=block(scroll,box(19,top+60,w,128+extra),CLEAR,0);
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
        strip.backgroundColor=alpha(ORANGE,dark?.15:.075);roundView(strip,16);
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
    UIButton *add=button(worth,box(w-108,83+extra,108,38),@"＋ 新建账户",ORANGE,15,self,@selector(newAccount),0);
    add.backgroundColor=alpha(ORANGE,.09);roundView(add,19);
    fold=tap(scroll,box(19,firstY-47,w-118,42),@"",self,@selector(toggleDeck),0);
    double actionX=76;
    label(fold,box(2,0,72,42),@"我的账户",17,.43,INK,0);
    foldLabel=label(fold,box(actionX,0,40,42),@"",14,.28,ORANGE,2);
    chevron=glyph(fold,box(actionX+41,11,20,20),@"chevron.down",12,ORANGE);
    pageIndex=label(fold,box(143,0,hi(1,W(fold)-145),42),@"",13,.14,MUTED,0);
    fold.userInteractionEnabled=names.count>1;chevron.hidden=names.count<2;
    panel=block(scroll,box(0,0,width,1),plain(),0);panel.hidden=YES;panel.alpha=0;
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
    [self makeRail];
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
- (NSArray *)related{
    NSMutableArray *rs=[NSMutableArray new];for(NSDictionary *r in ROWS)if(EQ(r[@"from"],opened)||EQ(r[@"to"],opened))[rs addObject:r];
    return rs;
}
- (void)showAll{openList(self,[self related],accountDisplay(opened));}
- (void)drawInfo{
    empty(panel);panel.hidden=NO;NSArray *rs=[self related];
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
    label(panel,box(21,y,160,37),@"最近流水",19,.47,INK,0);
    if(rs.count)button(panel,box(width-143,y,127,38),F(@"全部 %lu 笔  ›",rs.count),MUTED,14,self,@selector(showAll),0);
    y+=42;
    if(!rs.count)label(panel,box(21,y+35,width-42,33),@"暂无流水",15,.09,MUTED,1);
    for(long i=0;i<rs.count&&i<15;i++){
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
- (void)makeRail{
    [rail removeFromSuperview];rail=nil;railItems=nil;
    if(!stack.rail)return;
    rail=[[RZButtonScroll alloc]initWithFrame:box(16,stack.end-stack.rail,width-32,stack.rail)];
    boundScroll(rail);railItems=[NSMutableArray new];
    double n=lo(names.count,hi(4,floor((width-32)/64)));
    railStep=lo(79,(width-32)/n);
    double pad=hi(0,(W(rail)-names.count*railStep)*.5);
    rail.contentSize=(CGSize){hi(W(rail),names.count*railStep),stack.rail};
    for(long i=0;i<names.count;i++){
        NSString *key=names[i];double x=pad+railStep*i;
        UIButton *item=tap(rail,box(x+2,3,railStep-4,stack.rail-6),accountDisplay(key),self,@selector(jump:),i);
        [railItems addObject:item];roundView(item,16);
        tile(item,(W(item)-27)*.5,6,27,badgeName(key));
        label(item,box(3,35,W(item)-6,20),accountDisplay(key),12,.29,INK,1);
    }
    [scroll addSubview:rail];
}
- (void)jump:(UIButton *)button{
    if(held||settling||opened||expanded||button.tag<0||button.tag>=names.count)return;
    if(button.tag==front){[self tapped:passes[front]];return;}
    grabbed=front;pull=(RZWalletPull){front,0};
    [self focusAccount:button.tag velocity:0];
}
- (void)stackPass:(RZPass *)b slot:(long)slot position:(double)position{
    RZStackPose pose=walletDrawnPose(stack,slot,position,easeOn(),pull);
    b.center=(CGPoint){width*.5+pose.dx,pose.center};
    BOOL fan=stack.count>1;
    b.transform3D=fan?walletFanMatrix(cardH,pose.scale,pose.pitch,pose.yaw,pose.roll):walletMatrix(cardH,1,0,0,0);
    b.alpha=pose.alpha;
    b.art.alpha=fan?0:1;b.upright.alpha=fan?1:0;
    b.printing.alpha=pose.face;
    b.leftMark.alpha=slot<position?1-pose.face:0;
    b.rightMark.alpha=slot>position?1-pose.face:0;
    double raised=1/(1+pose.depth*2);
    b.shadow.layer.shadowRadius=5+8*raised+12*pose.lift;
    b.shadow.layer.shadowOpacity=.10+.13*raised+.12*pose.lift;
    b.shadow.layer.shadowOffset=fan?(CGSize){-3-4*raised-pose.lift*10,-pose.dx*.025}:(CGSize){0,5};
}
- (void)updateIndex{
    pageIndex.hidden=expanded||opened||names.count<2||W(fold)<190;
    if(!pageIndex.hidden)pageIndex.text=F(@"%ld / %lu",front+1,names.count);
    if(!rail||!railItems.count||front>=railItems.count)return;
    for(UIButton *item in railItems)item.backgroundColor=item.tag==front?alpha(ORANGE,dark?.24:.115):CLEAR;
    double x=hi(0,lo(rail.contentSize.width-W(rail),((UIButton *)railItems[front]).center.x-W(rail)*.5));
    if(fabs(x-rail.contentOffset.x)>1)[rail setContentOffset:(CGPoint){x,0} animated:rail.window&&easeOn()&&!deckMoving];
}
// The two sides fan behind the upright centre card.
- (void)orderStack{
    if(!passes.count)return;
    long radius=stack.peers+2;
    for(long d=radius;d>=0;d--){
        if(front-d>=0)[pile bringSubviewToFront:passes[front-d]];
        if(d&&front+d<stack.count)[pile bringSubviewToFront:passes[front+d]];
    }
}
- (void)paintDeck:(double)position{
    if(expanded||opened||!passes.count)return;
    long previous=front;
    deckPosition=position;
    front=(long)hi(0,lo(stack.count-1,round(position)));
    if(front!=previous){
        focused=names[front];[self orderStack];[self updateIndex];
    }
    // Only a handful of passes can enter or leave the exposed area.
    long radius=stack.peers+1;
    for(long i=(long)hi(0,lo(previous,front)-radius);i<=hi(previous,front)+radius&&i<stack.count;i++){
        if(i<front-radius||i>front+radius){((RZPass *)passes[i]).alpha=0;continue;}
        [self stackPass:passes[i] slot:i position:position];
    }
}
- (void)stopDeck{
    [deckClock invalidate];deckClock=nil;deckMoving=NO;
}
- (void)advanceDeck:(CADisplayLink *)clock{
    if(clock!=deckClock)return;
    if(!scroll.window||expanded||opened||held){[self stopDeck];return;}
    double dt=clock.targetTimestamp-deckTime;deckTime=clock.targetTimestamp;
    BOOL finished=!easeOn()||walletStep(&deckMotion,dt);
    [self paintDeck:finished?deckMotion.goal:deckMotion.position];
    if(finished){
        [self stopDeck];
        if(!Demo&&front!=grabbed)feedback();
    }
}
- (void)focusAccount:(long)index velocity:(double)speed{
    [self stopDeck];interrupted=NO;
    if(!passes.count||opened||expanded)return;
    index=(long)hi(0,lo(stack.count-1,index));
    if(!easeOn()||fabs(index-deckPosition)<.002){[self paintDeck:index];return;}
    if((deckPosition<=0&&speed<0)||(deckPosition>=stack.count-1&&speed>0))speed=0;
    deckMotion=(RZDeckMotion){deckPosition,hi(-8,lo(8,speed/stack.stride)),index};
    deckTime=CACurrentMediaTime();
    deckClock=motionClock(self,@selector(advanceDeck:));
}
- (void)position:(RZPass *)b compact:(BOOL)compact inspecting:(BOOL)on{
    BOOL active=on&&EQ(b.key,opened),small=compact&&!active;
    b.full.alpha=small?0:1;b.mini.alpha=small?1:0;
    if(!on&&!compact){[self stackPass:b slot:b.tag position:deckPosition];return;}
    b.art.alpha=1;b.upright.alpha=0;
    b.transform3D=walletMatrix(cardH,small?grid.w/(width-38):1,0,0,0);
    if(active)b.center=(CGPoint){width*.5,top+70+cardH*.5};
    else if(compact)b.center=walletSlot(grid,b.tag);
    else b.center=(CGPoint){width*.5,height+cardH*.5+stack.band*lo(3,fabs((double)b.tag-front))};
    b.alpha=!on||active?1:0;
    b.shadow.layer.shadowOpacity=small?.14:.21;
    b.shadow.layer.shadowRadius=10;b.shadow.layer.shadowOffset=(CGSize){0,5};
}
- (void)arrange:(BOOL)animate{
    [self stopDeck];interrupted=NO;
    BOOL on=opened!=nil,deck=expanded&&names.count>1,folded=!deck&&names.count>1;
    BOOL foldMotion=!on&&panel.hidden&&animate;
    long last=(long)hi(0,(long)names.count-1);
    if(focused&&[names containsObject:focused])front=(long)[names indexOfObject:focused];
    deckPosition=front;pull=(RZWalletPull){front,0};[self updateIndex];
    double end=deck?walletSlot(grid,last).y+grid.h*.5:stack.end;
    double oldY=scroll.contentOffset.y;
    hasFooter=deck&&end+bottom+16>height;
    [self finish:on?top+82+cardH+H(panel):end+(hasFooter?54:0)];
    scroll.scrollEnabled=on||!folded;
    placeScroll(scroll,on||folded?0:scrollY);
    double shiftY=scroll.contentOffset.y-oldY;
    footer.frame=box(19,end+5,width-38,46);
    foldLabel.text=names.count<=1?@"":deck?@"收起":@"展开";
    chevron.hidden=names.count<=1;
    fold.accessibilityLabel=F(@"%@ %lu 个账户",foldLabel.text,names.count);
    if(!on&&!deck)[self orderStack];
    rail.userInteractionEnabled=!on&&!deck;
    if(on)panel.hidden=NO;
    double time=animate&&easeOn()?(foldMotion?.415:.36):0;
    pile.frame=box(0,0,width,hi(height,scroll.contentSize.height));
    [UIView animateWithDuration:time delay:0 usingSpringWithDamping:.9 initialSpringVelocity:0 options:6 animations:^{
        self->worth.alpha=self->fold.alpha=on?0:1;
        self->rail.alpha=deck||on?0:1;
        self->footer.alpha=self->hasFooter&&!on?1:0;
        self->chevron.transform=transform(deck?180:0,1,0,0);
        self->panel.alpha=on?1:0;
        self->panel.transform=transform(0,1,0,on?0:24);
    } completion:^(BOOL ok){if(ok&&!self->opened)self->panel.hidden=YES;}];
    for(RZPass *b in passes){
        BOOL active=EQ(b.key,opened);
        if(on&&active)[pile bringSubviewToFront:b];
        b.userInteractionEnabled=!on||active;
        b.accessibilityLabel=F(@"%@，%@",accountDisplay(b.key),cardBalanceWithCode(b.key));
        if(animate&&shiftY)b.center=(CGPoint){b.center.x,b.center.y+shiftY};
        double ordinal=lo(8,b.tag),delay=0;
        if(time&&foldMotion)delay=.016*(deck?ordinal:lo(8,last)-ordinal);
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
- (void)tapped:(RZPass *)b{
    if(held||settling)return;
    if(opened){[self collapse];return;}
    if(!expanded&&names.count>1){
        if(interrupted||deckClock){[self focusAccount:front velocity:0];return;}
        if(b.tag!=front){[self focusAccount:b.tag velocity:0];return;}
        // The current pass goes straight to its detail position without
        // shrinking through a grid cell. The expand control opens the grid.
    }
    scrollY=scroll.contentOffset.y;opened=b.key;focused=b.key;
    [self drawInfo];panel.alpha=0;[self arrange:YES];feedback();
}
- (void)collapse{if(!opened)return;opened=nil;[self arrange:YES];feedback();}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)touch{
    if(held||settling)return NO;
    if([g isKindOfClass:[UIPanGestureRecognizer class]]&&!expanded&&!opened&&passes.count>1){
        interrupted=deckClock!=nil;[self stopDeck];
        CGPoint down=[touch locationInView:self.view];
        touchX=down.x;touchY=down.y;deckStart=deckPosition;grabbed=front;
        // A catch partway through a throw must preserve its current
        // inclination. A new draw tilts toward the side of the grip.
        if(fabs(deckPosition-front)<.002)
            pull=(RZWalletPull){front,(down.x-width*.5)/((width-38)*.5)};
    }
    return YES;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    if(held||settling)return NO;
    if([g isKindOfClass:[UILongPressGestureRecognizer class]])return !opened&&!deckMoving;
    CGPoint v=[(UIPanGestureRecognizer *)g velocityInView:self.view];
    if(!expanded&&!opened&&passes.count>1){
        horizontal=fabs(v.x)>fabs(v.y);
        return YES;
    }
    if(!opened||scroll.contentOffset.y>.5)return NO;
    return v.y>fabs(v.x);
}
- (void)slide:(UIPanGestureRecognizer *)g{
    if(!opened&&!expanded&&passes.count>1){
        if(held||settling)return;
        if(g.state==1){deckMoving=YES;interrupted=NO;}
        if(!deckMoving)return;
        if(g.state<=2){
            CGPoint p=[g locationInView:self.view];
            double delta=horizontal?p.x-touchX:p.y-touchY;
            [self paintDeck:walletDrag(stack,deckStart,delta)];return;
        }
        CGPoint velocity=[g velocityInView:self.view];
        double speed=g.state==3?-(horizontal?velocity.x:velocity.y):0;
        [self focusAccount:walletStop(stack,deckPosition,speed) velocity:speed];return;
    }
    if(!opened)return;
    double delta=hi(0,[g translationInView:self.view].y);
    if(g.state<=2){
        double y=120*delta/(delta+120);
        RZPass *card=passes[front];
        card.center=(CGPoint){width*.5,top+70+cardH*.5+y};
        card.transform3D=walletMatrix(cardH,1,easeOn()?y*.0015:0,0,0);
        panel.alpha=1-y/125;panel.transform=transform(0,1,0,y*.45);return;
    }
    if(g.state==3&&(delta>75||[g velocityInView:self.view].y>450))[self collapse];else [self arrange:YES];
}
- (void)placeHeld{
    if(!held)return;
    double lift=walletEase((CACurrentMediaTime()-liftTime)/.17);
    BOOL fan=dragFolded&&stack.count>1;
    double scale=fan?stack.span/(width-38):dragFolded?1:grid.w/(width-38);
    if(easeOn())scale=gripScale+(scale*(dragFolded?1.018:1.045)-gripScale)*lift;
    CATransform3D pose=fan?walletFanMatrix(cardH,scale,pitch,yaw,roll):walletMatrix(cardH,scale,pitch,yaw,roll);
    CGPoint offset=walletProject(pose,anchor);
    held.transform3D=pose;
    held.center=(CGPoint){finger.x-offset.x,scroll.contentOffset.y+finger.y-offset.y};
}
- (void)previewOrder{
    long focus=destination;
    if(dragFolded){
        RZStackPose pose=walletPose(stack,destination,focus,easeOn());
        insertion.center=(CGPoint){width*.5+pose.dx,stack.top+stack.span+8};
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
    double dt=lo(.05,hi(.003,clock.targetTimestamp-previousTime));previousTime=clock.targetTimestamp;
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
        double speed=hi(0,finger.y-(height-bottom-50))-hi(0,top+66-finger.y);
        if(speed){
            placeScroll(scroll,scroll.contentOffset.y+dt*lo(680,hi(-680,speed*8)));
            [self moveHeld];
        }
    }
}
- (void)liftCard:(RZPass *)b at:(CGPoint)point{
    if(held||settling||opened||self.presentedViewController)return;
    [self stopDeck];interrupted=NO;dragFolded=!expanded||names.count<2;
    held=b;destination=b.tag;finger=grip=lastFinger=point;
    CGPoint local=[scroll convertPoint:(CGPoint){point.x,point.y+scroll.contentOffset.y} toView:b];
    anchor=(CGPoint){local.x-W(b)*.5,local.y-H(b)*.5};
    liftTime=previousTime=CACurrentMediaTime();scrollAfter=liftTime+.55;
    pitchRate=rollRate=yawRate=roll=yaw=0;
    dragBegan=NO;sortOrigin=0;
    if(dragFolded){
        RZStackPose pose=walletDrawnPose(stack,b.tag,deckPosition,easeOn(),pull);
        pitch=pose.pitch;yaw=pose.yaw;roll=pose.roll;gripScale=pose.scale;
        insertion=block(scroll,box(0,0,38,4),ORANGE,2);insertion.userInteractionEnabled=NO;insertion.alpha=0;
    }else{pitch=0;gripScale=grid.w/(width-38);}
    trashWidth=lo(232,width-60);overTrash=visitedTrash=NO;
    trashCenter=(CGPoint){width*.5,dragFolded||point.y>height*.46?85:height-hi(82,bottom)-43};
    trash=block(self.view,box((width-trashWidth)*.5,scroll.frame.origin.y+trashCenter.y-27,trashWidth,54),rgb(0x39272F),27);
    trash.userInteractionEnabled=NO;roundedShadow(trash,27,12,4,.24);
    glyph(trash,box(19,0,28,54),@"trash.fill",19,rgb(0xff949b));
    trashTitle=label(trash,box(50,0,trashWidth-65,54),@"拖到这里删除账户",16,.42,WHITE,1);
    appear(trash,trashCenter.y>height*.5?14:-14);
    // Raise the original view. No snapshot, second card or ghost label.
    [pile bringSubviewToFront:b];impact();
    b.leftMark.alpha=0;b.rightMark.alpha=0;
    [UIView animateWithDuration:easeOn()?.19:0 animations:^{
        b.alpha=1;b.printing.alpha=1;
        b.shadow.layer.shadowOpacity=.34;b.shadow.layer.shadowRadius=21;
        b.shadow.layer.shadowOffset=self->dragFolded&&self->stack.count>1?(CGSize){-13,0}:(CGSize){0,13};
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
    departing.transform3D=dragFolded&&departing.upright.alpha>.5?
        walletFanMatrix(cardH,departureScale*pose.scale,pose.pitch,0,0):
        walletMatrix(cardH,departureScale*pose.scale,pose.pitch,0,0);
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
    deckPosition=front;stack=walletStack(firstY,cardH,height,bottom,names.count);
    if(!expanded)[self orderStack];
    [pile bringSubviewToFront:card];[self updateIndex];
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
    BOOL fan=dragFolded&&stack.count>1;
    departureScale=fan?stack.span/(width-38):dragFolded?1:grid.w/(width-38);
    int side=trashCenter.y<height*.5?1:-1;
    park=(CGPoint){width*.5,scrollY+trashCenter.y+side*(45+(fan?stack.span:cardH*departureScale)*.5)};
    [UIView animateWithDuration:easeOn()?.21:0 delay:0 usingSpringWithDamping:.94 initialSpringVelocity:0 options:6 animations:^{
        card.center=self->park;
        card.transform3D=fan?walletFanMatrix(self->cardH,self->departureScale,easeOn()?side*.09:0,0,0):
            walletMatrix(self->cardH,self->departureScale,easeOn()?side*.09:0,0,0);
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
        deckPosition=front;[self orderStack];[self updateIndex];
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
               if(self->passes==ordered){
                   self->names=order;self->generation=Generation;
                   [self makeRail];self->rail.alpha=self->expanded?0:1;[self updateIndex];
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
    if(departing){[self finishRemoval];return;}
    if(!settling)[self cancelHold];
    if(!expanded&&!opened&&!settling)[self paintDeck:front];
}
@end
