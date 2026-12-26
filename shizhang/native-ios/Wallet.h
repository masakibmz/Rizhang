#pragma once
#import "WalletLayout.h"
#import "ReelMotion.h"
#import "SavingsSheet.h"
#import "Goals.h"
// One view per account throughout folding, inspecting and reordering.
@interface RZPass:UIButton
@property(copy) NSString *key;
@property(strong) UIView *full,*mini,*shadow;
@property(strong) UILabel *valueLabel;
@end
@implementation RZPass
@end
// Retain the scroll view's coordinate system for dragging. Only the
// outer viewport clips the pile. Empty areas pass touches through.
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
    RZPass *held,*raised;
    long destination;
    CGPoint finger,anchor;
    double previousTime;
    CADisplayLink *edgeClock;
    RZWalletStack stack;
    RZReelGlide deckMotion;
    CADisplayLink *deckClock;
    double deckPosition,deckStart,touchY;
    long front,deckGoal;
    BOOL deckMoving,interrupted,overTrash,dragFolded,visitedTrash;
    UILabel *pageIndex,*trashTitle;
    UIView *trash;
    CGPoint trashCenter;
    double trashWidth;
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
    NSString *title=kindTitle(kind),*value=fundText(a);
    NSString *count=F(@"%ld 笔",N(catalog()[@"names"][a]));
    NSDictionary *bill=creditStatement(a);
    if(text(bill[@"due"]).length&&outstandingCredit(a,bill)>0)count=creditDueCaption(bill,today());
    NSString *mark=kind==3?@"banknote":kind==1?@"building.columns":@"creditcard";
    double w=W(b),h=H(b),sw=grid.w,sh=grid.h;
    b.shadow=block(b,b.bounds,material(accountInfo(a),a),22);b.shadow.userInteractionEnabled=NO;roundedShadow(b.shadow,22,9,4,.19);
    UIView *art=passArtwork(b,b.bounds,accountInfo(a),a,b.tag);art.userInteractionEnabled=NO;
    UIView *face=block(art,b.bounds,CLEAR,0);face.userInteractionEnabled=NO;b.full=face;
    if(RZLibrary[@"logos"][badge])tile(face,20,15,31,badge);
    else glyph(face,box(17,10,38,38),mark,25,WHITE);
    label(face,box(61,10,w-175,39),name,18,.6,WHITE,0);
    if(!EQ(name,title))label(face,box(w-116,12,57,35),title,12,.17,alpha(WHITE,.92),2);
    glyph(face,box(w-48,11,33,37),@"wave.3.right",20,WHITE);
    label(face,box(22,h-81,w-44,19),everydayAccount(a)?@"可支配余额":fundName(kind),13,.1,alpha(WHITE,.87),0);
    b.valueLabel=label(face,box(21,h-62,w-129,43),value,28,.55,WHITE,0);
    b.valueLabel.font=[UIFont monospacedDigitSystemFontOfSize:28 weight:.55];
    label(face,box(w-108,h-50,85,30),count,14,.22,WHITE,2);

    // Give compact labels their own type sizes. The inverse transform
    // cancels the artwork's scale without shrinking or stretching the text.
    UIView *mini=block(b,box((w-sw)*.5,(h-sh)*.5,sw,sh),CLEAR,0);
    mini.userInteractionEnabled=NO;b.mini=mini;
    double icon=sh>=100?23:20,left=sw>=175?12:10;
    if(RZLibrary[@"logos"][badge])tile(mini,left,9,icon,badge);
    else glyph(mini,box(left,9,icon,icon),mark,16,WHITE);
    label(mini,box(left+icon+7,8,sw-left-icon-36,icon+2),name,14,.55,WHITE,0);
    glyph(mini,box(sw-25,8,17,icon+2),@"wave.3.right",12,WHITE);
    BOOL known=knownAccount(a);
    double line=sh-32;
    if(known){
        label(mini,box(left,line-1,sw-2*left,26),value,18,.56,WHITE,0);
    }
    else{
        label(mini,box(left,line,sw-2*left-54,24),title,12,.29,WHITE,0);
        label(mini,box(sw-left-58,line,58,24),count,11,.24,alpha(WHITE,.9),2);
    }
    mini.transform=(CGAffineTransform){w/sw,0,0,h/sh,0,0};
}
- (void)draw{
    [self stopDeck];[trash removeFromSuperview];trash=nil;overTrash=NO;interrupted=NO;
    [edgeClock invalidate];edgeClock=nil;held=nil;raised=nil;settling=NO;
    self.view.backgroundColor=plain();
    pageHeading(self,@"钱包");names=accounts();passes=[NSMutableArray new];
    if(opened&&![names containsObject:opened])opened=nil;
    if(added)expanded=YES;
    double w=width-38;
    RZWalletTotals totals=walletTotals(names);
    cardH=w/1.605;
    double extra=savingsSpace(height,bottom,cardH);
    firstY=top+188+extra;
    grid=walletGrid(width,height,firstY,bottom,names.count);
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
        BOOL canRepay=i&&group.count;
        label(worth,box(x,4,column-(canRepay?44:0),22),title,14,.14,MUTED,0);
        if(canRepay){
            UIButton *repay=tap(worth,box(w-44,0,44,44),@"记还款",self,@selector(repay),0);
            label(repay,box(0,4,44,22),@"还款",14,.32,ORANGE,1);
        }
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
    [scroll addSubview:pile];pile.clipsToBounds=YES;roundView(pile,22);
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
            CGAffineTransform destinationTransform=b.transform;
            b.transform=[self compactTransform:.82 tilt:-2];b.alpha=0;
            [UIView animateWithDuration:.36 delay:0 usingSpringWithDamping:.8 initialSpringVelocity:0 options:6 animations:^{
                b.transform=destinationTransform;b.alpha=1;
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
- (CGAffineTransform)compactTransform:(double)scale tilt:(double)degrees{
    return transform(degrees,scale*grid.w/(width-38),0,0);
}
- (void)stackPass:(RZPass *)b{
    RZStackPose pose=walletPose(stack,b.tag,deckPosition);
    b.center=(CGPoint){width*.5,hi(stack.top-stack.band,lo(stack.end,pose.y))+cardH*.5};
    b.alpha=pose.visible?1:0;
}
- (void)updateIndex{
    pageIndex.hidden=expanded||opened||names.count<2||W(fold)<190;
    if(!pageIndex.hidden)pageIndex.text=F(@"%ld / %lu",front+1,names.count);
}
- (void)paintDeck:(double)position{
    if(expanded||opened||!passes.count)return;
    // At most two overlapping windows change, even on a long account list.
    long old=stackFirst(stack,(long)floor(hi(0,lo(stack.count-1,deckPosition))));
    long next=stackFirst(stack,(long)floor(hi(0,lo(stack.count-1,position))));
    deckPosition=position;
    pile.transform=transform(0,1,0,walletEdge(stack,position));
    for(int batch=0;batch<2;batch++){
        long start=batch?next:old;
        for(long i=start;i<=start+stack.peers+1&&i<stack.count;i++){
            if(batch&&i>=old&&i<=old+stack.peers+1)continue;
            [self stackPass:passes[i]];
        }
    }
    long index=(long)hi(0,lo(stack.count-1,round(position)));
    if(index!=front){front=index;focused=names[index];[self updateIndex];}
}
- (void)stopDeck{
    [deckClock invalidate];deckClock=nil;deckMoving=NO;
}
- (void)advanceDeck:(CADisplayLink *)clock{
    if(clock!=deckClock)return;
    if(!scroll.window||expanded||opened||held){[self stopDeck];return;}
    if(clock.targetTimestamp>=deckMotion.began+deckMotion.duration){
        [self paintDeck:deckGoal];[self stopDeck];return;
    }
    [self paintDeck:walletPosition(stack,reelAt(deckMotion,clock.targetTimestamp))];
}
- (void)focusAccount:(long)index velocity:(double)speed{
    [self stopDeck];interrupted=NO;
    if(!passes.count||opened||expanded)return;
    index=(long)hi(0,lo(stack.count-1,index));
    if(!easeOn()||fabs(index-deckPosition)<.002){[self paintDeck:index];return;}
    deckGoal=index;
    deckMotion=reelGlide(walletTravel(stack,deckPosition),walletTravel(stack,index),speed,stack.stride,CACurrentMediaTime());
    deckClock=motionClock(self,@selector(advanceDeck:));
}
- (void)position:(RZPass *)b compact:(BOOL)compact inspecting:(BOOL)on{
    BOOL active=on&&EQ(b.key,opened),small=compact&&!active;
    b.full.alpha=small?0:1;b.mini.alpha=small?1:0;
    if(!on&&!compact){
        b.transform=transform(0,1,0,0);b.shadow.layer.shadowOpacity=.19;
        [self stackPass:b];return;
    }
    if(active){
        b.center=(CGPoint){width*.5,top+70+cardH*.5};b.transform=transform(0,1,0,0);
    }else if(compact){
        b.center=walletSlot(grid,b.tag);b.transform=[self compactTransform:1 tilt:0];
    }else{
        b.transform=transform(0,1,0,0);
        b.center=(CGPoint){width*.5,height+cardH*.5+stack.band*lo(3,fabs((double)b.tag-front))};
    }
    b.alpha=!on||active?1:0;
    b.shadow.layer.shadowOpacity=small?.12:.19;
}
- (void)arrange:(BOOL)animate{
    [self stopDeck];interrupted=NO;
    BOOL on=opened!=nil,deck=expanded&&names.count>1,folded=!deck&&names.count>1;
    BOOL foldMotion=!on&&panel.hidden&&animate;
    long last=(long)hi(0,(long)names.count-1);
    if(focused&&[names containsObject:focused])front=(long)[names indexOfObject:focused];
    deckPosition=front;[self updateIndex];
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
    // Keep the physical order during a direct transition out of the deck.
    if(!on)for(RZPass *pass in passes)[pile bringSubviewToFront:pass];
    if(on)panel.hidden=NO;
    double time=animate&&easeOn()?(foldMotion?.415:.36):0;
    CGRect area=folded&&!on?box(19,stack.top,width-38,stack.end-stack.top):
        box(0,0,width,hi(height,scroll.contentSize.height));
    pile.transform=transform(0,1,0,0);
    [UIView animateWithDuration:time delay:0 usingSpringWithDamping:.9 initialSpringVelocity:0 options:6 animations:^{
        self->pile.bounds=area;
        self->pile.center=(CGPoint){self->width*.5,area.origin.y+area.size.height*.5};
        self->worth.alpha=self->fold.alpha=on?0:1;
        self->footer.alpha=self->hasFooter&&!on?1:0;
        self->chevron.transform=transform(deck?180:0,1,0,0);
        self->panel.alpha=on?1:0;
        self->panel.transform=transform(0,1,0,on?0:24);
    } completion:^(BOOL ok){if(ok&&!self->opened)self->panel.hidden=YES;}];
    for(RZPass *b in passes){
        BOOL active=EQ(b.key,opened);
        if(on&&active&&deck)[pile bringSubviewToFront:b];
        b.userInteractionEnabled=!on||active;
        b.accessibilityLabel=F(@"%@，%@",accountDisplay(b.key),fundText(b.key));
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
        touchY=[touch locationInView:self.view].y;deckStart=deckPosition;
    }
    return YES;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    if(held||settling)return NO;
    if([g isKindOfClass:[UILongPressGestureRecognizer class]])return !opened&&!deckMoving;
    CGPoint v=[(UIPanGestureRecognizer *)g velocityInView:self.view];
    if(!expanded&&!opened&&passes.count>1)return fabs(v.y)>fabs(v.x)*.86;
    if(!opened||scroll.contentOffset.y>.5)return NO;
    return v.y>fabs(v.x);
}
- (void)slide:(UIPanGestureRecognizer *)g{
    if(!opened&&!expanded&&passes.count>1){
        if(held||settling)return;
        if(g.state==1){deckMoving=YES;interrupted=NO;}
        if(!deckMoving)return;
        if(g.state<=2){
            double delta=[g locationInView:self.view].y-touchY;
            [self paintDeck:walletDrag(stack,deckStart,delta)];return;
        }
        double speed=g.state==3?-[g velocityInView:self.view].y:0;
        [self focusAccount:walletStop(stack,deckPosition,speed) velocity:speed];return;
    }
    if(!opened)return;
    double delta=hi(0,[g translationInView:self.view].y);
    if(g.state<=2){
        double y=120*delta/(delta+120);
        ((RZPass *)passes[front]).transform=transform(0,1,0,y);
        panel.alpha=1-y/125;panel.transform=transform(0,1,0,y*.45);return;
    }
    if(g.state==3&&(delta>75||[g velocityInView:self.view].y>450))[self collapse];else [self arrange:YES];
}
- (void)moveHeld{
    if(!held)return;
    BOOL hover=walletInDrop(finger,trashCenter,trashWidth);
    if(hover!=overTrash){
        overTrash=hover;trashTitle.text=hover?@"松开后确认删除":@"拖到这里删除账户";
        if(hover){visitedTrash=YES;feedback();}
        [UIView animateWithDuration:easeOn()?.17:0 delay:0 usingSpringWithDamping:.84 initialSpringVelocity:0 options:6 animations:^{
            self->trash.transform=transform(0,hover?1.07:1,0,0);
            self->trash.backgroundColor=rgb(hover?0xC62F40:0x39272F);
        } completion:nil];
    }
    double x=hi(grid.w*.44,lo(width-grid.w*.44,finger.x-anchor.x));
    double y=scroll.contentOffset.y+hi(23,lo(height-30,finger.y-anchor.y));
    RZPass *drag=raised?:held;
    drag.center=(CGPoint){x,y};
    if(dragFolded||hover||visitedTrash)return;
    long index=walletDestination(grid,passes.count,destination,held.center);
    if(index==destination)return;
    destination=index;feedback();
    [UIView animateWithDuration:easeOn()?.26:0 delay:0 usingSpringWithDamping:.88 initialSpringVelocity:0 options:6 animations:^{
       for(RZPass *other in self->passes)if(other!=self->held){
          other.center=walletSlot(self->grid,walletNeighbor(other.tag,self->held.tag,index));
       }
    } completion:nil];
}
- (void)edgeScroll:(CADisplayLink *)clock{
    if(!held||!self.view.window){[self releaseCard:NO];return;}
    double dt=lo(.035,hi(0,clock.timestamp-previousTime));previousTime=clock.timestamp;
    if(overTrash||visitedTrash||dragFolded||scrollLimit(scroll)<=0)return;
    double speed=hi(0,finger.y-(height-bottom-50))-hi(0,top+66-finger.y);
    if(!speed)return;
    placeScroll(scroll,scroll.contentOffset.y+dt*lo(680,hi(-680,speed*8)));
    [self moveHeld];
}
- (void)liftCard:(RZPass *)b at:(CGPoint)point{
    if(held||settling||opened||self.presentedViewController)return;
    [self stopDeck];interrupted=NO;dragFolded=!expanded||names.count<2;
    held=b;destination=b.tag;finger=point;
    if(dragFolded){
        // Keep the recognizer on its original pass while a drag preview
        // travels outside the clipped deck to the deletion target.
        [self paintDeck:front];
        raised=[[RZPass alloc]initWithFrame:b.frame];raised.key=b.key;raised.tag=b.tag;
        [self contents:raised];raised.userInteractionEnabled=NO;
        raised.mini.alpha=0;[scroll addSubview:raised];
    }
    anchor=dragFolded?(CGPoint){(point.x-b.center.x)*.38,8}:(CGPoint){point.x-b.center.x,point.y+scroll.contentOffset.y-b.center.y};
    trashWidth=lo(240,width-60);overTrash=visitedTrash=NO;
    trashCenter=(CGPoint){width*.5,point.y<height*.46?height-hi(82,bottom)-43:43};
    trash=block(self.view,box((width-trashWidth)*.5,scroll.frame.origin.y+trashCenter.y-27,trashWidth,54),rgb(0x39272F),27);
    trash.userInteractionEnabled=NO;roundedShadow(trash,27,12,4,.24);
    glyph(trash,box(19,0,28,54),@"trash.fill",19,rgb(0xff949b));
    trashTitle=label(trash,box(50,0,trashWidth-65,54),@"拖到这里删除账户",16,.42,WHITE,1);
    appear(trash,trashCenter.y>height*.5?14:-14);
    if(!raised)[pile bringSubviewToFront:b];
    RZPass *drag=raised?:b;
    impact();
    [UIView animateWithDuration:easeOn()?.2:0 delay:0 usingSpringWithDamping:.86 initialSpringVelocity:0 options:6 animations:^{
        drag.mini.alpha=1;drag.full.alpha=0;
        if(self->dragFolded){
            b.alpha=.45;drag.center=(CGPoint){point.x-self->anchor.x,point.y-self->anchor.y};
        }
        drag.transform=[self compactTransform:easeOn()?1.055:1 tilt:easeOn()?-.85:0];
        drag.shadow.layer.shadowOpacity=.32;drag.shadow.layer.shadowRadius=20;
    } completion:nil];
    previousTime=CACurrentMediaTime();
    edgeClock=[CADisplayLink displayLinkWithTarget:self selector:@selector(edgeScroll:)];
    [edgeClock addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
}
- (void)confirmRemoval:(NSString *)key{
    if(!key.length||![accounts() containsObject:key]||self.presentedViewController||!self.view.window)return;
    NSString *body=F(@"%@ %@ · %ld 笔历史流水\n删除后不再计入钱包汇总，历史账单会保留。可在设置中恢复。",savedAt(key)>0?@"可支配":fundName(accountKind(key)),fundText(key),N(catalog()[@"names"][key]));
    if(savedAt(key)>0||savedIn(key)>0)body=F(@"%@\n关联留存不会自动释放，请先取回或恢复后调整。",body);
    UIAlertController *confirm=[UIAlertController alertControllerWithTitle:F(@"删除「%@」？",accountDisplay(key)) message:body preferredStyle:1];
    [confirm addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [confirm addAction:[UIAlertAction actionWithTitle:@"删除账户" style:2 handler:^(UIAlertAction *a){
        if(!setAccountRemoved(key,YES)){notice(self,@"未能删除",ReadError?:@"账户已变动，请重试。");return;}
        if(EQ(key,self->focused)){
            NSArray *left=accounts();
            self->focused=left.count?left[(long)lo(self->front,left.count-1)]:nil;
        }
        if(accounts().count<2)self->expanded=NO;
        impact();[self reload];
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
    BOOL folded=dragFolded;
    double y=finger.y+scroll.contentOffset.y;
    BOOL inGrid=y>=firstY-12&&y<=walletSlot(grid,passes.count-1).y+grid.h*.5+12;
    int action=walletDropAction(save,folded,overTrash,visitedTrash,inGrid);
    BOOL deleting=action==RZWalletAskDelete;
    UIView *zone=trash;trash=nil;trashTitle=nil;overTrash=NO;
    [UIView animateWithDuration:easeOn()?.15:0 animations:^{zone.alpha=0;} completion:^(BOOL ok){[zone removeFromSuperview];}];
    save=action==RZWalletSort;
    RZPass *b=held;held=nil;
    long from=b.tag,to=save?destination:from;
    NSArray *prior=passes;
    if(from!=to){
        passes=[passes mutableCopy];[passes removeObjectAtIndex:from];[passes insertObject:b atIndex:to];
        for(long i=0;i<passes.count;i++)((RZPass *)passes[i]).tag=i;
    }
    settling=YES;scrollY=scroll.contentOffset.y;
    RZPass *preview=raised;raised=nil;
    NSArray *ordered=passes;
    [UIView animateWithDuration:easeOn()?.29:0 delay:0 usingSpringWithDamping:.85 initialSpringVelocity:0 options:6 animations:^{
       b.shadow.layer.shadowOpacity=.12;b.shadow.layer.shadowRadius=9;
       if(folded){
           [self position:b compact:NO inspecting:NO];
           preview.center=(CGPoint){b.center.x,b.frame.origin.y+self->grid.h*.5};
           preview.alpha=0;
       }
       else{
           b.transform=[self compactTransform:1 tilt:0];
           for(RZPass *v in ordered)v.center=walletSlot(self->grid,v.tag);
       }
    } completion:^(BOOL ok){
       [preview removeFromSuperview];
       // Geometry has settled before the ledger is serialized. No z-order
       // change, snapshot replacement or view rebuild on the landing frame.
       if(self->passes!=ordered)return;
       if(from!=to){
           NSMutableArray *order=[NSMutableArray new];for(RZPass *v in ordered)[order addObject:v.key];
           if(commit(@{@"cardOrder":order})){
               if(self->passes==ordered){self->names=order;self->generation=Generation;}
           }else if(self->passes==ordered){
               self->passes=[prior mutableCopy];
               for(long i=0;i<prior.count;i++)((RZPass *)prior[i]).tag=i;
               [self arrange:YES];notice(self,@"排序未保存",ReadError);
           }
       }
       if(self->passes==ordered||[self->passes containsObject:b])self->settling=NO;
       if(deleting)[self confirmRemoval:b.key];
    }];
    if(save)feedback();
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
    [super viewDidDisappear:animated];[self stopDeck];[self cancelHold];
    if(!expanded&&!opened)[self paintDeck:front];
}
@end
