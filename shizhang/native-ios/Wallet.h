#pragma once
#import "WalletLayout.h"
#import "SavingsSheet.h"
#import "Goals.h"
#import "ReconcileSheet.h"
#import "AccountManager.h"
#import "WorthSheet.h"
#import "CreditPanel.h"
static UILabel *walletFigure(UIView *host,CGRect frame,NSString *value,double size,UIColor *ink){
    return amountLabel(host,frame,value,size,RZHeavy,ink,0);
}
// One view per account throughout folding, inspecting and reordering.
@interface RZPass:RZPressButton {
@public
    RZStackPose pose,origin;
    double rowHeight,badgeSide,artWidth,revealed;
}
@property(copy) NSString *key;
@property(strong) RZPassArtwork *art;
@property(strong) UIView *full,*printing,*mini,*shadow,*peek,*identity,*badge,*glint,*backFace;
@property(strong) UILabel *valueLabel;
@end
@implementation RZPass
@end
// The bitmap and grain samples are held only during the committed removal.
@interface RZWalletDust:UIView {
@public
    UIImage *face;
    NSMutableData *samples,*seeds;
    double progress,cardWidth,cardHeight;
}
- (BOOL)prepare:(UIImage *)image;
@end
@implementation RZWalletDust
- (BOOL)prepare:(UIImage *)image{
    if(!image.CGImage)return NO;
    face=image;cardWidth=image.size.width;cardHeight=image.size.height;
    self.opaque=NO;self.userInteractionEnabled=NO;
    samples=[NSMutableData dataWithLength:RZDustCount*4];
    seeds=[NSMutableData dataWithLength:RZDustCount*sizeof(RZGrain)];
    CGColorSpaceRef rgbSpace=CGColorSpaceCreateDeviceRGB();
    if(!rgbSpace)return NO;
    CGContextRef bitmap=CGBitmapContextCreate(samples.mutableBytes,RZDustColumns,RZDustRows,8,
        RZDustColumns*4,rgbSpace,0x4001);
    CGColorSpaceRelease(rgbSpace);if(!bitmap)return NO;
    CGContextDrawImage(bitmap,box(0,0,RZDustColumns,RZDustRows),image.CGImage);
    CGContextRelease(bitmap);
    RZGrain *grains=seeds.mutableBytes;
    for(int i=0;i<RZDustCount;i++)grains[i]=walletGrain(i,cardWidth);
    return YES;
}
- (void)drawRect:(CGRect)rect{
    CGContextRef ctx=UIGraphicsGetCurrentContext();if(!ctx||!face)return;
    double w=cardWidth,h=cardHeight,pad=(W(self)-w)*.5,t=progress;
    if(t<.62){
        CGContextSaveGState(ctx);
        UIBezierPath *cut=[UIBezierPath bezierPath];
        [cut moveToPoint:(CGPoint){pad,pad}];[cut addLineToPoint:(CGPoint){pad+w,pad}];
        for(int i=RZDustColumns;i>=0;i--){
            double x=w*i/RZDustColumns;
            double y=h*walletClamp(1-t/.54+walletDustEdge(x-w*.5)+.028);
            [cut addLineToPoint:(CGPoint){pad+x,pad+y}];
        }
        [cut closePath];[cut addClip];[face drawInRect:box(pad,pad,w,h)];CGContextRestoreGState(ctx);
    }
    const unsigned char *rgba=samples.bytes;
    const RZGrain *grains=seeds.bytes;
    for(int i=0;i<RZDustCount;i++){
        RZGrain g=grains[i];double f=(t-g.delay)/g.life;
        const unsigned char *color=rgba+i*4;
        if(f<=0||f>=1||color[3]<32)continue;
        double x=pad+w*((i%RZDustColumns+.5)/RZDustColumns)+g.dx*f*(1-.24*f);
        double y=pad+h*((i/RZDustColumns+.5)/RZDustRows)+g.dy*f+156*f*f;
        double side=g.size*(1-.92*f*f);
        CGContextSetRGBFillColor(ctx,color[0]/255.,color[1]/255.,color[2]/255.,walletClamp(1.48-f*1.54)*color[3]/255.);
        CGContextFillRect(ctx,box(x-side*.5,y-side*.5,side,side));
    }
}
@end
// The plane spans the entire scroll view, with no mask or background.
// Empty space passes touches through to the controls below the plane.
@interface RZCardPlane:UIView
@end
@implementation RZCardPlane
- (UIView *)hitTest:(CGPoint)p withEvent:(UIEvent *)event{
    UIView *hit=[super hitTest:p withEvent:event];
    return hit==self?nil:hit;
}
@end

