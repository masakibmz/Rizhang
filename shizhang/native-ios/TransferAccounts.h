#pragma once
// Keep both accounts in place. The single arrow and the role of each row
// change together. All selection targets refer to the live draft fields.
@interface RZTransferAccounts:UIView{
    UIButton *rows[2],*swap,*savingsChoice;
    UILabel *roles[2],*values[2],*paymentNote;
    UIImageView *arrow,*methodCaret;
    UILabel *methodTitle;
    CADisplayLink *clock;
    double progress,start,targetPosition,began,duration;
}
@property BOOL physical;
- (void)configure:(NSDictionary *)draft upward:(BOOL)upward target:(id)owner;
- (void)updatePayment:(NSInteger)amount draft:(NSDictionary *)draft prefilled:(BOOL)prefilled;
- (void)reverseWithDraft:(NSDictionary *)draft upward:(BOOL)upward;
@end
@implementation RZTransferAccounts
- (void)paint:(double)t{
    progress=t;
    arrow.transform=transform(transferArrowAngle(t),1-.1*sin(t*3.141592653589793),0,0);
}
- (void)finish{
    [clock invalidate];clock=nil;[self paint:targetPosition];
}
- (void)didMoveToWindow{
    [super didMoveToWindow];
    if(!self.window&&clock)[self finish];
}
- (void)advance:(CADisplayLink *)link{
    if(link!=clock)return;
    double k=hi(0,(link.targetTimestamp-began)/duration);
    if(k>=1||!self.window||!easeOn()){[self finish];return;}
    double u=1-k;
    [self paint:start+(targetPosition-start)*(1-u*u*u*(1+2.25*k))];
}
- (void)updateRoles:(NSDictionary *)draft upward:(BOOL)upward animated:(BOOL)animated{
    for(int i=0;i<2;i++){
        NSString *key=entryTransferKey(i,upward);
        BOOL incoming=EQ(key,@"to");
        BOOL repay=EQ(draft[@"type"],@"还款");
        NSString *role=repay?(incoming?@"还款至":@"付款账户"):(incoming?@"转入账户":@"转出账户");
        NSString *name=text(draft[key]);
        NSString *display=name.length?accountDisplay(name):repay&&incoming?@"选择还款账户":@"选择账户";
        rows[i].tag=incoming?1:0;
        rows[i].accessibilityLabel=F(@"%@，%@",role,display);
        values[i].text=display;
        UILabel *caption=roles[i];
        if(animated)[UIView transitionWithView:caption duration:MotionSpec.tap options:(5<<20)|RZInterruptible animations:^{
            caption.text=role;
        } completion:nil];
        else caption.text=role;
    }
    swap.accessibilityLabel=F(@"切换转账方向，当前从%@转到%@",values[upward?1:0].text,values[upward?0:1].text);
    NSInteger mode=savingsFlow(draft,self.physical);
    NSString *title=mode>0?@"原账户留存":mode<0?@"释放留存":@"实际转账";
    if(savingsChoice){
        methodTitle.text=title;fitChevron(methodTitle,methodCaret);
        savingsChoice.accessibilityLabel=F(@"存款方式，%@",title);
    }
}
- (void)updatePayment:(NSInteger)amount draft:(NSDictionary *)draft prefilled:(BOOL)prefilled{
    NSInteger fee=N(draft[@"fee"]),coupon=N(draft[@"coupon"]),arrived=amount+coupon-fee;
    if((fee||coupon)&&amount>0){
        paymentNote.text=arrived>0?F(@"到账 %@ · 仅记账",money(arrived)):@"请核对到账金额";
    }else paymentNote.text=prefilled?@"已填剩余应还 · 仅记账":@"仅记账，不实际扣款";
}
- (void)configure:(NSDictionary *)draft upward:(BOOL)upward target:(id)owner{
    double w=W(self),h=H(self),side=transferIconSide(h);
    BOOL transfer=EQ(draft[@"type"],@"转账");
    upward=transfer&&upward;
    for(int i=0;i<2;i++){
        double cy=i?h*.5-transferRowCenter(h):transferRowCenter(h);
        UIButton *b=tap(self,box(0,h*.5*i,w,h*.5),@"",owner,@selector(account:),i);
        rows[i]=b;
        tile(b,17,cy-side*.5,side,badgeName(text(draft[entryTransferKey(i,upward)]))).userInteractionEnabled=NO;
        roles[i]=label(b,box(31+side,cy-(h<210?22:26),w-78-side,h<210?19:22),@"",14,.05,MUTED,0);
        values[i]=label(b,box(31+side,cy-3,w-78-side,h<210?25:30),@"",h<210?18:20,.43,INK,0);
        disclosure(b,box(w-39,0,29,H(b)));
    }
    UIView *rule=block(self,box(17,h*.5-.25,w-34,.5),hairlineColor(),0);
    rule.userInteractionEnabled=NO;
    if(transfer){
        double hit=transferButtonSide(h),face=hit-12;
        swap=tap(self,box((w-hit)*.5,(h-hit)*.5,hit,hit),@"切换转账方向",owner,@selector(reverseTransfer:),0);
        swap.backgroundColor=PAPER;roundView(swap,hit*.5);
        UIView *disc=block(swap,box(6,6,face,face),alpha(ORANGE,isNight()?.2:.12),face*.5);
        disc.userInteractionEnabled=NO;
        arrow=glyph(disc,disc.bounds,@"arrow.down",face*.53,ORANGE);
        if(savingsDirection(draft)){
            double span=lo(121,(w-hit)*.5-12);
            savingsChoice=tap(self,box(8,h*.5-22,span,44),@"",owner,@selector(savingsMethod),0);
            methodTitle=label(savingsChoice,savingsChoice.bounds,@"",13,.26,ORANGE,1);
            methodCaret=glyph(savingsChoice,savingsChoice.bounds,@"chevron.down",10,ORANGE);
            surfaceStyle(savingsChoice,RZRadiusItem);
        }
    }else{
        double span=lo(w-2*RZSpaceL,215);
        UIView *flow=block(self,box((w-span)*.5,h*.5-16,span,32),PAPER,16);flow.userInteractionEnabled=NO;
        glyph(flow,box(6,0,26,32),@"arrow.down.circle.fill",18,ORANGE);
        paymentNote=label(flow,box(34,0,span-42,32),@"仅记账，不实际扣款",RZTypeCaption,RZMedium,MUTED,1);
    }
    targetPosition=upward?1:0;
    [self updateRoles:draft upward:upward animated:NO];[self paint:targetPosition];
}
- (void)reverseWithDraft:(NSDictionary *)draft upward:(BOOL)upward{
    targetPosition=upward?1:0;
    BOOL animate=easeOn()&&self.window;
    [self updateRoles:draft upward:upward animated:animate];
    if(!animate||fabs(progress-targetPosition)<.001){[self finish];return;}
    start=progress;began=CACurrentMediaTime();
    duration=hi(.12,.275*fabs(targetPosition-start));
    if(!clock)clock=motionClock(self,@selector(advance:));
}
@end
