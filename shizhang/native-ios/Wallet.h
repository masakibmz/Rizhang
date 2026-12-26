#pragma once
#import "WalletLayout.h"
// One view per account throughout folding, inspecting and reordering.
@interface RZPass:UIButton
@property(copy) NSString *key;
@property(strong) UIView *full,*mini;
@end
@implementation RZPass @end

@interface LedgerWallet:LedgerScreen<UIGestureRecognizerDelegate> {
    NSArray *names;
    NSMutableArray *passes;
    UIView *worth,*panel;
    UIButton *fold,*footer;
    UILabel *foldLabel;
    UIImageView *chevron;
    NSString *opened,*added;
    BOOL expanded,settling,hasFooter;
    double firstY,cardH,scrollY;
    RZWalletGrid grid;
    RZPass *held;
    long destination;
    CGPoint finger,anchor;
    double previousTime;
    CADisplayLink *edgeClock;
}
@end
@implementation LedgerWallet
- (BOOL)scrollBelowStatusBar{return YES;}
- (void)contents:(RZPass *)b{
    NSString *a=b.key,*badge=badgeName(a),*name=accountDisplay(a);
    long kind=accountKind(a);
    NSString *title=kindTitle(kind),*value=fundText(a);
    NSString *count=F(@"%ld 笔",N(catalog()[@"names"][a]));
    NSString *mark=kind==3?@"banknote":kind==1?@"building.columns":@"creditcard";
    double w=W(b),h=H(b),sw=grid.w,sh=grid.h;
    UIView *art=passArtwork(b,b.bounds,accountInfo(a),a,b.tag);art.userInteractionEnabled=NO;
    UIView *face=block(b,b.bounds,CLEAR,0);face.userInteractionEnabled=NO;b.full=face;
    if(RZLibrary[@"logos"][badge])tile(face,20,15,31,badge);
    else glyph(face,box(17,10,38,38),mark,25,WHITE);
    label(face,box(61,10,w-175,39),name,18,.6,WHITE,0);
    if(!EQ(name,title))label(face,box(w-116,12,57,35),title,12,.17,alpha(WHITE,.92),2);
    glyph(face,box(w-48,11,33,37),@"wave.3.right",20,WHITE);
    label(face,box(22,h-81,w-44,19),fundName(kind),13,.1,alpha(WHITE,.87),0);
    label(face,box(21,h-62,w-129,43),value,28,.55,WHITE,0);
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
    if(known)label(mini,box(left,line-1,sw-2*left,26),value,18,.56,WHITE,0);
    else{
        label(mini,box(left,line,sw-2*left-54,24),title,12,.29,WHITE,0);
        label(mini,box(sw-left-58,line,58,24),count,11,.24,alpha(WHITE,.9),2);
    }
    mini.transform=(CGAffineTransform){w/sw,0,0,h/sh,0,0};
}
- (void)draw{
    [edgeClock invalidate];edgeClock=nil;held=nil;settling=NO;
    self.view.backgroundColor=plain();
    pageHeading(self,@"钱包");names=accounts();passes=[NSMutableArray new];
    if(opened&&![names containsObject:opened])opened=nil;
    if(added)expanded=YES;
    double w=width-38;
    cardH=w/1.605;firstY=top+188;
    grid=walletGrid(width,height,firstY,bottom,names.count);
    RZWalletTotals totals=walletTotals(names);
    worth=block(scroll,box(19,top+60,w,128),CLEAR,0);
    double column=w*.5-12;
    block(worth,box(floor(w*.5),12,.5,58),[UIColor separatorColor],0);
    for(int i=0;i<2;i++){
        RZFundGroup group=i?totals.credit:totals.balance;
        double x=i?w*.5+12:1;
        NSString *title=i?@"可用信用额度":@"余额合计";
        BOOL hasValue=group.count>group.missing;
        NSString *value=hasValue?money(group.cents):group.count?@"未填写":@"—";
        NSString *note=group.count?F(@"%ld 个账户",group.count):@"暂无账户";
        if(hasValue&&group.missing)note=F(@"%@ · %ld 个未填写",note,group.missing);
        BOOL canRepay=i&&group.count;
        label(worth,box(x,4,column-(canRepay?44:0),22),title,14,.14,MUTED,0);
        if(canRepay){
            UIButton *repay=tap(worth,box(w-44,0,44,44),@"记还款",self,@selector(repay),0);
            label(repay,box(0,4,44,22),@"还款",14,.32,ORANGE,1);
        }
        UILabel *number=label(worth,box(x,25,column,34),value,hasValue?27:19,.52,hasValue?INK:MUTED,0);
        number.minimumScaleFactor=.45;
        label(worth,box(x,58,column,19),note,12,.08,MUTED,0);
    }
    UIButton *eye=tap(worth,box(0,0,100,42),Hidden?@"显示余额和额度":@"隐藏余额和额度",self,@selector(hide),0);
    glyph(eye,box(62,4,23,22),Hidden?@"eye.slash":@"eye",15,MUTED);
    UIButton *add=button(worth,box(w-108,83,108,38),@"＋ 新建账户",ORANGE,15,self,@selector(newAccount),0);
    add.backgroundColor=alpha(ORANGE,.09);roundView(add,19);
    fold=tap(scroll,box(19,firstY-47,w-118,42),@"",self,@selector(toggleDeck),0);
    double actionX=76;
    label(fold,box(2,0,72,42),@"我的账户",17,.43,INK,0);
    foldLabel=label(fold,box(actionX,0,40,42),@"",14,.28,ORANGE,2);
    chevron=glyph(fold,box(actionX+41,11,20,20),@"chevron.down",12,ORANGE);
    fold.userInteractionEnabled=names.count>1;chevron.hidden=names.count<2;
    panel=block(scroll,box(0,0,width,1),plain(),0);panel.hidden=YES;panel.alpha=0;
    for(long i=0;i<names.count;i++){
       RZPass *b=[[RZPass alloc]initWithFrame:box(19,firstY,w,cardH)];
       b.key=names[i];b.tag=i;[b addTarget:self action:@selector(tapped:) forControlEvents:tapEvent];
       [scroll addSubview:b];[passes addObject:b];roundedShadow(b,22,9,4,.19);
       [self contents:b];
       UILongPressGestureRecognizer *lp=[[UILongPressGestureRecognizer alloc]initWithTarget:self action:@selector(reorder:)];
       lp.minimumPressDuration=.32;lp.allowableMovement=10;lp.delegate=self;[b addGestureRecognizer:lp];
       UIPanGestureRecognizer *drag=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(slide:)];
       drag.delegate=self;[b addGestureRecognizer:drag];
       [scroll.panGestureRecognizer requireGestureRecognizerToFail:drag];
    }
    footer=button(scroll,box(19,0,w,46),@"收起卡片",ORANGE,15,self,@selector(toggleDeck),0);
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
- (void)updateAccount{if(opened)editFunds(self,opened,nil);}
- (NSArray *)related{
    NSMutableArray *rs=[NSMutableArray new];for(NSDictionary *r in ROWS)if(EQ(r[@"from"],opened)||EQ(r[@"to"],opened))[rs addObject:r];
    return rs;
}
- (void)showAll{openList(self,[self related],accountDisplay(opened));}
- (void)drawInfo{
    empty(panel);panel.hidden=NO;NSArray *rs=[self related];
    double y=0;
    if(creditType(accountKind(opened))){
        UIButton *pay=button(panel,box(129,y,width-246,42),@"记还款",ORANGE,16,self,@selector(repay),0);
        pay.backgroundColor=alpha(ORANGE,.10);roundView(pay,20);
    }else label(panel,box(129,y,width-246,42),kindTitle(accountKind(opened)),14,.1,MUTED,1);
    button(panel,box(width-111,y,94,42),@"编辑账户",ORANGE,15,self,@selector(updateAccount),0);y+=50;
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
    double x=scale*grid.w/(width-38),y=scale*grid.h/cardH,a=degrees*.01745329252;
    return (CGAffineTransform){x*cos(a),x*sin(a),-y*sin(a),y*cos(a),0,0};
}
- (void)position:(RZPass *)b compact:(BOOL)compact inspecting:(BOOL)on{
    BOOL active=on&&EQ(b.key,opened);
    BOOL small=compact&&!active;
    double depth=lo(2,b.tag),rim=14*hi(0,lo(2,(long)names.count-1));
    if(active){
        b.center=(CGPoint){width*.5,top+70+cardH*.5};b.transform=transform(0,1,0,0);
    }else if(compact){
        b.center=walletSlot(grid,b.tag);b.transform=[self compactTransform:on?.94:1 tilt:0];
    }else{
        double s=b.tag<3?1-.062*depth:.79;
        double y=firstY+rim+(b.tag<3?-14*depth:7);
        b.center=(CGPoint){width*.5,y+cardH*s*.5};b.transform=transform(0,s,0,0);
    }
    b.alpha=!on||active?1:0;
    b.full.alpha=small?0:1;b.mini.alpha=small?1:0;
    b.layer.shadowOpacity=small?.12:.19;
}
- (void)arrange:(BOOL)animate{
    BOOL on=opened!=nil,deck=expanded&&names.count>1,folded=!deck&&names.count>1;
    BOOL foldMotion=!on&&panel.hidden&&animate;
    long last=(long)hi(0,(long)names.count-1);
    double end=deck?walletSlot(grid,last).y+grid.h*.5:firstY+cardH+14*lo(last,2);
    double oldY=scroll.contentOffset.y;
    hasFooter=deck&&end+bottom+16>height;
    [self finish:on?top+82+cardH+H(panel):end+(hasFooter?54:0)];
    placeScroll(scroll,on||folded?0:scrollY);
    double shiftY=scroll.contentOffset.y-oldY;
    footer.frame=box(19,end+5,width-38,46);
    foldLabel.text=names.count<=1?@"":deck?@"收起":@"展开";
    chevron.hidden=names.count<=1;
    fold.accessibilityLabel=F(@"%@ %lu 个账户",foldLabel.text,names.count);
    // Front-to-back order is fixed while the passes unfold. A selected
    // pass is elevated only when the grid has no intersections.
    if(!on&&panel.hidden)for(long i=(long)passes.count-1;i>=0;i--)[scroll bringSubviewToFront:passes[i]];
    if(on)panel.hidden=NO;
    double time=animate&&easeOn()?(foldMotion?.415:.36):0;
    [UIView animateWithDuration:time delay:0 usingSpringWithDamping:.9 initialSpringVelocity:0 options:6 animations:^{
        self->worth.alpha=self->fold.alpha=on?0:1;
        self->footer.alpha=self->hasFooter&&!on?1:0;
        self->chevron.transform=transform(deck?180:0,1,0,0);
        self->panel.alpha=on?1:0;
        self->panel.transform=transform(0,1,0,on?0:24);
    } completion:^(BOOL ok){if(ok&&!self->opened)self->panel.hidden=YES;}];
    for(RZPass *b in passes){
        BOOL active=EQ(b.key,opened);
        if(on&&active)[scroll bringSubviewToFront:b];
        b.userInteractionEnabled=on?active:!folded||!b.tag;
        b.accessibilityLabel=folded?fold.accessibilityLabel:F(@"%@，%@",accountDisplay(b.key),fundText(b.key));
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
    expanded=!expanded;scrollY=0;[self arrange:YES];feedback();
}
- (void)tapped:(RZPass *)b{
    if(held||settling)return;
    if(opened){[self collapse];return;}
    if(!expanded&&names.count>1){[self toggleDeck];return;}
    scrollY=scroll.contentOffset.y;opened=b.key;
    [self drawInfo];panel.alpha=0;[self arrange:YES];feedback();
}
- (void)collapse{if(!opened)return;opened=nil;[self arrange:YES];feedback();}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    if(held||settling)return NO;
    if([g isKindOfClass:[UILongPressGestureRecognizer class]])return !opened&&expanded&&passes.count>1;
    if(!opened||scroll.contentOffset.y>.5||!EQ(((RZPass *)g.view).key,opened))return NO;
    CGPoint v=[(UIPanGestureRecognizer *)g velocityInView:self.view];
    return v.y>fabs(v.x);
}
- (void)slide:(UIPanGestureRecognizer *)g{
    double delta=hi(0,[g translationInView:self.view].y);
    if(g.state<=2){
        double y=120*delta/(delta+120);
        g.view.transform=transform(0,1-y*.00045,0,y);
        panel.alpha=1-y/125;panel.transform=transform(0,1,0,y*.45);return;
    }
    if(g.state==3&&(delta>75||[g velocityInView:self.view].y>450))[self collapse];else [self arrange:YES];
}
- (void)moveHeld{
    if(!held)return;
    double x=hi(grid.w*.44,lo(width-grid.w*.44,finger.x-anchor.x));
    double y=hi(firstY+grid.h*.35,lo(walletSlot(grid,(long)passes.count-1).y+grid.h*.15,finger.y+scroll.contentOffset.y-anchor.y));
    held.center=(CGPoint){x,y};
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
    if(scrollLimit(scroll)<=0)return;
    double speed=hi(0,finger.y-(height-bottom-50))-hi(0,top+66-finger.y);
    if(!speed)return;
    placeScroll(scroll,scroll.contentOffset.y+dt*lo(680,hi(-680,speed*8)));
    [self moveHeld];
}
- (void)liftCard:(RZPass *)b at:(CGPoint)point{
    held=b;destination=b.tag;finger=point;
    anchor=(CGPoint){point.x-b.center.x,point.y+scroll.contentOffset.y-b.center.y};
    [scroll bringSubviewToFront:b];impact();
    [UIView animateWithDuration:easeOn()?.2:0 delay:0 usingSpringWithDamping:.86 initialSpringVelocity:0 options:6 animations:^{
        b.transform=[self compactTransform:easeOn()?1.055:1 tilt:easeOn()?-.85:0];
        b.layer.shadowOpacity=.32;b.layer.shadowRadius=20;
    } completion:nil];
    previousTime=CACurrentMediaTime();
    edgeClock=[CADisplayLink displayLinkWithTarget:self selector:@selector(edgeScroll:)];
    [edgeClock addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
}
- (void)releaseCard:(BOOL)save{
    [edgeClock invalidate];edgeClock=nil;
    if(!held)return;
    RZPass *b=held;held=nil;
    long from=b.tag,to=save?destination:from;
    NSArray *prior=passes;
    if(from!=to){
        passes=[passes mutableCopy];[passes removeObjectAtIndex:from];[passes insertObject:b atIndex:to];
        for(long i=0;i<passes.count;i++)((RZPass *)passes[i]).tag=i;
    }
    settling=YES;scrollY=scroll.contentOffset.y;
    NSArray *ordered=passes;
    [UIView animateWithDuration:easeOn()?.29:0 delay:0 usingSpringWithDamping:.85 initialSpringVelocity:0 options:6 animations:^{
       b.transform=[self compactTransform:1 tilt:0];b.layer.shadowOpacity=.12;b.layer.shadowRadius=9;
       for(RZPass *v in ordered)v.center=walletSlot(self->grid,v.tag);
    } completion:^(BOOL ok){
       // Geometry has settled before the ledger is serialized. No z-order
       // change, snapshot replacement or view rebuild on the landing frame.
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
    }];
    if(save)feedback();
}
- (void)reorder:(UILongPressGestureRecognizer *)g{
    if(opened||!expanded)return;
    CGPoint point=[g locationInView:self.view];point.y-=scroll.frame.origin.y;
    if(g.state==1){[self liftCard:(RZPass *)g.view at:point];return;}
    if(!held)return;
    if(g.state==2){finger=point;[self moveHeld];return;}
    [self releaseCard:g.state==3];
}
- (void)viewDidDisappear:(BOOL)animated{
    [super viewDidDisappear:animated];[self releaseCard:NO];
}
@end