@interface LedgerWallet:LedgerScreen<UIGestureRecognizerDelegate,UIScrollViewDelegate,RZSavingsResult,RZWalletPreferenceTarget> {
    NSArray *names;
    NSMutableArray *passes;
    UIView *overviewBar,*worth,*panel;
    UIButton *fold,*footer;
    NSString *opened,*added,*focused,*walletDate,*openedOffsetKey;
    BOOL expanded,settling,hasFooter;
    double firstY,cardH,scrollY,openedScrollY;
    RZWalletGrid grid;
    RZCardPlane *pile;
    RZPass *held;
    long destination;
    CGPoint finger,anchor,lastFinger,grip;
    double previousTime,liftTime,sortOrigin,scrollAfter,gripScale;
    double pitch,roll,yaw,pitchRate,rollRate,yawRate;
    BOOL dragBegan;
    CADisplayLink *edgeClock;
    RZWalletStack stack;
    RZWalletPull pull;
    CGPoint touchStart;
    CADisplayLink *deckClock;
    CADisplayLink *insertClock;
    double insertStart,oldGridOffset;
    BOOL insertLanded;
    UIView *insertStage,*editorLayer,*insertPreview;
    RZStackPose insertSource;
    RZPass *incoming;
    NSArray *oldNames;
    long oldFront;
    RZWalletStack oldStack;
    RZWalletGlide deckGlide;
    double deckPosition,deckStart;
    long warmSerial;
    long front,grabbed,pendingSeat;
    BOOL deckMoving,landingPending,overTrash,dragFolded,visitedTrash;
    UILabel *accountCount;
    UILabel *trashTitle,*trashDetail;
    double liftClearance;
    BOOL trayArmed;
    BOOL horizontal;
    UIView *turnStage,*shadeLayer,*curtain;
    RZPass *turnCard;
    CADisplayLink *turnClock;
    RZStackPose turnSource;
    double turnProgress,turnInitial,turnGoal,turnStart,turnDuration,detailOffset,turnOffset;
    NSArray *turnPeers;
    BOOL turningGrid,turnRaised,turnWasOpening;
    UIView *trash,*trashBadge;
    UIImageView *trashIcon;
    CGPoint trashCenter;
    double trashWidth;
    RZPass *departing;
    CADisplayLink *removalClock;
    BOOL removalImpact;
    RZWalletDust *debris;
    NSDictionary *beforeRemoval,*afterRemoval;
    double departureTime;
}
- (BOOL)refreshClosingDate:(NSString *)date;
- (void)stopDeck;
- (void)stopInsertion;
- (void)position:(RZPass *)b compact:(BOOL)compact inspecting:(BOOL)on;
- (void)orderStack;
- (void)prepareBack:(RZPass *)card;
- (void)renderPass:(RZPass *)b pose:(RZStackPose)p mini:(double)mini back:(BOOL)back;
- (void)paintInsertion:(double)elapsed;
- (void)focusAccount:(long)index velocity:(double)speed;
- (void)cancelHold;
- (void)discardTurn;
- (void)arrange:(BOOL)animate;
- (void)collapse;
@end
@implementation LedgerWallet
- (void)viewDidLoad{[super viewDidLoad];self.title=@"钱包";}
- (BOOL)scrollBelowStatusBar{return YES;}
- (void)scrollViewDidScroll:(UIScrollView *)v{
    if(v!=scroll||turnStage)return;
    if(opened){
        if(v.dragging||v.decelerating){openedOffsetKey=opened;openedScrollY=v.contentOffset.y;}
        return;
    }
    if(!expanded||!overviewBar)return;
    double y=walletHeaderOffset(grid,v.contentOffset.y,height,bottom);
    overviewBar.center=(CGPoint){width*.5,firstY*.5+y};
    if(v.dragging||v.decelerating)scrollY=v.contentOffset.y;
}
- (void)contents:(RZPass *)b{
    NSString *a=b.key,*name=accountDisplay(a),*value=cardBalance(a),*unit=cardCurrency(a);
    NSDictionary *spec=accountInfo(a);
    id cover=cardCover(spec);
    UIColor *ink=passInk(spec,a,cover),*muted=alpha(ink,.85);
    double w=W(b),h=H(b),sw=grid.w,sh=grid.h;
    // The explicit path casts the shadow. A second solid card underneath
    // would fill the partially covered pixels along the rotated silhouette.
    b.layer.allowsEdgeAntialiasing=YES;
    b.shadow=block(b,b.bounds,CLEAR,RZRadiusCard);b.shadow.userInteractionEnabled=NO;
    roundedShadow(b.shadow,RZRadiusCard,9,4,.19);
    b->artWidth=expanded&&!opened?sw:w;
    b.art=passArtwork(b,b.bounds,spec,a,cover,b->artWidth);
    b.pressSurface=b.art;
    b.art.layer.allowsEdgeAntialiasing=YES;
    // Keep the chip, caption, balance and activity count on every visible
    // card. Only the compact balance and the type badge share a header slot.
    b.printing=block(b.art,b.bounds,CLEAR,0);b.printing.userInteractionEnabled=NO;
    b.full=block(b.art,box(0,0,w,55),CLEAR,0);b.full.userInteractionEnabled=NO;
    b.identity=block(b.art,box(0,0,w,55),CLEAR,0);
    b.badge=passBrand(b.identity,spec,a,20,14,32,ink);
    b.valueLabel=printPass(b.printing,b.identity,b.full,spec,a,name,unit,value,passCount(a),knownAccount(a),ink);

    // The identity stays fixed during a deal. Only the right-hand secondary
    // amount and the detailed front printing exchange visibility.
    NSString *summary=F(@"%@ %@",unit,value);
    UILabel *rear=amountLabel(b.art,box(w*.44+34,8,w*.56-54,42),summary,15,.41,ink,2);
    rear.minimumScaleFactor=.48;b.peek=rear;b.peek.alpha=0;
    b.glint=block(b.art,box(-w,0,w,h),CLEAR,0);
    CAGradientLayer *shine=gradient(b.glint,CLEAR,CLEAR,0);
    shine.colors=@[(__bridge id)CLEAR.CGColor,(__bridge id)alpha(WHITE,.22).CGColor,(__bridge id)CLEAR.CGColor];
    shine.startPoint=(CGPoint){.25,.36};shine.endPoint=(CGPoint){.75,.64};
    b.glint.alpha=0;
    b.accessibilityLabel=F(@"%@，%@",name,summary);
    UIView *mini=block(b,box((w-sw)*.5,(h-sh)*.5,sw,sh),CLEAR,0);
    mini.userInteractionEnabled=NO;b.mini=mini;
    double icon=sh>=100?26:22,left=sw>=175?14:11;
    passBrand(mini,spec,a,left,left,icon,ink);
    label(mini,box(left+icon+7,left,sw-2*left-icon-7,icon),name,sw>=170?16:15,.5,ink,0);
    BOOL known=knownAccount(a);
    label(mini,box(left,sh-left-23,30,22),unit,11.5,.45,muted,0);
    UILabel *compact=amountLabel(mini,box(left+33,sh-left-30,sw-2*left-33,32),value,known?(sw>=170?20:17):15,.53,known?ink:muted,0);
    compact.minimumScaleFactor=.52;
    mini.transform=transform(0,w/sw,0,0);
}
- (void)overview:(RZWalletOverview)layout{
    RZNetWorth value=netWorth();
    NSInteger urgent=0;NSString *now=today();
    for(NSString *key in accounts()){
        if(!creditType(accountKind(key)))continue;
        NSDictionary *bill=creditStatementOn(key,now);
        if(text(bill[@"due"]).length&&civilDay(bill[@"due"])-civilDay(now)<=3&&outstandingCredit(key,bill)>0)urgent++;
    }
    double w=W(worth),split=layout.divider,h=layout.summary-split,half=w*.5;
    NSInteger saved=totalInGoals();
    NSString *goal=F(@"存钱 %@",money(saved));
    for(NSDictionary *plan in savingPlans())if([text(plan[@"reason"]) containsString:@"跳过"]){goal=@"存钱 · 计划有跳过";break;}
    double goalWidth=[goal sizeWithAttributes:@{NSFontAttributeName:rzFont(RZTypeNote,RZSemibold)}].width;
    NSString *alert=urgent&&value.missing?F(@"临期%ld · 待填%ld",(long)urgent,(long)value.missing):
        urgent?F(@"临期 %ld",(long)urgent):value.missing?F(@"待填 %ld",(long)value.missing):@"";
    RZNetHeader header=walletNetHeader(w,layout,goalWidth,(urgent>0)+(value.missing>0));
    double pad=header.pad,head=header.center-11;
    UIView *summary=block(worth,box(0,0,w,layout.summary),CLEAR,0);
    elevatedStyle(summary,RZRadiusCard,RZCardShadow);
    NSString *net=value.known?money(value.net):value.missing?@"待填写余额":@"暂无计入账户";
    NSString *assets=value.known?money(value.assets):@"—",*debt=value.known?money(value.liabilities):@"—";
    label(summary,box(pad,head,46,22),@"净资产",RZTypeNote,RZMedium,MUTED,0);
    glyph(summary,box(pad+48,head,18,22),@"chart.xyaxis.line",14,ORANGE);
    if(alert.length){
        UIColor *ink=urgent?semantic(RZNegative):ORANGE;
        UIView *warning=badgeSurface(summary,box(pad+74,header.center-10,header.alertW,20),ink);
        label(warning,box(4,0,header.alertW-8,20),alert,RZTypeSmall,RZSemibold,ink,1);
    }
    walletFigure(summary,box(pad,header.netY,w-2*pad,header.netH),net,
        value.known?lo(RZTypeHero,header.netH*.82):RZTypeAmount,value.known?INK:MUTED);
    block(summary,box(pad,split,w-2*pad,RZStroke),hairlineColor(),0).userInteractionEnabled=NO;
    block(summary,box(half,split+14,RZStroke,h-28),hairlineColor(),0).userInteractionEnabled=NO;
    // Switch both columns together so long balances never shift just one baseline.
    double column=half-2*pad;
    NSDictionary *style=@{NSFontAttributeName:rzFont(RZTypeValue,RZBold)};
    BOOL wrap=hi([assets sizeWithAttributes:style].width,[debt sizeWithAttributes:style].width)>column-46;
    for(int i=0;i<2;i++){
        double x=i*half+pad;
        NSString *amount=i?debt:assets;
        UIColor *ink=i&&value.liabilities&&!Hidden?receiptTint(NO):value.known?INK:MUTED;
        label(summary,box(x,split+(wrap?2:0),44,wrap?17:h),i?@"总负债":@"总资产",RZTypeCaption,RZMedium,MUTED,0);
        amountLabel(summary,box(x+(wrap?0:46),split+(wrap?19:0),column-(wrap?0:46),wrap?22:h),
                    amount,RZTypeValue,RZBold,ink,0);
    }
    tap(summary,summary.bounds,F(@"净资产 %@，总资产 %@，总负债 %@，%@，查看趋势",net,assets,debt,alert),self,@selector(worthChart),0);
    double span=header.stashW;
    RZPressButton *stash=tap(summary,box(header.stashX,0,span,RZAction),goal,self,@selector(goals),0);
    stash.pressStyle=RZPressKey;
    UIView *pill=block(stash,box(0,header.center-14,span,28),selectionTint(),14);
    pill.userInteractionEnabled=NO;
    if(!Hidden&&goalWidth*.72>span-34&&[goal containsString:@"¥"])
        goal=F(@"存钱 %@",worthTickLabel(saved,0,NO));
    UILabel *title=label(pill,box(11,0,span-34,28),goal,RZTypeNote,RZSemibold,ORANGE,1);
    title.minimumScaleFactor=.55;
    glyph(pill,box(span-21,0,13,28),@"chevron.right",11,ORANGE);
}
- (void)worthChart{if(!held&&!settling&&!opened)openWorthTrend(self,nil);}
- (void)accountChart{if(opened&&!turnStage)openWorthTrend(self,opened);}
- (void)manageCards{if(!held&&!settling&&!opened)showWalletPreferences(self,nil);}
- (void)cardSettings{if(opened&&!turnStage)showWalletPreferences(self,opened);}
- (void)walletOptionsChanged:(BOOL)reordered{
    if(opened&&walletHidden(opened)){opened=nil;scrollY=0;}
    if(reordered){focused=visibleWalletAccounts().firstObject;scrollY=0;}
    [self reload];
}
- (void)draw{
    walletDate=today();
    if(turnStage&&turnProgress<.5)opened=nil;
    [self discardTurn];[self stopInsertion];
    [removalClock invalidate];removalClock=nil;departing=nil;removalImpact=NO;
    [debris removeFromSuperview];debris=nil;trashTitle=nil;trashIcon=nil;trashBadge=nil;
    scroll.userInteractionEnabled=YES;
    [self stopDeck];[trash removeFromSuperview];trash=nil;overTrash=NO;
    [edgeClock invalidate];edgeClock=nil;held=nil;settling=NO;
    [self showHeader:RZWalletTab title:@"钱包"];names=visibleWalletAccounts();passes=[NSMutableArray new];
    BOOL canFold=names.count>=2;
    UIView *actions=glassActions(pageHeader,canFold?3:2);
    glassButton(actions,0,Hidden?@"eye.slash":@"eye",Hidden?@"显示金额":@"隐藏金额",self,@selector(hide));
    fold=canFold?glassButton(actions,1,@"square.grid.2x2",@"展开全部账户",self,@selector(toggleDeck)):nil;
    glassButton(actions,canFold?2:1,@"plus",@"新建账户",self,@selector(newAccount));
    if(opened&&![names containsObject:opened])opened=nil;
    BOOL insert=added&&[names containsObject:added];
    if(insert){focused=added;opened=nil;scrollY=0;}
    if(names.count<2)expanded=NO;
    added=nil;
    double w=width-2*RZInset;
    cardH=w/1.605;
    RZWalletOverview layout=walletOverview(top+RZPageTop,height,bottom);
    firstY=layout.first;
    grid=walletGrid(width,firstY);
    stack=walletStack(firstY,cardH,height,bottom,(long)names.count);
    if(![names containsObject:focused?:@""])focused=names.firstObject;
    front=focused?(long)[names indexOfObject:focused]:0;
    // A solid stationary header covers the scrolling rows. Keep it in the
    // same plane so a lifted card and the detail transition can pass above it.
    overviewBar=block(nil,box(0,0,width,firstY),pageTint(),0);
    worth=block(overviewBar,box(RZInset,top+RZPageTop,w,firstY-top-RZPageTop),CLEAR,0);
    [self overview:layout];
    UIButton *manage=tap(worth,box(0,layout.actions,w,RZAccountHeading),@"管理账户，显示、排序和默认账户",self,@selector(manageCards),0);
    label(manage,box(2,0,67,RZAccountHeading),@"我的账户",RZTypeBody,RZSemibold,INK,0);
    accountCount=label(manage,box(73,0,w-144,RZAccountHeading),@"",RZTypeNote,RZMedium,MUTED,0);
    label(manage,box(w-58,0,40,RZAccountHeading),@"管理",RZTypeNote,RZSemibold,ORANGE,2);
    glyph(manage,box(w-14,0,14,RZAccountHeading),@"chevron.right",11,ORANGE);
    panel=block(scroll,box(0,0,width,1),pageTint(),0);panel.hidden=YES;panel.alpha=0;
    pile=[[RZCardPlane alloc]initWithFrame:scroll.bounds];
    [scroll addSubview:pile];pile.clipsToBounds=NO;
    [pile addSubview:overviewBar];scroll.delegate=self;
    for(long i=0;i<names.count;i++){
       RZPass *b=[[RZPass alloc]initWithFrame:box(RZInset,firstY,w,cardH)];
       b.key=names[i];b.tag=i;[b addTarget:self action:@selector(tapped:) forControlEvents:tapEvent];
       [pile addSubview:b];[passes addObject:b];
       b.alpha=0;
       UILongPressGestureRecognizer *lp=[[UILongPressGestureRecognizer alloc]initWithTarget:self action:@selector(reorder:)];
       lp.minimumPressDuration=.32;lp.allowableMovement=10;lp.delegate=self;[b addGestureRecognizer:lp];
    }
    // Keep the active drag on a stable viewport as passes leave the stack.
    UIPanGestureRecognizer *drag=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(slide:)];
    drag.maximumNumberOfTouches=1;drag.delegate=self;[pile addGestureRecognizer:drag];
    [scroll.panGestureRecognizer requireGestureRecognizerToFail:drag];
    footer=button(scroll,box(RZInset,0,w,46),@"收起卡片",ORANGE,15,self,@selector(toggleDeck),0);
    if(!names.count){
        UIView *emptyCard=block(scroll,box(RZInset,firstY,w,hi(96,lo(172,stack.end-firstY))),plain(),RZRadiusCard);
        BOOL hidden=accounts().count>0;
        emptyState(emptyCard,emptyCard.bounds,hidden?@"eye.slash":@"wallet.bifold",hidden?@"所有卡片已隐藏":@"还没有账户",
            hidden?@"可在账户管理中重新显示卡片":@"添加常用的现金、银行卡或支付账户",
            hidden?@"管理账户":@"新建账户",self,hidden?@selector(manageCards):@selector(newAccount));
    }
    if(opened)[self drawInfo];
    [self arrange:NO];
    if(insert&&easeOn()&&self.view.window&&insertStage){
        incoming=passes[front];[self prepareBack:incoming];
        for(RZPass *peer in passes)if(peer!=incoming){
            NSUInteger i=[oldNames indexOfObject:peer.key];
            if(i<oldNames.count){
                peer->origin=expanded?walletMiniPose(grid,i,width):walletPose(oldStack,i,oldFront,1);
                if(expanded)peer->origin.center-=oldGridOffset;
            }else{peer->origin=peer->pose;peer->origin.alpha=0;}
        }
        [insertStage addSubview:incoming];[incoming addSubview:insertPreview];
        insertPreview.frame=incoming.bounds;
        [HapticsManager prepareLanding];insertLanded=NO;settling=YES;
        scroll.scrollEnabled=NO;[self paintInsertion:0];insertStart=CACurrentMediaTime();
        insertClock=motionClock(self,@selector(advanceInsertion:));
    }else if(insertStage){
        [insertStage removeFromSuperview];insertStage=editorLayer=insertPreview=nil;oldNames=nil;
    }
}
- (void)paintInsertion:(double)elapsed{
    if(!incoming)return;
    double t=walletClamp(elapsed/walletInsertSeconds),dt=elapsed-walletContactSeconds;
    RZStackPose target=expanded?walletMiniPose(grid,front,width):walletPose(stack,front,front,1);
    RZStackPose p=walletArrival(insertSource,target,(width-18)/(width-2*RZInset),height*(expanded?.405:.434),elapsed,expanded);
    editorLayer.alpha=1-walletRange(t,.08,.52);
    if(t>=.53&&editorLayer){[editorLayer removeFromSuperview];editorLayer=nil;}
    [self renderPass:incoming pose:p mini:expanded&&t>=.5?1:0 back:cos(p.yaw)<0];
    insertPreview.alpha=1-walletRange(t,.10,.30);
    for(RZPass *peer in passes){
        if(peer==incoming)continue;
        RZStackPose end=expanded?walletMiniPose(grid,peer.tag,width):walletPose(stack,peer.tag,front,1);
        RZStackPose old=peer->origin;
        if(!old.alpha&&!end.alpha)continue;
        if(expanded&&old.center>height+cardH&&end.center>height+cardH)continue;
        double wait=expanded?.27+.028*lo(7,peer.tag):.37+.035*hi(0,4-end.depth);
        double u=walletRange(elapsed,wait,wait+(expanded?.45:.476));
        RZStackPose pose=u>=1?end:walletBlend(old,end,u);
        if(dt>=0&&end.alpha)pose=expanded?walletGridImpact(end,grid,dt):walletPressed(end,dt);
        [self renderPass:peer pose:pose mini:expanded?1:0 back:NO];
    }
}
- (void)stopInsertion{
    if(!insertClock)return;
    [insertClock invalidate];insertClock=nil;
    if(incoming&&[passes containsObject:incoming]){
        [insertPreview removeFromSuperview];[pile addSubview:incoming];
        for(RZPass *b in passes)[self position:b compact:expanded inspecting:NO];
        if(expanded)[pile bringSubviewToFront:overviewBar];else [self orderStack];
    }
    [insertStage removeFromSuperview];insertStage=editorLayer=insertPreview=nil;
    incoming=nil;oldNames=nil;settling=NO;scroll.scrollEnabled=expanded||names.count<2;
}
- (void)advanceInsertion:(CADisplayLink *)clock{
    if(clock!=insertClock)return;
    double elapsed=clock.targetTimestamp-insertStart;
    if(!self.view.window||!easeOn()||!cueForeground)elapsed=walletInsertEnd;
    if(!insertLanded&&elapsed>=walletContactSeconds){
        insertLanded=YES;
        if(self.view.window&&cueForeground)cardLanded();
    }
    [self paintInsertion:elapsed];
    if(elapsed>=walletInsertEnd){
        [self stopInsertion];[self queueCards:.08];
    }
}
- (void)hide{
    if(held||settling||turnStage||departing||self.presentedViewController)return;
    if(opened){openedOffsetKey=opened;openedScrollY=scroll.contentOffset.y;}
    else scrollY=scroll.contentOffset.y;
    if(!setAmountsHidden(!Hidden)){notice(self,@"金额显示设置未保存",ReadError?:@"请检查本机剩余空间。");return;}
    [self reload];showResult(Hidden?@"金额已隐藏":@"金额已显示");
}
- (void)newAccount{
    if(held||settling||turnStage||departing||self.presentedViewController)return;
    [saveConfirmation expire];feedback();
    RZAccount *editor=[RZAccount new];__weak LedgerWallet *weak=self;
    editor->prepareArrival=^(UIView *preview,UIView *sheet){
        LedgerWallet *w=weak;if(!w||!w.view.window)return;
        w->generation=Generation;
        w->oldNames=[w->names copy];w->oldFront=w->front;w->oldStack=w->stack;
        w->oldGridOffset=w->opened?w->scrollY:w->scroll.contentOffset.y;
        CGPoint point=[preview convertPoint:(CGPoint){W(preview)*.5,H(preview)*.5} toView:w.view];
        double bar=w->scroll.frame.origin.y;
        w->insertSource=(RZStackPose){point.x-w->width*.5,point.y-bar,W(preview)/(w->width-2*RZInset),0,0,0,1,0,1,0};
        UIView *thumb=[preview snapshotViewAfterScreenUpdates:YES];preview.hidden=YES;
        UIView *image=[sheet snapshotViewAfterScreenUpdates:YES];preview.hidden=NO;
        CGPoint base=[w.view convertPoint:(CGPoint){0,bar} toView:AppWindow];
        w->insertStage=block(AppWindow,box(base.x,base.y,w->width,w->height),CLEAR,0);
        w->editorLayer=block(w->insertStage,box(0,-bar,w->width,H(w.view)),alpha(semantic(RZScrim),.23),0);
        if(image){
            CGPoint at=[sheet convertPoint:(CGPoint){0,0} toView:w->editorLayer];
            wrapSnapshot(w->editorLayer,box(at.x,at.y,W(sheet),H(sheet)),image,inheritedCornerRadius(sheet,RZRadiusSheet),3,NO);
        }
        w->insertPreview=thumb?:block(nil,preview.bounds,CLEAR,0);
    };
    editor->callback=^(NSString *key){LedgerWallet *w=weak;if(w)w->added=key;};
    showSheet(self,editor);
}
- (void)repay{if(opened&&!turnStage)openCycleRepayment(self,opened,creditStatement(opened));}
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
- (void)savedDestinations{
    if(!opened||turnStage||self.presentedViewController)return;
    NSString *account=opened;
    NSArray *sources=releaseSources(account,nil,nil);
    if(!sources.count){notice(self,@"暂无可取回的留存",@"请核对存钱目标和已移出的存款账户。");return;}
    UIAlertController *list=[UIAlertController alertControllerWithTitle:F(@"%@ · 已存金额",accountDisplay(account))
        message:@"选择一项，查看或取回这个账户的留存。" preferredStyle:0];
    for(NSDictionary *source in sources){
        NSString *title=F(@"%@ · %@  %@",source[@"goal"]?@"目标":@"存款",source[@"name"],money(N(source[@"amount"])));
        [list addAction:[UIAlertAction actionWithTitle:title style:0 handler:^(UIAlertAction *action){
            if(!EQ(account,self->opened)||![releaseSources(account,nil,nil) containsObject:source]){
                [self reload];notice(self,@"留存已变化",@"请重新选择取回来源。");return;
            }
            [saveConfirmation expire];
            RZSavingsSheet *sheet=[RZSavingsSheet new];
            sheet->sourceAccount=account;sheet->goalID=source[@"goal"];sheet->target=source[@"target"];
            sheet->withdrawal=YES;showSheet(self,sheet);
        }]];
    }
    [list addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [self presentViewController:list animated:easeOn() completion:nil];
}
- (void)updateAccount{if(opened)editFunds(self,opened,nil);}
- (void)reconcile{if(opened&&!turnStage)openBalanceCheck(self,opened);}
- (NSArray *)related:(NSUInteger)limit{
    NSArray *history=rowsForAccount(opened);
    return history.count<=limit?history:[history subarrayWithRange:(NSRange){0,limit}];
}
- (void)showAll{openList(self,[self related:ROWS.count],accountDisplay(opened));}
- (void)drawInfo{
    empty(panel);panel.hidden=NO;
    NSUInteger count=rowsForAccount(opened).count;
    NSArray *rs=[self related:(NSUInteger)lo(15,count)];
    double w=width-2*RZInset;
    BOOL deposit=savingsType(accountKind(opened)),credit=creditType(accountKind(opened));
    UIView *actions=block(panel,box(RZInset,0,w,50),CLEAR,0);
    double outer=lo(112,(w-78)*.5);
    UIButton *back=tap(actions,box(0,0,outer,46),@"返回全部账户",self,@selector(collapse),0);
    glyph(back,box(0,0,17,46),@"chevron.left",14,ORANGE);
    label(back,box(20,0,outer-20,46),@"全部账户",15,.24,ORANGE,0);
    UIButton *edit=tap(actions,box(w-outer,0,outer,46),@"编辑账户",self,@selector(updateAccount),0);
    glyph(edit,box(outer-86,0,20,46),@"square.and.pencil",16,ORANGE);
    label(edit,box(outer-64,0,64,46),@"编辑账户",15,.24,ORANGE,2);
    if(deposit||credit){
        UIButton *action=button(actions,box(outer,1,w-2*outer,44),deposit?@"存入":@"记还款",
                 ORANGE,15,self,deposit?@selector(savings:):@selector(repay),0);
        action.backgroundColor=selectionTint();roundView(action,RZRadiusItem);
    }else label(actions,box(outer,0,w-2*outer,46),kindTitle(accountKind(opened)),14,.16,MUTED,1);
    double y=60;
    if(credit)y=creditPanel(self,panel,opened,y,width);
    if(deposit||savedAt(opened)>0){
        BOOL goal=deposit;
        UIView *allocation=block(panel,box(RZInset,y,w,78),plain(),RZRadiusCard);
        block(allocation,box(w*.5,15,.5,48),hairlineColor(),0);
        double col=W(allocation)*.5;
        for(int j=0;j<2;j++){
            double x=14+j*col;
            NSString *title=goal?(j?@"实际转入余额":@"原账户留存"):(j?@"已存金额":@"实际余额");
            long value=goal?(j?payableFunds(opened):savedIn(opened)):(j?savedAt(opened):actualFunds(opened));
            BOOL interactive=j&&!goal&&!credit;
            label(allocation,box(x,9,col-23,23),title,13,.15,interactive?ORANGE:MUTED,0);
            amountLabel(allocation,box(x,33,col-23,31),money(value),18,.43,INK,0);
            if(interactive){
                UIButton *link=tap(allocation,box(col,0,col,78),F(@"已存金额 %@，查看留存去向",money(value)),self,@selector(savedDestinations),0);
                disclosure(link,box(col-29,9,16,23));
            }
        }
        y+=86;
        if(goal){
            button(panel,box(RZInset,y,w,44),@"取回存款",ORANGE,16,self,@selector(savings:),1);y+=48;
        }
    }
    UIView *tools=block(panel,box(RZInset,y,width-2*RZInset,3*RZFormRow),PAPER,RZRadiusCard);
    NSString *current=knownAccount(opened)?money(actualFunds(opened)):@"未设置";
    valueRow(tools,box(0,0,W(tools),RZFormRow),@"余额走势",current,RZSpaceL,self,@selector(accountChart),0);
    separator(tools,RZSpaceL,RZFormRow);
    valueRow(tools,box(0,RZFormRow,W(tools),RZFormRow),@"余额校准",@"对账与历史",RZSpaceL,self,@selector(reconcile),0);
    separator(tools,RZSpaceL,2*RZFormRow);
    NSString *scope=excludedFromWorth(opened)?@"不计入净资产":EQ(opened,Book[@"account"])?@"默认记账":@"显示与排序";
    valueRow(tools,box(0,2*RZFormRow,W(tools),RZFormRow),@"卡片设置",scope,RZSpaceL,self,@selector(cardSettings),0);
    y+=H(tools)+RZSpaceM;
    UIView *recent=block(panel,box(0,y,width,RZSectionHeight+(rs.count?RZRecordRow*rs.count+9:RZEmptyHeight)),plain(),RZSectionRadius);
    sectionTitle(recent,RZPageInset,5,lo(160,width-RZPageInset-128-RZPageInset-RZSpaceS),@"最近流水");
    if(rs.count){
        UIButton *all=tap(recent,box(width-RZPageInset-128,5,128,44),F(@"查看全部 %lu 笔流水",count),self,@selector(showAll),0);
        label(all,box(0,0,108,44),F(@"全部 %lu 笔",count),14,.22,ORANGE,2);
        disclosure(all,box(112,0,16,44));
        for(long i=0;i<rs.count;i++){
           UIView *v=block(recent,box(6,RZSectionHeight+i*RZRecordRow,width-12,RZRecordRow),CLEAR,0);
           [self row:rs[i] inView:v offset:0 split:i>0];
        }
    }else emptyState(recent,box(0,RZSectionHeight,width,RZEmptyHeight),@"list.bullet.rectangle",@"此账户还没有流水",
        @"记账时选择这个账户，流水会显示在这里",@"记一笔",self,@selector(startEntry));
    y+=H(recent);
    // Setting a frame with the prior 24pt translation in place buries
    // the controls under the card on the next inspection.
    panel.transform=transform(0,1,0,0);
    panel.frame=box(0,top+82+cardH,width,y+6);
    panel.transform=transform(0,1,0,24);
}
// Keep gestures on stable buttons. Build just the visible artwork first,
// then prepare a neighbour per idle turn and drop distant artwork.
- (void)preparePass:(RZPass *)b{
    if(!b.art)[UIView performWithoutAnimation:^{[self contents:b];}];
}
- (void)warmCards:(NSNumber *)token{
    if(N(token)!=warmSerial||!self.view.window||expanded||opened||held||settling||turnStage||deckMoving||deckClock)return;
    RZPass *next=nil;
    for(RZPass *b in passes){
        if(walletNearDeck(stack,b.tag,front)){
            if(!b.art&&!next)next=b;
        }else if(b.art&&!b.alpha){
            [b.shadow removeFromSuperview];[b.art removeFromSuperview];
            [b.mini removeFromSuperview];[b.backFace removeFromSuperview];
            b.art=nil;b.shadow=b.mini=b.full=b.printing=b.identity=b.badge=b.peek=b.glint=b.backFace=nil;b.valueLabel=nil;
        }
    }
    if(next){
        [self preparePass:next];
        [self performSelector:@selector(warmCards:) withObject:token afterDelay:.06];
    }
}
- (void)queueCards:(double)delay{
    if(expanded||opened||passes.count<=stack.peers+1)return;
    [self performSelector:@selector(warmCards:) withObject:@(++warmSerial) afterDelay:delay];
}
- (BOOL)refreshClosingDate:(NSString *)date{
    if(!width||EQ(walletDate,date))return YES;
    if(held||settling||turnStage||deckMoving||deckClock||scroll.tracking||scroll.decelerating)return NO;
    [self reload];return YES;
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];prepareCues();[self refreshClosingDate:today()];[self queueCards:.12];
}
- (void)fitHeading:(RZPass *)b amount:(double)extra{
    b.identity.transform=transform(0,1,0,(stack.heading-30)*extra);
    b.badge.transform=transform(0,1+(stack.logo/32-1)*extra,0,0);
    b.peek.transform=transform(0,1,0,(stack.heading-29)*extra);
}
- (void)renderPass:(RZPass *)b pose:(RZStackPose)p mini:(double)mini back:(BOOL)back{
    double priorFace=b->pose.face;
    b->pose=p;
    BOOL fresh=!b.art||b.alpha<=0;
    if(b.alpha!=p.alpha)b.alpha=p.alpha;
    if(p.alpha<=0)return;
    if(!b.art)[self preparePass:b];
    double desired=mini>.99?grid.w:W(b);
    if(b->artWidth!=desired){
        b->artWidth=desired;[b.art.imageLayer loadForWidth:desired];
    }
    if(fresh||priorFace!=p.face||b->rowHeight!=stack.heading||b->badgeSide!=stack.logo){
        [self fitHeading:b amount:1-p.face];
        b->rowHeight=stack.heading;b->badgeSide=stack.logo;
    }
    double identity=back?0:1-mini;
    if(b.identity.alpha!=identity)b.identity.alpha=identity;
    if(b.printing.alpha!=identity)b.printing.alpha=identity;
    b.center=(CGPoint){width*.5+p.dx,p.center};
    // At a quarter turn show a hairline of edge instead of a singular plane.
    double a=p.yaw;
    if(fabs(cos(a))<.003)a+=sin(a)>0?.004:-.004;
    b.transform3D=walletMatrix(cardH,p.scale,p.pitch,a,p.roll);
    if(b.backFace&&b.backFace.hidden==back){
        b.backFace.hidden=!back;
        b.art.hidden=back;
    }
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
    [self renderPass:b pose:walletPose(stack,slot,index,easeOn()) mini:0 back:NO];
}
- (void)orderStack{
    if(!passes.count)return;
    for(long d=stack.peers;d>=0;d--)[pile bringSubviewToFront:passes[walletSeat(stack,front,d)]];
    // Place a still-hidden incoming card above the retiring rear rows. Only
    // the two separated faces exchange their order at the half-way point.
    if(stack.count>stack.peers+1)
        [pile insertSubview:passes[walletWrap(front+1,stack.count)] belowSubview:passes[front]];
}
- (void)updateCount{
    accountCount.text=F(@"· %lu 张",names.count);
    accountCount.superview.accessibilityLabel=F(@"我的账户，%lu 张，管理账户",names.count);
}
- (void)stopDeck{
    [deckClock invalidate];deckClock=nil;deckMoving=NO;landingPending=NO;
}
- (void)resetDeck:(long)index{
    [self stopDeck];
    if(!passes.count||opened||expanded)return;
    front=walletWrap(index,stack.count);focused=names[front];deckPosition=front;
    [self orderStack];[self updateCount];
    for(RZPass *b in passes)[self stackPass:b slot:b.tag position:front];
}
- (void)paintDeck:(double)position{
    if(!passes.count||expanded||opened)return;
    long slots[RZDealLimit];
    int count=walletDealIndices(stack,deckPosition,position,slots);
    long index=walletWrap(walletAnchor(position),stack.count);
    deckPosition=position;
    if(index!=front){front=index;focused=names[index];[self orderStack];[self updateCount];}
    // Update only the union of the old and new windows, including on a
    // missed frame or when crossing the last/first account boundary.
    BOOL motion=easeOn();
    for(int k=0;k<count;k++){
        long i=slots[k];
        RZStackPose p=walletDrawnPose(stack,i,position,motion,pull);
        if(!p.alpha&&!((RZPass *)passes[i]).alpha)continue;
        [self renderPass:passes[i] pose:p mini:0 back:NO];
    }
}
- (void)advanceDeck:(CADisplayLink *)clock{
    if(clock!=deckClock)return;
    if(!scroll.window||expanded||opened||held){[self stopDeck];return;}
    BOOL finished=!easeOn()||clock.targetTimestamp>=deckGlide.began+deckGlide.duration;
    double position=finished?deckGlide.to:walletGlideAt(deckGlide,clock.targetTimestamp);
    if(landingPending&&(finished||walletLandingFrame(deckGlide,clock.targetTimestamp,position))){
        landingPending=NO;cardLanded();
    }
    [self paintDeck:position];
    if(finished){
        deckPosition=front;[self stopDeck];[self queueCards:.08];
    }
}
- (void)focusAccount:(long)index velocity:(double)speed{
    [self stopDeck];
    if(!passes.count||opened||expanded)return;
    BOOL changed=walletWrap(index,stack.count)!=walletWrap(grabbed,stack.count);
    if(!easeOn()||fabs(index-deckPosition)<.001){
        if(changed&&scroll.window)cardLanded();
        [self paintDeck:index];deckPosition=front;[self queueCards:.08];
        return;
    }
    landingPending=changed;
    if(changed)[HapticsManager prepareLanding];
    deckGlide=walletGlide(deckPosition,index,speed,stack.stride,CACurrentMediaTime());
    deckClock=motionClock(self,@selector(advanceDeck:));
}
- (void)position:(RZPass *)b compact:(BOOL)compact inspecting:(BOOL)on{
    BOOL active=on&&EQ(b.key,opened),small=compact&&!active;
    if(!on&&!compact){[self stackPass:b slot:b.tag position:front];return;}
    RZStackPose p=small?walletMiniPose(grid,b.tag,width):
        (RZStackPose){0,top+RZPageTop+4+cardH*.5,1,0,0,0,1,0,1,0};
    if(on&&!active)p.alpha=0;
    [self renderPass:b pose:p mini:small?1:0 back:NO];
}
- (void)arrange:(BOOL)animate{
    [self stopDeck];
    BOOL on=opened!=nil,deck=expanded&&names.count>1,folded=!deck&&names.count>1;
    BOOL foldMotion=!on&&panel.hidden&&animate;
    long last=(long)hi(0,(long)names.count-1);
    if(focused&&[names containsObject:focused])front=(long)[names indexOfObject:focused];
    deckPosition=front;
    if(foldMotion&&motionLevel()!=RZMotionOff){
        CATransition *fade=[CATransition animation];fade.type=kCATransitionFade;fade.duration=fadeTime();
        [accountCount.layer addAnimation:fade forKey:@"rz.fold"];
        [fold.layer addAnimation:fade forKey:@"rz.fold"];
    }
    [self updateCount];
    double end=deck?walletSlot(grid,last).y+grid.h*.5:stack.end;
    double oldY=scroll.contentOffset.y;
    double oldHeaderY=overviewBar.center.y-oldY;
    double targetOffset=on?(EQ(opened,openedOffsetKey)?openedScrollY:0):folded?0:scrollY;
    hasFooter=deck&&end+bottom+16>height;
    [self finish:on?top+82+cardH+H(panel):end+(hasFooter?54:0)];
    scroll.scrollEnabled=scroll.bounces=scroll.alwaysBounceVertical=on||!folded;
    placeScroll(scroll,targetOffset);
    double shiftY=scroll.contentOffset.y-oldY;
    footer.frame=box(RZInset,end+5,width-2*RZInset,46);
    if(fold){
        BOOL stackAction=deck&&!on;
        UIButtonConfiguration *config=fold.configuration;
        config.image=[UIImage systemImageNamed:stackAction?@"rectangle.stack":@"square.grid.2x2"];
        fold.configuration=config;
        fold.accessibilityLabel=stackAction?@"收起为叠卡":F(@"展开全部 %lu 个账户",names.count);
    }
    if(!on&&!deck)[self orderStack];
    if(on)panel.hidden=NO;
    double time=animate&&easeOn()?(foldMotion?MotionSpec.period:MotionSpec.expand):0;
    [self queueCards:time?.61:.12];
    pile.frame=box(0,0,width,hi(height,scroll.contentSize.height));
    if(!on&&(deck||foldMotion))[pile bringSubviewToFront:overviewBar];
    double headerY=firstY*.5+(deck&&!on?walletHeaderOffset(grid,scroll.contentOffset.y,height,bottom):0);
    if(foldMotion&&time)overviewBar.center=(CGPoint){width*.5,oldHeaderY+scroll.contentOffset.y};
    rzAnimate(time,0,^{
        self->overviewBar.center=(CGPoint){self->width*.5,headerY};
        self->overviewBar.alpha=on?0:1;
        self->footer.alpha=self->hasFooter&&!on?1:0;
        self->panel.alpha=on?1:0;
        self->panel.transform=transform(0,1,0,on?0:24);
    },^(BOOL ok){if(ok&&!self->opened&&!self->turnStage)self->panel.hidden=YES;});
    for(RZPass *b in passes){
        BOOL active=EQ(b.key,opened);
        if(on&&active)[pile bringSubviewToFront:b];
        b.userInteractionEnabled=!on||active;
        if(animate&&shiftY)b.center=(CGPoint){b.center.x,b.center.y+shiftY};
        double ordinal=lo(8,b.tag),delay=0;
        if(time&&foldMotion)delay=.009*(deck?ordinal:lo(8,last)-ordinal);
        if(!time){[self position:b compact:deck inspecting:on];continue;}
        rzAnimate(time,delay,^{
            [self position:b compact:deck inspecting:on];
        },nil);
    }
}
- (void)toggleDeck{
    if(held||settling||turnStage||departing||self.presentedViewController||names.count<2)return;
    if(opened){
        // The grid action always returns to all cards. The detail's back
        // button still returns to whichever layout the user came from.
        if(!expanded){
            expanded=YES;
            scrollY=walletGridOffset(grid,[names indexOfObject:opened],height,bottom);
        }
        [self collapse];return;
    }
    expanded=!expanded;
    scrollY=expanded?walletGridOffset(grid,front,height,bottom):0;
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
    BOOL raised=turningGrid||!turnSource.depth||turn.raised;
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
        RZStackPose origin=peer->origin;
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
    if(on&&detailOffset>0){openedOffsetKey=opened;openedScrollY=detailOffset;placeScroll(scroll,detailOffset);}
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
- (void)prepareBack:(RZPass *)card{
    if(card.backFace)return;
    UIView *reverse=block(card,card.bounds,material(accountInfo(card.key),card.key),RZRadiusCard);
    reverse.layer.allowsEdgeAntialiasing=YES;
    card.backFace=reverse;reverse.userInteractionEnabled=NO;reverse.clipsToBounds=YES;
    gradient(reverse,alpha(semantic(RZScrim),.12),alpha(semantic(RZScrim),.58),22);
    block(reverse,box(0,cardH*.12,W(card),cardH*.22),rgb(0x161820),0);
    block(reverse,box(W(card)*.10,cardH*.43,W(card)*.8,cardH*.16),alpha(WHITE,.82),3);
    reverse.hidden=YES;
}
- (void)prepareTurn:(RZPass *)card opening:(BOOL)opening{
    [self stopDeck];
    if(opening){
        scrollY=scroll.contentOffset.y;detailOffset=0;openedOffsetKey=nil;openedScrollY=0;
        opened=card.key;[self drawInfo];
    }else{
        // Reconstruct the source behind the still-opaque detail, including
        // the former scroll position of a long two-column account grid.
        detailOffset=scroll.contentOffset.y;
        opened=nil;[self arrange:NO];
        if(!expanded&&!card->pose.alpha)[self resetDeck:card.tag];
        opened=card.key;
    }
    scroll.scrollEnabled=NO;
    turnOffset=scroll.contentOffset.y;turningGrid=expanded&&passes.count>1;
    turnSource=card->pose;turnSource.center-=turnOffset;
    turnCard=card;
    [self prepareBack:card];
    NSMutableArray *peers=[NSMutableArray new];
    for(RZPass *b in passes){
        if(b==card||b.alpha<.01||fabs(b.center.y-turnOffset-height*.5)>(height+cardH)*.5)continue;
        b->origin=b->pose;[peers addObject:b];
    }
    turnPeers=peers;
    turnStage=block(pile,box(0,turnOffset,width,height),CLEAR,0);
    shadeLayer=block(turnStage,turnStage.bounds,semantic(RZScrim),0);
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
    if([touch.view isDescendantOfView:overviewBar])return NO;
    if([g isKindOfClass:[UIPanGestureRecognizer class]]&&!expanded&&!opened&&passes.count>1){
        // A failed pan (tap, second finger or a cancelled long press) must
        // never freeze the stack halfway between seats.
        touchStart=[touch locationInView:pile];
    }
    return YES;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g{
    if(held||settling)return NO;
    if([g isKindOfClass:[UILongPressGestureRecognizer class]])return !opened&&!deckMoving;
    CGPoint v=[(UIPanGestureRecognizer *)g velocityInView:self.view];
    horizontal=fabs(v.x)>fabs(v.y);
    if(!expanded&&!opened&&passes.count>1)return YES;
    return opened&&walletDetailPan(v,scroll.contentOffset.y,turnStage!=nil);
}
- (void)slide:(UIPanGestureRecognizer *)g{
    if(held||settling)return;
    CGPoint velocity=[g velocityInView:self.view];
    if(!opened&&!expanded&&passes.count>1){
        if(g.state==1){
            [HapticsManager prepareLanding];
            deckStart=deckPosition;grabbed=walletAnchor(deckStart);
            pendingSeat=deckClock?(long)deckGlide.to:grabbed;
            if(deckClock)touchStart=[g locationInView:pile];
            [self stopDeck];deckMoving=YES;
            if(fabs(deckStart-grabbed)<.002)pull.grip=(touchStart.x-width*.5)/((width-2*RZInset)*.5);
        }
        if(!deckMoving)return;
        CGPoint p=[g locationInView:pile];
        double delta=horizontal?p.x-touchStart.x:p.y-touchStart.y;
        double position=walletDrag(stack,deckStart,delta);
        if(g.state<=2){if(easeOn())[self paintDeck:position];return;}
        double speed=horizontal?-velocity.x:-velocity.y;
        long dest=g.state==3?walletLanding(stack,deckStart,position,speed,pendingSeat):pendingSeat;
        [self focusAccount:dest velocity:g.state==3?speed:0];return;
    }
    if(!opened)return;
    if(g.state==1){
        turnWasOpening=!turnStage||turnGoal==1;
        if(!turnStage){
            NSUInteger idx=[names indexOfObject:opened];
            if(idx>=passes.count)return;
            [self prepareTurn:passes[idx] opening:NO];
        }
        [turnClock invalidate];turnClock=nil;turnInitial=turnProgress;
    }
    if(!turnStage)return;
    CGPoint translation=[g translationInView:self.view];
    double delta=translation.y;
    double speed=velocity.y;
    double progress=walletTurnDrag(turnInitial,delta,lo(310,width*.70));
    if(g.state<=2){
        if(easeOn())[self renderTurn:progress];
        return;
    }
    BOOL close=g.state==3?walletTurnClose(progress,speed):!turnWasOpening;
    if(close)feedback();[self settleTurn:!close];
}
// A lifted rear card stays in its own view. Uncover it from the actual
// tilted edge of its nearer neighbour while lifting.
- (void)expose:(RZPass *)card depth:(long)depth portion:(double)t{
    card->revealed=t;
    if(depth<=0||depth>stack.peers||t>=1||!easeOn()){
        if(card.layer.mask)card.layer.mask=nil;
        return;
    }
    double w=W(card),h=H(card),pad=36;
    CAShapeLayer *edge=(CAShapeLayer *)card.layer.mask;
    if(!edge){
        edge=[CAShapeLayer layer];edge.frame=box(-pad,-pad,w+pad*2,h+pad*2);
        edge.fillColor=WHITE.CGColor;card.layer.mask=edge;
    }
    double l=walletFoldBoundary(stack,depth,-w*.5-pad);
    double r=walletFoldBoundary(stack,depth,w*.5+pad);
    UIBezierPath *path=[UIBezierPath bezierPath];
    [path moveToPoint:(CGPoint){0,0}];[path addLineToPoint:(CGPoint){w+2*pad,0}];
    [path addLineToPoint:(CGPoint){w+2*pad,pad+walletMix(r,h+pad,t)}];
    [path addLineToPoint:(CGPoint){0,pad+walletMix(l,h+pad,t)}];[path closePath];
    edge.path=path.CGPath;
}
- (void)placeHeld{
    if(!held)return;
    double lift=walletEase((CACurrentMediaTime()-liftTime)/MotionSpec.tap);
    if(dragFolded&&held->revealed<1)
        [self expose:held depth:walletRank(stack,held.tag,front) portion:lift];
    double scale=(dragFolded?stack.span:grid.w)/(width-2*RZInset);
    if(easeOn())scale=gripScale+(scale*(dragFolded?1.018:1.045)-gripScale)*lift;
    CATransform3D pose=walletMatrix(cardH,scale,pitch,yaw,roll);
    CGPoint offset=walletProject(pose,anchor);
    held.transform3D=pose;
    double y=finger.y-offset.y-liftClearance*lift;
    double extent=walletLowerEdge(pose,cardH);
    y=lo(y,trashCenter.y-walletDropRadius+9-extent);
    held.center=(CGPoint){finger.x-offset.x,scroll.contentOffset.y+y};
}
- (void)previewOrder{
    long from=dragFolded?walletRank(stack,held.tag,front):held.tag;
    long focus=dragFolded?walletFoldFocus(stack,front,destination):front;
    if(dragFolded){
        for(long depth=stack.peers;depth>=0;depth--){
            long slot=walletSeat(stack,focus,depth);
            long original=walletFoldSlot(stack,front,slot,destination,from);
            if(passes[original]!=held)[pile bringSubviewToFront:passes[original]];
        }
        [pile bringSubviewToFront:held];
    }
    rzAnimate(easeOn()?MotionSpec.settle:0,0,^{
        for(RZPass *other in self->passes)if(other!=self->held){
            if(self->dragFolded){
                long slot=walletFoldSlot(self->stack,self->front,other.tag,from,self->destination);
                RZStackPose pose=walletPose(self->stack,slot,focus,easeOn());
                if(self->destination==0&&pose.depth==1)pose.face=1;
                [self renderPass:other pose:pose mini:0 back:NO];
            }else{
                long slot=walletNeighbor(other.tag,from,self->destination);
                other.center=walletSlot(self->grid,slot);
            }
        }
    },nil);
}
- (void)checkContact{
    CGPoint center=held.center;center.y-=scroll.contentOffset.y;
    BOOL contact=walletTouchesDrop(held.transform3D,center,cardH,trashCenter,trashWidth);
    if(!contact)trayArmed=YES;
    BOOL hover=contact&&trayArmed;
    if(hover!=overTrash){
        overTrash=hover;trashTitle.text=hover?@"松开移出钱包":@"拖到这里移出钱包";
        trashDetail.text=hover?@"移开可取消":@"卡片边缘碰到即可";
        if(hover){
            visitedTrash=YES;feedback();
            long initial=dragFolded?walletRank(stack,held.tag,front):held.tag;
            if(destination!=initial){destination=initial;[self previewOrder];}
        }
        UIColor *red=rgb(0x94223b),*idleBg=dark?rgb(0x3a1820):rgb(0xffdfe3),*idleInk=dark?rgb(0xff9aa8):rgb(0x902138);
        trashIcon.image=symbol(hover?@"trash.fill":@"trash",18);
        [UIView transitionWithView:trash duration:easeOn()?MotionSpec.fade:0 options:(5<<20)|RZInterruptible animations:^{
            self->trashTitle.textColor=self->trashDetail.textColor=self->trashIcon.tintColor=hover?WHITE:idleInk;
            self->trashBadge.transform=transform(0,hover?1.10:1,0,0);
            self->trashBadge.backgroundColor=hover?alpha(WHITE,.2):alpha(idleInk,.14);
            self->trash.backgroundColor=hover?red:idleBg;
        } completion:nil];
    }
}
- (void)moveHeld{
    if(!held)return;
    [self placeHeld];
    if(!dragBegan&&fabs(finger.y-grip.y)+fabs(finger.x-grip.x)<6)return;
    BOOL began=!dragBegan;dragBegan=YES;
    [self checkContact];
    if(overTrash||passes.count<2)return;
    long index;
    if(dragFolded){
        index=walletFoldTarget(stack,walletRank(stack,held.tag,front),destination,
            finger.x-grip.x,finger.y-grip.y,sortOrigin);
    }else index=walletDestination(grid,passes.count,destination,held.center);
    if(index==destination){
        if(began&&dragFolded)[self previewOrder];
        return;
    }
    scrollAfter=CACurrentMediaTime()+.4;
    destination=index;visitedTrash=NO;feedback();[self previewOrder];
}
- (void)edgeScroll:(CADisplayLink *)clock{
    if(clock!=edgeClock)return;
    if(!held||!self.view.window||!cueForeground){[self releaseCard:NO];return;}
    double dt=hi(.001,clock.targetTimestamp-previousTime);previousTime=clock.targetTimestamp;
    double vx=(finger.x-lastFinger.x)/dt,vy=(finger.y-lastFinger.y)/dt;
    lastFinger=finger;
    if(easeOn()){
        walletAngle(&pitch,&pitchRate,hi(-.20,lo(.20,.00016*vy-.12*anchor.y/cardH)),dt);
        walletAngle(&yaw,&yawRate,hi(-.13,lo(.13,-.0001*vx+.11*anchor.x/width)),dt);
        walletAngle(&roll,&rollRate,hi(-.075,lo(.075,.000065*vx-.00005*vy*anchor.x/width)),dt);
    }else pitch=yaw=roll=0;
    [self placeHeld];
    if(dragBegan)[self checkContact];
    else if(!trayArmed&&CACurrentMediaTime()-liftTime>=MotionSpec.tap){
        CGPoint center=held.center;center.y-=scroll.contentOffset.y;
        trayArmed=!walletTouchesDrop(held.transform3D,center,cardH,trashCenter,trashWidth);
    }
    if(overTrash||!dragBegan)return;
    if(dragFolded){
        if(previousTime<scrollAfter)return;
        int direction=finger.x<36?-1:finger.x>width-36?1:0;
        if((direction<0&&destination>0)||(direction>0&&destination<stack.count-1)){
            sortOrigin+=direction;
            [self moveHeld];scrollAfter=previousTime+.32;
        }
    }else if(scrollLimit(scroll)>0){
        double edge=walletPinsHeader(grid,height,bottom)?firstY:top+RZPageTop;
        double speed=hi(0,finger.y-(height-bottom-50))-hi(0,edge+50-finger.y);
        if(speed){
            placeScroll(scroll,scroll.contentOffset.y+lo(.10,dt)*lo(680,hi(-680,speed*8)));
            [self moveHeld];
        }
    }
}
- (void)liftCard:(RZPass *)b at:(CGPoint)point{
    if(held||settling||opened||turnStage||departing||self.presentedViewController)return;
    [self stopDeck];dragFolded=!expanded||names.count<2;
    held=b;destination=dragFolded?walletRank(stack,b.tag,front):b.tag;
    finger=grip=lastFinger=point;
    CGPoint local=[scroll convertPoint:(CGPoint){point.x,point.y+scroll.contentOffset.y} toView:b];
    anchor=(CGPoint){local.x-W(b)*.5,local.y-H(b)*.5};
    liftTime=previousTime=CACurrentMediaTime();scrollAfter=liftTime+.55;
    pitchRate=rollRate=yawRate=roll=yaw=0;
    dragBegan=NO;sortOrigin=0;
    if(dragFolded){
        RZStackPose pose=b->pose;
        pitch=pose.pitch;yaw=pose.yaw;roll=pose.roll;gripScale=pose.scale;
    }else{pitch=0;gripScale=grid.w/(width-2*RZInset);}
    [saveConfirmation expire];
    trashWidth=width-28;overTrash=visitedTrash=NO;
    double r=walletDropRadius;
    trashCenter=(CGPoint){width*.5,height-hi(10,AppWindow.safeAreaInsets.bottom)-r-7};
    double targetScale=(dragFolded?stack.span:grid.w)/(width-2*RZInset)*(easeOn()?(dragFolded?1.018:1.045):1);
    liftClearance=hi(0,point.y-anchor.y*targetScale+cardH*targetScale*.5-(trashCenter.y-r-21));
    CGPoint at=[self.view convertPoint:(CGPoint){trashCenter.x,scroll.frame.origin.y+trashCenter.y} toView:AppWindow];
    UIColor *idleBg=dark?rgb(0x3a1820):rgb(0xffdfe3),*red=dark?rgb(0xff9aa8):rgb(0x902138);
    trash=block(AppWindow,box(at.x-trashWidth*.5,at.y-r,trashWidth,2*r),idleBg,r);
    trash.userInteractionEnabled=NO;roundedShadow(trash,r,14,4,.2);
    trash.layer.borderColor=alpha(red,.4).CGColor;trash.layer.borderWidth=1;
    double left=(trashWidth-182)*.5;
    trashBadge=block(trash,box(left,r-18,36,36),alpha(red,.14),18);
    trashIcon=glyph(trashBadge,trashBadge.bounds,@"trash",19,red);
    trashTitle=label(trash,box(left+44,r-23,148,25),@"拖到这里移出钱包",16,RZSemibold,red,1);
    trashDetail=label(trash,box(left+44,r+1,148,21),@"卡片边缘碰到即可",13,RZRegular,red,1);
    // Keep visual and collision geometry identical while the target appears.
    if(easeOn()){trash.alpha=0;rzAnimate(fadeTime(),0,^{self->trash.alpha=1;},nil);}
    // Raise the original view. No snapshot, second card or ghost label.
    if(dragFolded)[self expose:b depth:destination portion:destination?0:1];
    [pile bringSubviewToFront:b];[HapticsManager send:RZLight];
    rzAnimate(fadeTime(),0,^{
        [self fitHeading:b amount:0];b->rowHeight=-1;
        b.alpha=1;b.full.alpha=b.identity.alpha=self->dragFolded?1:0;b.peek.alpha=0;b.glint.alpha=.38;
        b.shadow.layer.shadowOpacity=.34;
        b.shadow.layer.shadowOffset=(CGSize){0,13};
    },nil);
    [self placeHeld];
    CGPoint initial=held.center;initial.y-=scroll.contentOffset.y;
    trayArmed=!walletTouchesDrop(held.transform3D,initial,cardH,trashCenter,trashWidth);
    if(dragFolded)[self previewOrder];
    edgeClock=motionClock(self,@selector(edgeScroll:));
}
- (BOOL)prepareBreak:(RZPass *)card{
    UIGraphicsImageRenderer *renderer=[[UIGraphicsImageRenderer alloc]initWithSize:card.bounds.size];
    card.shadow.layer.shadowOpacity=0;
    UIImage *face=[renderer imageWithActions:^(UIGraphicsImageRendererContext *context){
        [card.layer renderInContext:context.CGContext];
    }];
    double pad=140;
    debris=[[RZWalletDust alloc]initWithFrame:box(0,0,W(card)+2*pad,H(card)+2*pad)];
    if(![debris prepare:face]){debris=nil;return NO;}
    debris.center=card.center;debris.transform3D=card.transform3D;
    [pile addSubview:debris];debris.hidden=YES;
    return YES;
}
- (void)breakFeedback{
    if(!removalImpact)return;
    if(!Demo&&self.view.window){soundCue(RZRemoved);[HapticsManager send:RZSuccess];}
    removalImpact=NO;
}
- (void)finishRemoval{
    [removalClock invalidate];removalClock=nil;
    if(!departing)return;
    [debris removeFromSuperview];debris=nil;
    NSString *departingKey=departing.key;
    [departing removeFromSuperview];departing=nil;removalImpact=NO;
    [trash removeFromSuperview];trash=nil;trashTitle=trashDetail=nil;trashIcon=nil;trashBadge=nil;
    NSString *title=accountDisplay(departingKey);
    NSDictionary *prior=beforeRemoval,*saved=afterRemoval;
    beforeRemoval=afterRemoval=nil;
    [self reload];
    if(self.view.window&&saved==Book)showWalletUndo(accountCount.superview,title,prior,saved);
}
- (void)animateRemoval:(CADisplayLink *)clock{
    if(removalClock!=clock)return;
    if(!self.view.window||!cueForeground){[self finishRemoval];return;}
    double elapsed=clock.targetTimestamp-departureTime;
    if(elapsed<0)return;
    if(debris.hidden){
        departing.hidden=YES;debris.hidden=NO;
        [self breakFeedback];
    }
    if(!easeOn()||elapsed>=walletBreakSeconds){[self finishRemoval];return;}
    debris->progress=elapsed/walletBreakSeconds;[debris setNeedsDisplay];
    trash.alpha=1-walletRange(debris->progress,.55,.98);
}
- (void)removePass:(RZPass *)card{
    if(![passes containsObject:card]||!self.view.window||self.presentedViewController){[self reload];return;}
    if(savedAt(card.key)>0||savedIn(card.key)>0){
        [self reload];notice(self,@"未移出账户",@"请先取回该账户关联的留存金额。");return;
    }
    prepareCues();[HapticsManager prepareSuccess];
    beforeRemoval=Book;
    if(!setAccountRemoved(card.key,YES)){
        beforeRemoval=nil;[self reload];notice(self,@"未能移出",ReadError?:@"账户已变动，请重试。");return;
    }
    afterRemoval=Book;settling=YES;
    trashTitle.text=@"正在移出";trashDetail.text=@"历史账单保留";
    scroll.userInteractionEnabled=NO;scrollY=scroll.contentOffset.y;
    departing=card;
    removalImpact=YES;
    NSArray *left=visibleWalletAccounts();
    if(![left containsObject:focused?:@""])focused=left.count?left[(long)lo(front,left.count-1)]:nil;
    if(left.count<2)expanded=NO;
    if(!easeOn()||!self.view.window){[self breakFeedback];[self finishRemoval];return;}
    NSMutableArray *order=[NSMutableArray new];
    for(NSString *key in left){
        for(RZPass *b in passes)if(EQ(b.key,key)){
            b.tag=order.count;[order addObject:b];break;
        }
    }
    if(order.count!=left.count||![self prepareBreak:card]){[self breakFeedback];[self finishRemoval];return;}
    passes=order;names=left;
    front=focused?(long)[names indexOfObject:focused]:0;
    stack=walletStack(firstY,cardH,height,bottom,names.count);
    deckPosition=front;[self updateCount];
    if(!expanded)[self orderStack];
    [pile bringSubviewToFront:card];[pile bringSubviewToFront:debris];
    departureTime=CACurrentMediaTime();
    removalClock=motionClock(self,@selector(animateRemoval:));
    // Close the gap below the fragments while they are falling.
    for(RZPass *v in order){
        double delay=.13+.024*lo(4,fabs((double)v.tag-card.tag));
        rzAnimate(MotionSpec.settle,delay,^{
            [self position:v compact:self->expanded inspecting:NO];
        },nil);
    }
}
- (void)cancelHold{
    [trash removeFromSuperview];trash=nil;trashTitle=nil;trashIcon=nil;trashBadge=nil;
    [self releaseCard:NO];
}
- (void)releaseCard:(BOOL)save{
    [edgeClock invalidate];edgeClock=nil;
    if(!held)return;
    BOOL folded=dragFolded;
    double y=finger.y+scroll.contentOffset.y;
    BOOL inList=folded?(y>=stack.top-50&&y<=height-bottom+15):
        (y>=firstY-12&&y<=walletSlot(grid,passes.count-1).y+grid.h*.5+12);
    int action=walletDropAction(save&&dragBegan&&cueForeground,overTrash,visitedTrash,inList);
    RZPass *b=held;held=nil;
    if(action==RZWalletRemove){b.layer.mask=nil;b->revealed=1;[self removePass:b];return;}
    UIView *zone=trash;trash=nil;trashTitle=nil;trashIcon=nil;trashBadge=nil;overTrash=NO;
    rzAnimate(fadeTime(),0,^{zone.alpha=0;},^(BOOL ok){[zone removeFromSuperview];});
    save=action==RZWalletSort;
    long savedFront=front;
    long from=folded?walletRank(stack,b.tag,front):b.tag,to=save?destination:from;
    NSArray *prior=passes;
    if(from!=to){
        [HapticsManager prepareLanding];
        NSMutableArray *next=[NSMutableArray new];
        for(long slot=0;slot<prior.count;slot++){
            long original=folded?walletFoldSlot(stack,front,slot,to,from):walletNeighbor(slot,to,from);
            [next addObject:prior[original]];
        }
        passes=next;
        for(long i=0;i<passes.count;i++)((RZPass *)passes[i]).tag=i;
    }
    settling=YES;scrollY=scroll.contentOffset.y;
    long depth=0;
    if(folded){
        front=walletFoldFocus(stack,savedFront,to);
        focused=((RZPass *)passes[front]).key;
        deckPosition=front;[self updateCount];[self orderStack];
        depth=walletRank(stack,b.tag,front);
        b.layer.mask=nil;
    }
    NSArray *ordered=passes;
    void (^finish)(BOOL)=^(BOOL ok){
        if(self->passes!=ordered)return;
        if(!folded)[self->pile bringSubviewToFront:self->overviewBar];
       if(from!=to){
           NSMutableArray *order=[NSMutableArray new];for(RZPass *v in ordered)[order addObject:v.key];
           if(setWalletOrder(order,YES)){
               if(self.view.window){cardLanded();showResult(@"排序已保存");}
               if(self->passes==ordered){
                   self->names=order;self->generation=Generation;
               }
           }else if(self->passes==ordered){
               self->passes=[prior mutableCopy];
               for(long i=0;i<prior.count;i++)((RZPass *)prior[i]).tag=i;
               if(folded){
                    self->front=savedFront;self->deckPosition=savedFront;
                    self->focused=((RZPass *)prior[savedFront]).key;
                }
                [self arrange:YES];notice(self,@"排序未保存",ReadError);
           }
       }
       if(self->passes==ordered||[self->passes containsObject:b])self->settling=NO;
       [self queueCards:.08];
    };
    if(folded&&dragBegan&&easeOn()&&depth>0&&depth<=stack.peers){
        RZStackPose edge=walletFoldClearance(stack,front,depth,b.center.y);
        [pile bringSubviewToFront:b];
        rzAnimate(MotionSpec.tap,0,^{
            for(RZPass *v in ordered)if(v!=b)[self position:v compact:NO inspecting:NO];
            [self renderPass:b pose:edge mini:0 back:NO];
        },^(BOOL ok){
            if(self->passes!=ordered)return;
            [self orderStack];
            rzAnimate(ok?MotionSpec.settle:0,0,^{[self position:b compact:NO inspecting:NO];},finish);
        });
    }else{
        rzAnimate(easeOn()?MotionSpec.expand:0,0,^{
            for(RZPass *v in ordered)[self position:v compact:!folded inspecting:NO];
        },finish);
    }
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
    [super viewDidDisappear:animated];[self stopDeck];[self stopInsertion];
    if(turnStage)[self finishTurn:turnProgress>=.5];
    if(departing){[self finishRemoval];return;}
    if(!settling)[self cancelHold];
    if(!expanded&&!opened&&!settling)[self resetDeck:front];
}
@end
