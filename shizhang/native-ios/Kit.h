#pragma once
#import "Ledger.h"
#import "RZData.h"
#import "WidgetSnapshot.h"
#import "Sounds.h"
#define tapEvent 64
#define changedEvent 4096
#define W(v) ((v).bounds.size.width)
#define H(v) ((v).bounds.size.height)
static UIWindow *AppWindow;
static UITabBarController *Tabs;
enum { RZDayTab, RZReportTab, RZAddTab, RZWalletTab, RZSettingsTab, RZTabCount };
// Calendar is a header mode inside the bills tab, never a selection index.
enum { RZCalendarHeader=-1 };
static NSString *lastSavedRecord;
static void returnToDay(void);
static void endLedgerTransition(void);
static NSString *appDisplayName(void){
    return [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleDisplayName"]?:@"日账";
}
static double lo(double a,double b){return a<b?a:b;}
static double hi(double a,double b){return a>b?a:b;}
#import "DesignTokens.h"
#import "MotionSpec.h"
#import "HapticsManager.h"
#import "ScrollLayout.h"
#import "PageMotion.h"
static void appear(UIView *v,double y){
    if(motionLevel()==RZMotionOff)return;
    v.transform=(CGAffineTransform){1,0,0,1,0,easeOn()?y:0};v.alpha=.45;
    rzAnimate(MotionSpec.settle,0,^{v.alpha=1;v.transform=(CGAffineTransform){1,0,0,1,0,0};},nil);
}
// Pages lay out their own safe areas. A shorter replacement must not inherit
// a stale offset from the previous set of rows.
static void boundScroll(UIScrollView *v){
    v.contentInsetAdjustmentBehavior=2;
    v.bounces=YES;v.alwaysBounceVertical=YES;
    v.showsHorizontalScrollIndicator=NO;v.showsVerticalScrollIndicator=NO;
}
// A row can highlight right away and still hand a slow drag to UIKit.
@interface RZButtonScroll:UIScrollView @end
@implementation RZButtonScroll
- (instancetype)initWithFrame:(CGRect)frame{
    self=[super initWithFrame:frame];
    if(self){
        self.clipsToBounds=YES;
        self.delaysContentTouches=NO;
        self.canCancelContentTouches=YES;
    }
    return self;
}
- (BOOL)touchesShouldCancelInContentView:(UIView *)view{
    if([view isKindOfClass:[UIButton class]]||[view isKindOfClass:[UISegmentedControl class]])return YES;
    return [super touchesShouldCancelInContentView:view];
}
@end
static double scrollLimit(UIScrollView *v){return hi(0,v.contentSize.height-H(v));}
static void placeScroll(UIScrollView *v,double y){
    y=hi(0,lo(y,scrollLimit(v)));
    if(v.contentOffset.x!=0||v.contentOffset.y!=y)v.contentOffset=(CGPoint){0,y};
}
static CGAffineTransform transform(double angle,double scale,double x,double y){
    double a=angle*.01745329252;return (CGAffineTransform){scale*cos(a),scale*sin(a),-scale*sin(a),scale*cos(a),x,y};
}
static void empty(UIView *v){for(UIView *child in v.subviews)[child removeFromSuperview];}
static void pop(UIView *v){
    if(!easeOn())return;
    v.transform=transform(0,.965,0,1);
    rzAnimate(MotionSpec.settle,0,^{v.transform=transform(0,1,0,0);},nil);
}
// Some pushed forms size their cards only after filling in the rows.
@interface RZPaperCard:UIView @end
@implementation RZPaperCard
- (void)layoutSubviews{
    [super layoutSubviews];
    self.layer.shadowPath=[UIBezierPath bezierPathWithRoundedRect:self.bounds cornerRadius:self.layer.cornerRadius].CGPath;
}
@end
static UIView *block(UIView *host,CGRect frame,UIColor *bg,double radius){
    BOOL card=bg==PAPER&&radius>=RZRadiusCard;
    UIView *v=card?[[RZPaperCard alloc]initWithFrame:frame]:[[UIView alloc]initWithFrame:frame];
    if(card)elevatedStyle(v,radius,RZCardShadow);
    else if(bg==PAPER&&radius>=RZRadiusControl)surfaceStyle(v,radius);
    else{v.backgroundColor=bg;roundView(v,radius);}
    [host addSubview:v];return v;
}
static CAGradientLayer *gradient(UIView *v,UIColor *a,UIColor *b,double radius){
    CAGradientLayer *g=[CAGradientLayer layer];g.frame=v.bounds;g.colors=@[(__bridge id)a.CGColor,(__bridge id)b.CGColor];g.startPoint=(CGPoint){.22,0};g.endPoint=(CGPoint){.68,1};g.cornerRadius=radius;[v.layer insertSublayer:g atIndex:0];return g;
}
static UILabel *label(UIView *v,CGRect frame,NSString *txt,double size,double weight,UIColor *ink,int align){
    UILabel *l=[[UILabel alloc]initWithFrame:frame];l.font=rzFont(size,weight);
    l.textColor=ink;l.text=txt;l.textAlignment=align;l.adjustsFontSizeToFitWidth=YES;l.minimumScaleFactor=.62;
    [v addSubview:l];return l;
}
static UIImage *symbol(NSString *name,double size){
    UIImageSymbolConfiguration *c=[UIImageSymbolConfiguration configurationWithPointSize:size weight:5];
    return [UIImage systemImageNamed:name withConfiguration:c]?:[UIImage systemImageNamed:@"circle.dashed" withConfiguration:c];
}
static UIImageView *glyph(UIView *host,CGRect frame,NSString *name,double size,UIColor *ink){
    UIImageView *v=[[UIImageView alloc]initWithFrame:frame];v.contentMode=4;v.image=symbol(name,size);v.tintColor=ink;
    [host addSubview:v];return v;
}
// A row never changes its own transform or opacity. The reel and the
// wallet own those properties throughout their interactive transitions.
@interface RZPressButton:UIButton{
    UIView *wash;
    BOOL pressed;
    CGAffineTransform restingTransform;
    double restingAlpha;
}
@property RZPressStyle pressStyle;
@property(weak) UIView *pressSurface;
@end
@implementation RZPressButton
- (void)setEnabled:(BOOL)enabled{
    [super setEnabled:enabled];
    if(!enabled&&pressed)[self setHighlighted:NO];
}
- (void)setHighlighted:(BOOL)highlighted{
    [super setHighlighted:highlighted];
    BOOL down=highlighted&&self.enabled;
    if(pressed==down)return;
    pressed=down;
    BOOL key=self.pressStyle==RZPressKey,dark=self.traitCollection.userInterfaceStyle==2;
    RZPressPose pose=pressPose(self.pressStyle,down,dark,easeOn());
    if(key){
        if(down){restingTransform=self.transform;restingAlpha=self.alpha;}
        CGAffineTransform t=restingTransform;
        t.a*=pose.scale;t.b*=pose.scale;t.c*=pose.scale;t.d*=pose.scale;
        rzAnimate(down?0:MotionSpec.focus,0,^{
            self.transform=t;self.alpha=self->restingAlpha*pose.alpha;
        },nil);
        return;
    }
    if(down){
        [UIView performWithoutAnimation:^{
            if(!self->wash){
                UIView *overlay=[[UIView alloc]initWithFrame:self.bounds];
                overlay.userInteractionEnabled=NO;overlay.autoresizingMask=2|16;
                self->wash=overlay;
            }
            UIView *surface=self.pressSurface?:self;
            UIView *overlay=self->wash,*parent=surface.superview;
            [overlay.layer removeAnimationForKey:@"opacity"];
            overlay.frame=surface.bounds;
            overlay.backgroundColor=rgb(dark?0xffffff:0x000000);
            double radius=surface.layer.cornerRadius;
            NSUInteger corners=surface.layer.maskedCorners;
            // Clip the first and last rows to the enclosing card without
            // clipping its shadow or rounding internal separators.
            if(surface==self&&!radius&&parent.layer.cornerRadius>0){
                CGRect f=self.frame;
                NSUInteger sides=(f.origin.x<=.5?5:0)|(f.origin.x+W(self)>=W(parent)-.5?10:0);
                NSUInteger ends=(f.origin.y<=.5?3:0)|(f.origin.y+H(self)>=H(parent)-.5?12:0);
                corners=sides&ends&parent.layer.maskedCorners;radius=parent.layer.cornerRadius;
            }
            roundView(overlay,radius);overlay.layer.maskedCorners=corners;
            [surface addSubview:overlay];overlay.alpha=pose.overlay;
        }];
    }else{
        UIView *overlay=wash;
        rzAnimate(fadeTime(),0,^{overlay.alpha=0;},^(BOOL ok){
            if(ok&&!self->pressed)[overlay removeFromSuperview];
        });
    }
}
@end
static RZPressButton *tap(UIView *host,CGRect frame,NSString *title,id target,SEL action,long tag){
    RZPressButton *b=[[RZPressButton alloc]initWithFrame:frame];b.tag=tag;b.accessibilityLabel=title;
    if(action)[b addTarget:target action:action forControlEvents:tapEvent];
    [host addSubview:b];return b;
}
static RZPressButton *button(UIView *v,CGRect frame,NSString *title,UIColor *color,double size,id target,SEL action,long tag){
    RZPressButton *b=tap(v,frame,title,target,action,tag);b.pressStyle=RZPressKey;b.titleLabel.font=rzFont(size,RZMedium);
    [b setTitleColor:color forState:0];[b setTitle:title forState:0];return b;
}
// Symbols have their own bounds. Both centres stay on the touch target's
// midline, independent of the baseline of the current language or font.
static void fitChevron(UILabel *textView,UIImageView *icon){
    UIView *host=textView.superview;
    double width=lo(W(host)-22,[textView sizeThatFits:(CGSize){900,H(host)}].width+1);
    double x=(W(host)-width-19)*.5;
    textView.frame=box(x,0,width,H(host));icon.frame=box(x+width+5,0,14,H(host));
}
static UIButton *chevronButton(UIView *host,CGRect frame,NSString *caption,NSString *icon,UIColor *ink,double size,id target,SEL action,long tag){
    UIButton *b=tap(host,frame,caption,target,action,tag);
    UILabel *title=label(b,b.bounds,caption,size,.26,ink,1);
    fitChevron(title,glyph(b,b.bounds,icon,size-3,ink));
    return b;
}
#import "Components.h"
// The sign belongs to an SF Symbol, independently centred in the tag.
// Keep the caption and its tag together while the total occupies a full row.
static void metricCaption(UIView *host,NSString *name,NSInteger delta,BOOL show,BOOL annual,BOOL center){
    empty(host);host.userInteractionEnabled=NO;
    double w=W(host),h=H(host);
    UILabel *caption=label(host,box(0,0,w,h),name,RZTypeCaption,RZMedium,MUTED,center?1:0);
    if(Hidden||!show)return;
    NSString *value=differenceText(delta);
    double labelW=[caption sizeThatFits:(CGSize){200,h}].width+1;
    double gap=5,mark=delta?11:0;
    // Use the configured plus/minus colours for the direction of change
    // in either column. The total below keeps its income or expense colour.
    UIColor *ink=delta?receiptTint(delta>0):MUTED;
    UIView *tag=badgeSurface(host,box(0,0,1,RZBadgeHeight),ink);
    UILabel *v=amountLabel(tag,box(0,0,1,RZBadgeHeight),value,RZTypeMicro,RZSemibold,ink,1);
    double limit=w-labelW-gap;
    double preferred=[v sizeThatFits:(CGSize){600,RZBadgeHeight}].width+mark+10;
    double magnitude=fabs((double)delta);
    if(preferred>limit&&magnitude>=1.e6){
        v.text=magnitude>=1.e10?F(@"%.1f亿",magnitude/1.e10):F(@"%.1f万",magnitude/1.e6);
        preferred=[v sizeThatFits:(CGSize){600,RZBadgeHeight}].width+mark+10;
    }
    double tagW=lo(limit,preferred),x=center?(w-labelW-gap-tagW)*.5:0;
    if(tagW<mark+16){[tag removeFromSuperview];return;}
    caption.frame=box(x,0,labelW,h);
    tag.frame=box(x+labelW+gap,(h-RZBadgeHeight)*.5,tagW,RZBadgeHeight);
    v.frame=box(mark+RZSpaceXS,0,tagW-mark-RZSpaceS,RZBadgeHeight);v.minimumScaleFactor=.50;
    if(delta)glyph(tag,box(4,0,10,18),delta>0?@"arrowtriangle.up.fill":@"arrowtriangle.down.fill",8,ink);
    v.accessibilityLabel=F(@"较%@%@%@",annual?@"上年":@"上月",delta>0?@"增加":delta<0?@"减少":@"",value);
}
static UILabel *sectionTitle(UIView *host,double x,double y,double w,NSString *name){
    return label(host,box(x,y,w,RZAction),name,RZTypeSection,RZBold,INK,0);
}
static UIButton *sectionIcon(UIView *host,double x,double y,NSString *icon,NSString *title,id target,SEL action,long tag){
    RZPressButton *b=tap(host,box(x,y,RZAction,RZAction),title,target,action,tag);
    b.pressStyle=RZPressKey;
    [b setImage:symbol(icon,18) forState:0];b.tintColor=ORANGE;
    b.backgroundColor=selectionTint();roundView(b,RZAction*.5);
    return b;
}
static void periodNavigator(UIView *host,double x,double y,NSString *reset,id target,SEL action,BOOL annual){
    for(int i=-1;i<=1;i++){
        NSString *title=i<0?(annual?@"上一年":@"上个月"):i?(annual?@"下一年":@"下个月"):reset;
        RZPressButton *b=tap(host,box(x+(i+1)*RZAction,y,RZAction,RZAction),title,target,action,i);
        b.pressStyle=RZPressKey;b.tintColor=ORANGE;
        if(i)[b setImage:symbol(i<0?@"chevron.left":@"chevron.right",15) forState:0];
        else{b.titleLabel.font=rzFont(15,RZMedium);[b setTitleColor:ORANGE forState:0];[b setTitle:reset forState:0];}
    }
}
static BOOL supportsGlass(void){
    return [UIButtonConfiguration respondsToSelector:@selector(glassButtonConfiguration)];
}
static UIView *glassActions(UIView *host,int count){
    double span=(count-1)*RZActionStep+RZAction;
    double x=W(host)-RZPageInset-span;
    UIView *region=block(host,box(x,RZTopCenter-RZAction*.5,span,RZAction),CLEAR,0);
    Class cls=NSClassFromString(@"UIGlassContainerEffect");
    if(cls){
        UIGlassContainerEffect *fx=[cls new];fx.spacing=9;
        UIVisualEffectView *group=[[UIVisualEffectView alloc]initWithEffect:fx];group.frame=region.bounds;[region addSubview:group];region=group.contentView;
    }
    return region;
}
static UIButton *glassButton(UIView *host,int slot,NSString *icon,NSString *title,id target,SEL sel){
    BOOL glass=supportsGlass();
    UIButtonConfiguration *cfg=glass?[UIButtonConfiguration glassButtonConfiguration]:[UIButtonConfiguration filledButtonConfiguration];
    if(!glass)cfg.baseBackgroundColor=PAPER;
    cfg.baseForegroundColor=INK;
    cfg.cornerStyle=UIButtonConfigurationCornerStyleCapsule;
    cfg.contentInsets=(NSDirectionalEdgeInsets){0};
    cfg.preferredSymbolConfigurationForImage=[UIImageSymbolConfiguration configurationWithPointSize:18 weight:5];
    cfg.image=[UIImage systemImageNamed:icon];
    // Let UIKit drive the glass highlight and touch animation.
    UIButton *b=[UIButton buttonWithConfiguration:cfg primaryAction:nil];
    b.frame=box(slot*RZActionStep,0,RZAction,RZAction);
    b.accessibilityLabel=title;
    [b addTarget:target action:sel forControlEvents:tapEvent];
    [host addSubview:b];
    return b;
}
static void separator(UIView *v,double x,double y){block(v,box(x,y,W(v)-x-RZSpaceM,.5),hairlineColor(),0).userInteractionEnabled=NO;}
static NSArray *baseCategories(BOOL income){
    return income?@[@"工资",@"奖金",@"兼职",@"红包",@"理财",@"报销款",@"礼金",@"二手",@"补贴",@"其他"]:@[@"餐饮",@"交通",@"购物",@"咖啡",@"居家",@"娱乐",@"医疗",@"人情",@"旅行",@"学习",@"运动",@"其他"];
}
static NSArray *categories(BOOL income){
    NSArray *result=groupNames(income);
    return result.count?result:baseCategories(income);
}
static NSString *defaultCategory(BOOL income){return categories(income).firstObject;}
static int styleFor(NSString *name){
    if([name containsString:@"餐"]||[name containsString:@"食"])return 0;
    if([name containsString:@"车"]||[name containsString:@"地铁"])return 1;
    if([name containsString:@"退"])return 14;
    if([name containsString:@"转账"]||[name containsString:@"还款"])return 13;
    if([baseCategories(YES) containsObject:name]&&!EQ(name,@"其他"))return 12;
    NSUInteger n=[baseCategories(NO) indexOfObject:name];return n>=12?11:(int)n;
}
static NSString *iconName(NSString *name){
    if([name hasSuffix:@"银行"]||[name hasSuffix:@"农商行"]||[name hasSuffix:@"信用社"])return @"building.columns.fill";
    // These are semantic matches only. Custom labels live in the imported book.
    NSDictionary *symbols=@{@"饮料":@"cup.and.saucer.fill",@"零食":@"bag.fill",@"水果":@"leaf.fill",
        @"键盘":@"keyboard.fill",@"话费网费":@"wifi",@"日用品":@"cart.fill",@"付费会员":@"person.crop.circle.badge.checkmark",
        @"电器数码":@"desktopcomputer",@"水电煤":@"bolt.fill",@"游戏":@"gamecontroller.fill",@"住房":@"house.fill",
        @"宠物":@"pawprint.fill",@"美妆":@"sparkles",@"衣服":@"tshirt.fill",@"外卖":@"takeoutbag.and.cup.and.straw.fill",
        @"水费":@"drop.fill",@"电费":@"bolt.fill",@"厨房":@"frying.pan.fill",@"请客送礼":@"gift.fill",
        @"生活费":@"wallet.bifold.fill",@"外快":@"banknote.fill",@"股票基金":@"chart.line.uptrend.xyaxis",
        @"公积金":@"building.columns.fill",@"发红包":@"envelope.fill",@"收红包":@"envelope.open.fill",
        @"信用卡":@"creditcard.fill",@"地铁":@"tram.fill",@"电影":@"film.fill",@"奶茶":@"cup.and.saucer.fill",
        @"甜品":@"birthday.cake.fill",@"茶":@"leaf.fill",@"蔬菜":@"carrot.fill",@"上网":@"globe"};
    if(symbols[name])return symbols[name];
    if([name containsString:@"信用卡"])return @"creditcard.fill";
    return (@[@"fork.knife",@"car.fill",@"bag.fill",@"cup.and.saucer.fill",@"house.fill",@"gamecontroller.fill",@"cross.case.fill",@"gift.fill",@"airplane",@"book.fill",@"figure.run",@"square.grid.2x2.fill",@"banknote.fill",@"arrow.left.arrow.right",@"arrow.uturn.backward"])[styleFor(name)];
}
static UIColor *iconColor(NSString *name){
    if(RZLibrary[@"colors"][name])return rgb(N(RZLibrary[@"colors"][name]));
    static const unsigned colors[]={0xf57c36,0x4f91e8,0xe7688e,0xae7757,0xe5a239,0x8976d4,0xe35c65,0xed6054,0x289ed7,0x536cc8,0x32aea5,0x828396,0x19ab89,0x657de2,0x29a999};
    if(EQ(name,@"饮料"))return rgb(0xC2834E);
    if(EQ(name,@"零食"))return rgb(0xE49C31);
    if(EQ(name,@"游戏"))return rgb(0x8374DB);
    if(EQ(name,@"水果")||EQ(name,@"蔬菜"))return rgb(0x66AC5E);
    int k=styleFor(name);
    if(k==11&&name.length&&!(EQ(name,@"其他")||EQ(name,@"其它")))k=[name characterAtIndex:0]%11;
    return rgb(colors[k]);
}
static UIImageView *picture(UIView *host,CGRect frame,UIImage *im,double corner){
    UIImageView *v=[[UIImageView alloc]initWithFrame:frame];v.image=im;v.contentMode=1;v.clipsToBounds=YES;
    roundView(v,corner);[host addSubview:v];return v;
}
// Receipts recycle the same view for brands, illustrations and user-defined
// categories. Reset the frame and background on every change of subject.
static void bindTile(UIImageView *image,NSString *name,NSMutableDictionary *cache){
    UIView *base=image.superview;
    double side=W(base);
    base.clipsToBounds=YES;roundView(base,side*.27);
    NSString *asset=tileResource(name);
    UIImage *art=asset?[UIImage imageNamed:asset]:nil;
    if(art){base.backgroundColor=CLEAR;image.frame=base.bounds;image.image=art;return;}
    NSString *key=standardLabel(text(name));
    base.backgroundColor=iconColor(key);
    double pad=round(side*.17);
    image.frame=box(pad,pad,side-2*pad,side-2*pad);
    NSString *cacheKey=cache?F(@"%ld/%@",(long)side,key):nil;
    UIImage *icon=cache[cacheKey];
    if(!icon){
        icon=[symbol(iconName(key),side*.56) imageWithTintColor:WHITE renderingMode:1];
        if(cache&&icon&&cache.count<96)cache[cacheKey]=icon;
    }
    image.image=icon;
}
static UIView *tile(UIView *host,double x,double y,double side,NSString *category){
    UIView *v=block(host,box(x,y,side,side),CLEAR,0);
    v.userInteractionEnabled=NO;
    bindTile(picture(v,v.bounds,nil,0),category,nil);
    return v;
}
static void notice(UIViewController *vc,NSString *title,NSString *message){
    UIAlertController *a=[UIAlertController alertControllerWithTitle:title message:message preferredStyle:1];
    [a addAction:[UIAlertAction actionWithTitle:@"好" style:1 handler:nil]];
    [vc presentViewController:a animated:easeOn() completion:nil];
}
#import "SheetDepth.h"
static void styleNavigation(UINavigationController *nav){
    nav.view.tintColor=ORANGE;
    nav.navigationBar.titleTextAttributes=@{NSFontAttributeName:rzFont(RZTypeLead,RZSemibold),NSForegroundColorAttributeName:INK};
}
#import "Navigation.h"
static void presentSheet(UIViewController *vc,UIViewController *content,double height){
    UINavigationController *nav=[[RZPageSheet alloc]initWithRootViewController:content];
    nav.modalPresentationStyle=1;styleNavigation(nav);
    UISheetPresentationController *sheet=nav.sheetPresentationController;
    if(!supportsGlass())sheet.preferredCornerRadius=RZRadiusSheet;
    if(height==RZHalfSheet){
        sheet.detents=@[[UISheetPresentationControllerDetent mediumDetent],[UISheetPresentationControllerDetent largeDetent]];
        sheet.prefersGrabberVisible=YES;
    }else if(height>0){
        sheet.detents=@[[UISheetPresentationControllerDetent customDetentWithIdentifier:@"rzCompact" resolver:^CGFloat(id<UISheetPresentationControllerDetentResolutionContext> context){
            return lo(height,context.maximumDetentValue);
        }]];
        sheet.prefersGrabberVisible=YES;
    }
    [vc presentViewController:nav animated:easeOn() completion:nil];
}
static void showSheet(UIViewController *vc,UIViewController *content){presentSheet(vc,content,0);}
static UIBarButtonItem *navButton(NSString *icon,id target,SEL action){
    UIBarButtonItem *b=[[UIBarButtonItem alloc]initWithImage:symbol(icon,RZTypeLead) style:0 target:target action:action];
    if(EQ(icon,@"xmark"))b.accessibilityLabel=@"关闭";
    if(EQ(icon,@"chevron.left"))b.accessibilityLabel=@"返回";
    return b;
}
static UIImage *addTabIcon(void){
    return [[UIImage systemImageNamed:@"plus.circle.fill"] imageWithTintColor:ORANGE renderingMode:1];
}
static void updateBarColors(void){
    static __weak UITabBarController *styledTabs;
    static long styledTint=-1,styledHue=-1;
    static BOOL styledNight=NO;
    long tint=N(Book[@"tint"]),hue=N(Book[@"hue"]);
    BOOL night=isNight();
    if(Tabs&&Tabs==styledTabs&&tint==styledTint&&hue==styledHue&&night==styledNight)return;
    styledTabs=Tabs;styledTint=tint;styledHue=hue;styledNight=night;
    AppWindow.tintColor=ORANGE;Tabs.tabBar.tintColor=ORANGE;Tabs.view.tintColor=ORANGE;
    if([Tabs respondsToSelector:@selector(tabs)]&&Tabs.tabs.count==RZTabCount){
        ((UITab *)Tabs.tabs[RZAddTab]).image=addTabIcon();
    }else if(Tabs.viewControllers.count==RZTabCount){
        ((UIViewController *)Tabs.viewControllers[RZAddTab]).tabBarItem.image=addTabIcon();
    }
    for(UIViewController *vc in Tabs.viewControllers)
        if([vc isKindOfClass:[UINavigationController class]])styleNavigation((UINavigationController *)vc);
    UINavigationController *active=selectedNavigation();
    if(active)styleNavigation(active);
}
static void applyMode(void){
    AppWindow.overrideUserInterfaceStyle=EQ(Book[@"theme"],@"dark")?2:EQ(Book[@"theme"],@"light")?1:0;
    updateBarColors();
}
static void refreshPage(void);
static void openEntry(UIViewController *vc,NSDictionary *record);
static void openDetail(UIViewController *vc,NSDictionary *record);
static void openDetailFrom(UIViewController *vc,NSDictionary *record,UIView *icon,UILabel *title,UILabel *amount);
static void openList(UIViewController *vc,NSArray *list,NSString *title);
static void openFilteredList(UIViewController *vc,NSArray *list,NSString *title,BOOL (^include)(NSDictionary *));
static void searchLedger(UIViewController *vc);
static void openTransfer(UIViewController *vc);
static void openImport(UIViewController *vc);
static void openProfile(UIViewController *vc);
static void budgetPrompt(UIViewController *vc);
@class LedgerScreen;
static void selectDay(LedgerScreen *vc);
// Custom tab headers. Settings uses its native navigation title.
@interface RZPageTitle:UIView {
    UILabel *caption,*week;
    UIImageView *caret;
    UIButton *picker,*todayButton;
    RZHeaderLayout layout;
    NSInteger tab;
}
- (instancetype)initForTab:(NSInteger)index width:(double)width date:(NSString *)date owner:(id)owner;
- (void)displayTitle:(NSString *)value;
@end
@implementation RZPageTitle
- (instancetype)initForTab:(NSInteger)index width:(double)width date:(NSString *)date owner:(id)owner{
    RZHeaderLayout spec=pageHeaderLayout(width,0,0,index==RZDayTab,!EQ(date,today()));
    self=[super initWithFrame:box(0,0,spec.actions-2,RZPageTop)];
    if(!self)return nil;
    tab=index;
    layout=spec;
    if(tab==RZReportTab||tab==RZWalletTab)layout.title=64;
    CGRect titleFrame=box(RZPageInset,RZTopCenter-24,layout.title,48);
    if(tab==RZDayTab||tab==RZCalendarHeader){
        picker=tap(self,titleFrame,@"",owner,@selector(pickDay),0);
        caret=glyph(picker,box(0,0,18,24),@"chevron.down",13,INK);
        if(layout.week)week=label(self,box(0,RZTopCenter-12,layout.week,24),weekday(date),RZTypeNote,RZMedium,MUTED,0);
        if(layout.today)todayButton=button(self,box(0,RZTopCenter-22,layout.today,44),layout.today<70?@"今天":@"回到今天",ORANGE,14,owner,@selector(move:),0);
    }
    caption=label((UIView *)picker?:self,picker?picker.bounds:titleFrame,@"",RZTypeTitle,RZHeavy,INK,0);
    return self;
}
- (void)displayTitle:(NSString *)value{
    caption.text=value;
    if(!picker)return;
    double w=lo(layout.title-22,[caption sizeThatFits:(CGSize){500,48}].width+1);
    picker.frame=box(RZPageInset,RZTopCenter-24,w+22,48);
    caption.frame=box(0,0,w,48);caret.center=(CGPoint){w+12,24};
    picker.accessibilityLabel=F(@"%@，%@",value,tab==RZDayTab?@"选择日期":[value hasSuffix:@"年"]?@"选择年份":@"选择月份");
    double x=RZPageInset+w+24;
    week.frame=box(x,RZTopCenter-12,layout.week,24);
    todayButton.frame=box(x+layout.week,RZTopCenter-22,layout.today,44);
}
@end
@interface RZPageHeader:UIView {
@public UIView *titleClip;
    RZPageTitle *heading;
    NSInteger tab;
}
- (instancetype)initForTab:(NSInteger)index width:(double)width scrollY:(double)scrollY top:(double)top owner:(id)owner;
- (void)displayTitle:(NSString *)value;
@end
@implementation RZPageHeader
- (instancetype)initForTab:(NSInteger)index width:(double)width scrollY:(double)scrollY top:(double)top owner:(id)owner{
    self=[super initWithFrame:box(0,scrollY+top,width,RZPageTop)];
    if(!self)return nil;
    tab=index;
    self.backgroundColor=pageTint();
    heading=[[RZPageTitle alloc]initForTab:index width:width date:Day owner:owner];
    titleClip=block(self,heading.bounds,CLEAR,0);titleClip.clipsToBounds=YES;
    [titleClip addSubview:heading];
    if(index!=RZDayTab&&index!=RZCalendarHeader)return self;
    UIView *region=glassActions(self,2);
    BOOL calendar=index==RZCalendarHeader;
    glassButton(region,0,calendar?@"list.bullet.rectangle":@"calendar",
                calendar?@"按日查看":@"查看月历",owner,@selector(toggleCalendar));
    glassButton(region,1,@"magnifyingglass",@"搜索",owner,@selector(search));
    return self;
}
- (void)displayTitle:(NSString *)value{[heading displayTitle:value];}
@end
@class RZReturnHandler;
enum { RZHorizontalSurface=739010 };
@interface LedgerScreen:UIViewController {
@public
    UIScrollView *scroll;
    RZPageHeader *pageHeader;
    double width,height,top,bottom;
    double formEnd;
    BOOL dark;
    long generation;
    NSString *lastDay;
    RZReturnHandler *returnHandler;
    NSMutableDictionary *rowSymbols;
}
- (BOOL)canSwipeBack;
- (BOOL)closesSheetOnBack;
- (void)layoutPageForWidthChange:(BOOL)newWidth;
- (void)swipeBack;
- (void)draw;
- (void)showHeader:(NSInteger)index title:(NSString *)title;
- (void)reload;
- (void)claimsChanged;
- (void)finish:(double)y;
- (double)rows:(NSArray *)list y:(double)y limit:(NSUInteger)limit;
- (void)close;
@end
@interface RowButton:RZPressButton
@property(strong) NSDictionary *record;
@property(strong) UIView *mark;
@property(strong) UILabel *nameLabel,*priceLabel,*noteLabel,*detailLabel;
@property(strong) UIImageView *rowIcon;
@property(strong) UIView *rule;
@end
@implementation RowButton @end
#import "ReturnGesture.h"
@implementation LedgerScreen
- (BOOL)canSwipeBack{return sheetRoot(self);}
- (BOOL)closesSheetOnBack{return sheetRoot(self);}
- (void)swipeBack{[self close];}
- (BOOL)scrollBelowStatusBar{return NO;}
- (void)layoutPageForWidthChange:(BOOL)newWidth{
    // Forms ending in finish: have a fixed content edge independent of the
    // viewport. Keep their controls, first responder and scroll position.
    if(!newWidth&&formEnd>0&&self.navigationController){[self finish:formEnd];return;}
    [self reload];
}
- (void)viewDidLoad{
    [super viewDidLoad];self.view.backgroundColor=BG;
    self.view.tintAdjustmentMode=1;
    scroll=[self scrollBelowStatusBar]?[[RZButtonScroll alloc]initWithFrame:self.view.bounds]:[UIScrollView new];
    boundScroll(scroll);
    [self.view addSubview:scroll];
    if(sheetRoot(self)){
        self.navigationItem.leftBarButtonItem=navButton(@"xmark",self,@selector(close));
        // The full-width return recognizer belongs to presented sheets only.
        // Tab roots own their own local gestures and stay anchored.
        if([self canSwipeBack]){
            returnHandler=[RZReturnHandler new];[returnHandler attach:self];
        }
    }
}
- (void)viewWillAppear:(BOOL)animated{[super viewWillAppear:animated];if(width&&(!EQ(lastDay,Day)||generation!=Generation))[self reload];}
- (void)traitCollectionDidChange:(UITraitCollection *)old{
    [super traitCollectionDidChange:old];
    if(old.userInterfaceStyle==self.traitCollection.userInterfaceStyle)return;
    if(width&&self.navigationController)styleNavigation(self.navigationController);
    if(width)[self reload];
}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    UIEdgeInsets insets=self.view.safeAreaInsets;
    RZViewport area=rzViewport(H(self.view),insets.top,[self scrollBelowStatusBar]);
    BOOL newWidth=layoutChanged(width,W(self.view));
    BOOL newTop=layoutChanged(top,area.top)||layoutChanged(scroll.frame.origin.y,area.y);
    if(newWidth||newTop||layoutChanged(height,area.height)||layoutChanged(bottom,insets.bottom)){
        if(newTop)formEnd=0;
        width=W(self.view);height=area.height;top=area.top;bottom=insets.bottom;
        if(newWidth||layoutChanged(H(scroll),height)||layoutChanged(scroll.frame.origin.y,area.y))
            scroll.frame=box(0,area.y,width,height);
        pageHeader.frame=box(0,area.y+area.top,width,RZPageTop);
        [self layoutPageForWidthChange:newWidth];
    }
}
- (void)reload {
    if(width<150)return;
    dark=self.traitCollection.userInterfaceStyle==2;
    generation=Generation;lastDay=Day;
    formEnd=0;
    [UIView performWithoutAnimation:^{
        empty(self->scroll);[self draw];placeScroll(self->scroll,self->scroll.contentOffset.y);
    }];
}
- (void)claimsChanged{[self reload];}
- (void)showHeader:(NSInteger)index title:(NSString *)title{
    self.view.backgroundColor=pageTint();
    if((index==RZDayTab||index==RZCalendarHeader)&&pageHeader&&pageHeader->tab==index&&!layoutChanged(W(pageHeader),width)){
        pageHeader.frame=box(0,scroll.frame.origin.y+top,width,RZPageTop);
        pageHeader.backgroundColor=pageTint();
        empty(pageHeader->titleClip);
        pageHeader->heading=[[RZPageTitle alloc]initForTab:index width:width date:Day owner:self];
        pageHeader->titleClip.frame=pageHeader->heading.bounds;
        [pageHeader->titleClip addSubview:pageHeader->heading];
        [self.view bringSubviewToFront:pageHeader];
        if(title)[pageHeader displayTitle:title];
        return;
    }
    [pageHeader removeFromSuperview];
    pageHeader=[[RZPageHeader alloc]initForTab:index width:width scrollY:scroll.frame.origin.y top:top owner:self];
    [self.view addSubview:pageHeader];
    if(title)[pageHeader displayTitle:title];
}
- (void)finish:(double)y{
    double offset=scroll.contentOffset.y;
    formEnd=y;
    scroll.contentSize=(CGSize){width,formContentHeight(y,height,bottom)};
    if(!scroll.tracking&&!scroll.dragging&&!scroll.decelerating)placeScroll(scroll,offset);
}
- (void)draw{}
- (void)close{
    UINavigationController *nav=self.navigationController;
    if(nav.transitionCoordinator||self.beingDismissed||nav.beingDismissed)return;
    if(nav.viewControllers.count>1){
        if(nav.topViewController==self)[nav popViewControllerAnimated:easeOn()];
    }else if(sheetRoot(self))[self dismissViewControllerAnimated:easeOn() completion:nil];
}
- (void)search{[HapticsManager send:RZLight];searchLedger(self);}
- (void)startEntry{openEntry(self,nil);}
- (void)all{openList(self,ROWS,@"全部账单");}
- (void)budget{budgetPrompt(self);}
- (void)pickDay{[HapticsManager send:RZLight];selectDay(self);}
- (NSString *)pickerDate{return Day;}
- (void)applyPickedDate:(NSString *)value{Day=value;}
- (RowButton *)newRecordButton:(UIView *)group offset:(double)offset{
    double w=W(group);
    RZRecordColumns columns=recordColumns(w,NO);
    RowButton *b=[[RowButton alloc]initWithFrame:box(0,offset,w,RZRecordRow)];
    [b addTarget:self action:@selector(openRow:) forControlEvents:tapEvent];[group addSubview:b];
    b.rule=block(b,box(67,0,w-67-RZSpaceM,.5),hairlineColor(),0);b.rule.userInteractionEnabled=NO;
    b.mark=block(b,box(14,14,41,41),CLEAR,0);b.mark.userInteractionEnabled=NO;
    b.rowIcon=picture(b.mark,b.mark.bounds,nil,0);
    b.nameLabel=label(b,box(columns.start,10,columns.title,25),@"",RZTypeBody,RZSemibold,INK,0);
    b.noteLabel=label(b,box(0,11,0,24),@"",RZTypeCaption,RZRegular,MUTED,0);
    b.detailLabel=label(b,box(columns.start,36,columns.title,21),@"",RZTypeCaption,RZRegular,MUTED,0);
    b.priceLabel=amountLabel(b,box(columns.amountX,14,columns.amount,40),@"",RZTypeLead,RZBold,INK,2);
    return b;
}
- (void)bindRecord:(NSDictionary *)r button:(RowButton *)b split:(BOOL)split{
    b.record=r;b.rule.hidden=!split;
    if(!rowSymbols)rowSymbols=[NSMutableDictionary new];
    bindTile(b.rowIcon,categoryOf(r),rowSymbols);
    RZRecordColumns columns=recordColumns(W(b),NO);
    NSString *name=displayRowLabel(r);
    b.nameLabel.text=name;
    NSString *price=F(@"%@%@",Hidden||moveRow(r)?@"":plusRow(r)?@"+":@"−",money(CENTS(r)));
    b.priceLabel.text=price;b.priceLabel.textColor=rowColor(r);
    BOOL hasNote=text(r[@"note"]).length>0;
    double nameWidth=hasNote?[b.nameLabel sizeThatFits:(CGSize){4096,25}].width+1:columns.title;
    // A short price can lend its unused space to the note on narrow phones.
    double priceW=hasNote?lo(columns.amount,[b.priceLabel sizeThatFits:(CGSize){4096,40}].width+1):columns.amount;
    double priceX=columns.amountX+columns.amount-priceW,noteX=columns.start+nameWidth+RZSpaceS;
    b.priceLabel.frame=box(priceX,14,priceW,40);
    double noteWidth=priceX-RZSpaceS-noteX;
    BOOL showNote=hasNote&&noteWidth>=28;
    b.nameLabel.frame=box(columns.start,10,showNote?nameWidth:columns.title,25);
    b.noteLabel.hidden=!showNote;b.noteLabel.text=showNote?r[@"note"]:nil;
    if(showNote)b.noteLabel.frame=box(noteX,11,noteWidth,24);
    NSString *now=today(),*date=r[@"date"];
    NSString *shortStamp=EQ(prefix(date,10),now)?piece(date,11,5):F(@"%@ %@",
        EQ(prefix(date,4),prefix(now,4))?piece(date,5,5):prefix(date,10),piece(date,11,5));
    NSString *detail=F(@"%@ · %@",moveRow(r)?prefix(date,10):shortStamp,rowAccounts(r));
    if(EQ(r[@"type"],@"退款"))detail=F(@"%@ · %@",shortStamp,rowCategoryTitle(r,NO));
    else if(!pendingReimbursement(r)&&!moveRow(r)){
        long refunded=refundedAmount(r);
        if(refunded)detail=F(@"%@ · %@",shortStamp,refunded>=CENTS(r)?@"已全退":@"部分退款");
        else if(N(r[@"coupon"]))detail=F(@"%@ · 含优惠",shortStamp);
    }
    b.detailLabel.text=detail;
    b.accessibilityLabel=hasNote?F(@"%@ %@ %@ %@",name,r[@"note"],price,detail):F(@"%@ %@ %@",name,price,detail);
}
- (void)row:(NSDictionary *)r inView:(UIView *)group offset:(double)offset split:(BOOL)split{
    [self bindRecord:r button:[self newRecordButton:group offset:offset] split:split];
}
- (void)openRow:(RowButton *)sender{
    openDetailFrom(self,sender.record,sender.mark,sender.nameLabel,sender.priceLabel);
}
- (double)rows:(NSArray *)list y:(double)y limit:(NSUInteger)limit{
    if(!list.count){
        UIView *v=block(scroll,box(RZInset,y,width-2*RZInset,RZEmptyHeight),PAPER,RZRadiusCard);
        emptyState(v,v.bounds,@"doc.text",@"这里还没有账单",nil,@"记一笔",self,@selector(startEntry));
        return y+H(v);
    }
    NSUInteger count=list.count<limit?list.count:limit;
    UIView *group=block(scroll,box(RZInset,y,width-2*RZInset,count*RZRecordRow),PAPER,RZRadiusCard);
    for(NSUInteger i=0;i<count;i++){
        [self row:list[i] inView:group offset:i*RZRecordRow split:i>0];
    }
    return y+H(group);
}
@end
