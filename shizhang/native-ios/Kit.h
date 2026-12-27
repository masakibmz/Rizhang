#pragma once
#import "Ledger.h"
#import "RZData.h"
#import "Sounds.h"
#define INK [UIColor labelColor]
#define MUTED [UIColor secondaryLabelColor]
#define WHITE [UIColor whiteColor]
#define PAPER [UIColor secondarySystemGroupedBackgroundColor]
#define BG [UIColor systemGroupedBackgroundColor]
#define CLEAR [UIColor clearColor]
#define ORANGE themeColor()
#define GREEN receiptTint(YES)
#define tapEvent 64
#define changedEvent 4096
#define W(v) ((v).bounds.size.width)
#define H(v) ((v).bounds.size.height)
static UIWindow *AppWindow;
static UITabBarController *Tabs;
enum { RZDayTab, RZMonthTab, RZAddTab, RZReportTab, RZWalletTab, RZTabCount };
static NSString *lastSavedRecord;
static NSString *appDisplayName(void){
    return [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleDisplayName"];
}
static double lo(double a,double b){return a<b?a:b;}
static double hi(double a,double b){return a>b?a:b;}
#import "ScrollLayout.h"
#import "PageMotion.h"
static UIColor *rgb(unsigned color){
    return [UIColor colorWithRed:((color>>16)&255)/255. green:((color>>8)&255)/255. blue:(color&255)/255. alpha:1];
}
static UIColor *alpha(UIColor *color,double a){return [color colorWithAlphaComponent:a];}
static const unsigned accents[]={0x1c50ef,0x7447d6,0xba3675,0xc8373d,0xb95307,0x12784c,0x057887,0x434755};
static const unsigned nights[]={0x86a9ff,0xbc9dff,0xff91bd,0xff8a88,0xffb568,0x63ddb1,0x62d8df,0xc2c8d4};
static BOOL isNight(void){return AppWindow.traitCollection.userInterfaceStyle==2;}
static BOOL easeOn(void){return !UIAccessibilityIsReduceMotionEnabled();}
static CADisplayLink *motionClock(id owner,SEL action){
    CADisplayLink *link=[CADisplayLink displayLinkWithTarget:owner selector:action];
    link.preferredFrameRateRange=(CAFrameRateRange){60,120,120};
    [link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    return link;
}
static UIColor *themeColor(void){
    long n=N(Book[@"tint"]);BOOL d=isNight();
    if(n==8)return [UIColor colorWithHue:N(Book[@"hue"])/360. saturation:d?.45:.78 brightness:d?1:.75 alpha:1];
    return rgb((d?nights:accents)[n>=0&&n<8?n:0]);
}
static UIColor *receiptTint(BOOL plus){
    BOOL green=plus!=[Book[@"greenOut"] boolValue];
    return rgb(green?(isNight()?0x55ddab:0x08845e):(isNight()?0xff858c:0xc83946));
}
static UIColor *rowColor(NSDictionary *r){return moveRow(r)?INK:receiptTint(plusRow(r));}
static UIColor *plain(void){return rgb(isNight()?0x10121b:0xffffff);}
static UIColor *pageTint(void){
    double r=.42,g=.34,b=.81,a=1;
    [ORANGE getRed:&r green:&g blue:&b alpha:&a];
    BOOL night=isNight();double mix=night?.095:.062;
    return [UIColor colorWithRed:(night?.057:.986)*(1-mix)+mix*r
                           green:(night?.065:.989)*(1-mix)+mix*g
                            blue:(night?.089:.996)*(1-mix)+mix*b alpha:1];
}
static void roundView(UIView *v,double radius){v.layer.cornerCurve=@"continuous";v.layer.cornerRadius=radius;}
static void appear(UIView *v,double y){
    if(!easeOn())return;
    v.transform=(CGAffineTransform){1,0,0,1,0,y};v.alpha=.28;
    [UIView animateWithDuration:.26 animations:^{v.alpha=1;v.transform=(CGAffineTransform){1,0,0,1,0,0};}];
}
static void shade(UIView *v,double blur,double dy,double opacity){
    v.layer.shadowColor=rgb(0x261924).CGColor;v.layer.shadowRadius=blur;v.layer.shadowOpacity=opacity;v.layer.shadowOffset=(CGSize){0,dy};
}
static void roundedShadow(UIView *v,double radius,double blur,double dy,double opacity){
    shade(v,blur,dy,opacity);
    v.layer.shadowPath=[UIBezierPath bezierPathWithRoundedRect:v.bounds cornerRadius:radius].CGPath;
}
// Pages lay out their own safe areas. A shorter replacement must not inherit
// a stale offset from the previous set of rows.
static void boundScroll(UIScrollView *v){
    v.contentInsetAdjustmentBehavior=2;
    v.alwaysBounceVertical=NO;v.bounces=NO;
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
    v.transform=transform(0,.94,0,2);
    [UIView animateWithDuration:.28 delay:0 usingSpringWithDamping:.68 initialSpringVelocity:0 options:6 animations:^{v.transform=transform(0,1,0,0);} completion:nil];
}
static void feedback(void){
    static UISelectionFeedbackGenerator *tick;
    static double previous;
    double now=CACurrentMediaTime();if(now-previous<.045)return;previous=now;
    if(!tick)tick=[UISelectionFeedbackGenerator new];
    [tick selectionChanged];[tick prepare];
}
static void impact(void){
    static UIImpactFeedbackGenerator *saved;
    if(!saved)saved=[[UIImpactFeedbackGenerator alloc] initWithStyle:0];
    [saved impactOccurred];
}
// Key presses have their own generator and are not coalesced with navigation.
@interface RZAmountTick:NSObject
+ (void)changed:(id)sender;
@end
@implementation RZAmountTick
+ (void)changed:(id)sender{
    if(Demo||N(Book[@"muteKeys"]))return;
    static UISelectionFeedbackGenerator *key;
    if(!key)key=[UISelectionFeedbackGenerator new];
    [key selectionChanged];[key prepare];
}
@end
static UIView *block(UIView *host,CGRect frame,UIColor *bg,double radius){
    UIView *v=[[UIView alloc]initWithFrame:frame];v.backgroundColor=bg;roundView(v,radius);[host addSubview:v];return v;
}
static CAGradientLayer *gradient(UIView *v,UIColor *a,UIColor *b,double radius){
    CAGradientLayer *g=[CAGradientLayer layer];g.frame=v.bounds;g.colors=@[(__bridge id)a.CGColor,(__bridge id)b.CGColor];g.startPoint=(CGPoint){.22,0};g.endPoint=(CGPoint){.68,1};g.cornerRadius=radius;[v.layer insertSublayer:g atIndex:0];return g;
}
static UILabel *label(UIView *v,CGRect frame,NSString *txt,double size,double weight,UIColor *ink,int align){
    UILabel *l=[[UILabel alloc]initWithFrame:frame];l.font=[UIFont systemFontOfSize:size weight:weight];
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
static UIButton *tap(UIView *host,CGRect frame,NSString *title,id target,SEL action,long tag){
    UIButton *b=[UIButton buttonWithType:0];b.frame=frame;b.tag=tag;b.accessibilityLabel=title;
    [b addTarget:target action:action forControlEvents:tapEvent];[host addSubview:b];return b;
}
static UIButton *button(UIView *v,CGRect frame,NSString *title,UIColor *color,double size,id target,SEL action,long tag){
    UIButton *b=tap(v,frame,title,target,action,tag);b.titleLabel.font=[UIFont systemFontOfSize:size weight:.26];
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
static void trailingValue(UIView *host,CGRect frame,NSString *value,double size,double weight,UIColor *ink){
    double x=frame.origin.x,y=frame.origin.y,w=frame.size.width,h=frame.size.height;
    label(host,box(x,y,w-19,h),value,size,weight,ink,2);
    glyph(host,box(x+w-13,y,13,h),@"chevron.right",12,MUTED);
}
static UIColor *selectionTint(void){return alpha(ORANGE,isNight()?.19:.10);}
// The sign belongs to an SF Symbol, independently centred in the tag.
// Keep the caption and its tag together while the total occupies a full row.
static void metricCaption(UIView *host,NSString *name,NSInteger delta,BOOL show,BOOL annual,BOOL center){
    empty(host);host.userInteractionEnabled=NO;
    double w=W(host),h=H(host);
    UILabel *caption=label(host,box(0,0,w,h),name,13,.16,MUTED,center?1:0);
    if(Hidden||!show)return;
    NSString *value=differenceText(delta);
    double labelW=[caption sizeThatFits:(CGSize){200,h}].width+1;
    double gap=5,mark=delta?11:0;
    // Use the configured plus/minus colours for the direction of change
    // in either column. The total below keeps its income or expense colour.
    UIColor *ink=delta?receiptTint(delta>0):MUTED;
    UIView *tag=block(host,box(0,0,1,18),alpha(ink,isNight()?.20:.095),7);
    UILabel *v=label(tag,box(0,0,1,18),value,11,.29,ink,1);
    double preferred=[v sizeThatFits:(CGSize){600,18}].width+mark+10;
    double tagW=lo(w-labelW-gap,preferred),x=center?(w-labelW-gap-tagW)*.5:0;
    caption.frame=box(x,0,labelW,h);
    tag.frame=box(x+labelW+gap,(h-18)*.5,tagW,18);
    v.frame=box(mark+4,0,tagW-mark-8,18);v.minimumScaleFactor=.50;
    if(delta)glyph(tag,box(4,0,10,18),delta>0?@"arrowtriangle.up.fill":@"arrowtriangle.down.fill",8,ink);
    v.accessibilityLabel=F(@"较%@%@%@",annual?@"上年":@"上月",delta>0?@"增加":delta<0?@"减少":@"",value);
}
static UILabel *sectionTitle(UIView *host,double x,double y,double w,NSString *name){
    return label(host,box(x,y,w,RZAction),name,19,.5,INK,0);
}
static UIButton *sectionIcon(UIView *host,double x,double y,NSString *icon,NSString *title,id target,SEL action,long tag){
    UIButton *b=[UIButton buttonWithType:1];
    b.frame=box(x,y,RZAction,RZAction);b.tag=tag;b.accessibilityLabel=title;
    [b setImage:symbol(icon,18) forState:0];b.tintColor=ORANGE;
    b.backgroundColor=selectionTint();roundView(b,RZAction*.5);
    [b addTarget:target action:action forControlEvents:tapEvent];[host addSubview:b];return b;
}
static void periodNavigator(UIView *host,double x,double y,NSString *reset,id target,SEL action,BOOL annual){
    for(int i=-1;i<=1;i++){
        UIButton *b=[UIButton buttonWithType:1];b.frame=box(x+(i+1)*RZAction,y,RZAction,RZAction);
        b.tag=i;b.tintColor=ORANGE;
        b.accessibilityLabel=i<0?(annual?@"上一年":@"上个月"):i?(annual?@"下一年":@"下个月"):reset;
        if(i)[b setImage:symbol(i<0?@"chevron.left":@"chevron.right",15) forState:0];
        else [b setTitle:reset forState:0];
        [b addTarget:target action:action forControlEvents:tapEvent];[host addSubview:b];
    }
}
static UIButton *glassButton(UIView *host,CGRect frame,NSString *icon,NSString *title,id target,SEL sel,BOOL prominent){
    UIButton *b=[UIButton buttonWithType:1];b.frame=frame;b.accessibilityLabel=title;
    BOOL glass=[UIButtonConfiguration respondsToSelector:@selector(glassButtonConfiguration)];
    UIButtonConfiguration *cfg=glass?(prominent?[UIButtonConfiguration prominentGlassButtonConfiguration]:[UIButtonConfiguration glassButtonConfiguration]):[UIButtonConfiguration filledButtonConfiguration];
    if(prominent||!glass)cfg.baseBackgroundColor=prominent?ORANGE:PAPER;
    cfg.baseForegroundColor=prominent?WHITE:INK;
    cfg.image=symbol(icon,prominent?25:18);
    b.configuration=cfg;
    [b addTarget:target action:sel forControlEvents:tapEvent];[host addSubview:b];
    return b;
}
static void separator(UIView *v,double x,double y){block(v,box(x,y,W(v)-x-12,.5),alpha([UIColor separatorColor],.54),0);}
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
    [vc presentViewController:a animated:YES completion:nil];
}
#import "SheetDepth.h"
static void showSheet(UIViewController *vc,UIViewController *content){
    UINavigationController *nav=[[RZPageSheet alloc]initWithRootViewController:content];
    nav.modalPresentationStyle=1;nav.view.tintColor=ORANGE;
    [vc presentViewController:nav animated:YES completion:nil];
}
static UIBarButtonItem *navButton(NSString *icon,id target,SEL action){
    return [[UIBarButtonItem alloc]initWithImage:symbol(icon,17) style:0 target:target action:action];
}
static UIImage *addTabIcon(void){
    return [symbol(@"plus.circle.fill",27) imageWithTintColor:ORANGE renderingMode:1];
}
static void applyMode(void){
    AppWindow.tintColor=ORANGE;Tabs.tabBar.tintColor=ORANGE;Tabs.view.tintColor=ORANGE;
    AppWindow.overrideUserInterfaceStyle=EQ(Book[@"theme"],@"dark")?2:EQ(Book[@"theme"],@"light")?1:0;
    if([Tabs respondsToSelector:@selector(tabs)]&&Tabs.tabs.count==RZTabCount){
        ((UITab *)Tabs.tabs[RZAddTab]).image=addTabIcon();
    }else if(Tabs.viewControllers.count==RZTabCount){
        ((UIViewController *)Tabs.viewControllers[RZAddTab]).tabBarItem.image=addTabIcon();
    }
}
static void refreshPage(void);
static void openEntry(UIViewController *vc,NSDictionary *record);
static void openDetail(UIViewController *vc,NSDictionary *record);
static void openDetailFrom(UIViewController *vc,NSDictionary *record,UIView *icon,UILabel *title,UILabel *amount);
static void openList(UIViewController *vc,NSArray *list,NSString *title);
static void searchLedger(UIViewController *vc);
static void openSettings(UIViewController *vc);
static void openTransfer(UIViewController *vc);
static void openImport(UIViewController *vc);
static void openProfile(UIViewController *vc);
static void budgetPrompt(UIViewController *vc);
@class LedgerScreen;
static void selectDay(LedgerScreen *vc);
// Shared by all four tabs. Dates are interactive, the wallet title is static.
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
    CGRect titleFrame=box(RZPageInset,RZTopCenter-24,layout.title,48);
    if(tab!=RZWalletTab){
        picker=tap(self,titleFrame,@"",owner,@selector(pickDay),0);
        caret=glyph(picker,box(0,0,18,24),@"chevron.down",13,INK);
        if(layout.week)week=label(self,box(0,RZTopCenter-12,layout.week,24),weekday(date),14,.16,MUTED,0);
        if(layout.today)todayButton=button(self,box(0,RZTopCenter-22,layout.today,44),layout.today<70?@"今天":@"回到今天",ORANGE,14,owner,@selector(move:),0);
    }
    caption=label((UIView *)picker?:self,picker?picker.bounds:titleFrame,@"",25,.60,INK,0);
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
}
- (instancetype)initForTab:(NSInteger)index width:(double)width scrollY:(double)scrollY top:(double)top owner:(id)owner;
- (void)displayTitle:(NSString *)value;
@end
@implementation RZPageHeader
- (instancetype)initForTab:(NSInteger)index width:(double)width scrollY:(double)scrollY top:(double)top owner:(id)owner{
    self=[super initWithFrame:box(0,scrollY+top,width,RZPageTop)];
    if(!self)return nil;
    self.backgroundColor=pageTint();
    heading=[[RZPageTitle alloc]initForTab:index width:width date:Day owner:owner];
    titleClip=block(self,heading.bounds,CLEAR,0);titleClip.clipsToBounds=YES;
    [titleClip addSubview:heading];
    UIView *region=block(self,box(pageActionsX(width),RZTopCenter-RZAction*.5,RZActionStep+RZAction,RZAction),CLEAR,0);
    Class cls=NSClassFromString(@"UIGlassContainerEffect");
    if(cls){
        UIGlassContainerEffect *fx=[cls new];fx.spacing=9;
        UIVisualEffectView *group=[[UIVisualEffectView alloc]initWithEffect:fx];group.frame=region.bounds;[region addSubview:group];region=group.contentView;
    }
    glassButton(region,box(0,0,RZAction,RZAction),@"magnifyingglass",@"搜索",owner,@selector(search),NO);
    glassButton(region,box(RZActionStep,0,RZAction,RZAction),@"gearshape",@"设置",owner,@selector(settings),NO);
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
    BOOL dark;
    long generation;
    NSString *lastDay;
    RZReturnHandler *returnHandler;
}
- (BOOL)canSwipeBack;
- (BOOL)closesSheetOnBack;
- (void)swipeBack;
- (void)draw;
- (void)showHeader:(NSInteger)index title:(NSString *)title;
- (void)reload;
- (void)claimsChanged;
- (void)finish:(double)y;
- (double)rows:(NSArray *)list y:(double)y limit:(NSUInteger)limit;
- (void)close;
@end
@interface RowButton:UIButton
@property(strong) NSDictionary *record;
@property(strong) UIView *mark;
@property(strong) UILabel *nameLabel,*priceLabel;
@end
@implementation RowButton @end
#import "ReturnGesture.h"
@implementation LedgerScreen
- (BOOL)canSwipeBack{return self.navigationController!=nil;}
- (BOOL)closesSheetOnBack{return self.navigationController!=nil;}
- (void)swipeBack{[self close];}
- (BOOL)scrollBelowStatusBar{return NO;}
- (void)layoutPageForWidthChange:(BOOL)newWidth{[self reload];}
- (void)viewDidLoad{
    [super viewDidLoad];self.view.backgroundColor=BG;
    scroll=[self scrollBelowStatusBar]?[[RZButtonScroll alloc]initWithFrame:self.view.bounds]:[UIScrollView new];
    boundScroll(scroll);
    [self.view addSubview:scroll];
    if(self.navigationController){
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
    if(width&&old.userInterfaceStyle!=self.traitCollection.userInterfaceStyle)[self reload];
}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    UIEdgeInsets insets=self.view.safeAreaInsets;
    RZViewport area=rzViewport(H(self.view),insets.top,[self scrollBelowStatusBar]);
    BOOL newWidth=width!=W(self.view);
    if(newWidth||height!=area.height||top!=area.top||bottom!=insets.bottom||scroll.frame.origin.y!=area.y){
        width=W(self.view);height=area.height;top=area.top;bottom=insets.bottom;
        if(newWidth||H(scroll)!=height||scroll.frame.origin.y!=area.y)scroll.frame=box(0,area.y,width,height);
        pageHeader.frame=box(0,area.y+area.top,width,RZPageTop);
        [self layoutPageForWidthChange:newWidth];
    }
}
- (void)reload {
    if(width<150)return;
    dark=self.traitCollection.userInterfaceStyle==2;
    generation=Generation;lastDay=Day;
    empty(scroll);[self draw];placeScroll(scroll,scroll.contentOffset.y);
}
- (void)claimsChanged{[self reload];}
- (void)showHeader:(NSInteger)index title:(NSString *)title{
    self.view.backgroundColor=pageTint();
    [pageHeader removeFromSuperview];
    pageHeader=[[RZPageHeader alloc]initForTab:index width:width scrollY:scroll.frame.origin.y top:top owner:self];
    [self.view addSubview:pageHeader];
    if(title)[pageHeader displayTitle:title];
}
- (void)finish:(double)y{
    double offset=scroll.contentOffset.y;
    scroll.contentSize=(CGSize){width,hi(height,y+bottom+16)};
    placeScroll(scroll,offset);
}
- (void)draw{}
- (void)close{[self dismissViewControllerAnimated:YES completion:nil];}
- (void)search{feedback();searchLedger(self);}
- (void)settings{feedback();openSettings(self);}
- (void)all{openList(self,ROWS,@"全部账单");}
- (void)budget{budgetPrompt(self);}
- (void)pickDay{feedback();selectDay(self);}
- (NSString *)pickerDate{return Day;}
- (void)applyPickedDate:(NSString *)value{Day=value;}
- (void)row:(NSDictionary *)r inView:(UIView *)group offset:(double)offset split:(BOOL)split{
        double w=W(group);
        RowButton *b=[[RowButton alloc]initWithFrame:box(0,offset,w,69)];b.record=r;
        [b addTarget:self action:@selector(openRow:) forControlEvents:tapEvent];[group addSubview:b];
        if(split)separator(b,67,0);
        b.mark=tile(b,14,14,41,categoryOf(r));
        NSString *name=displayRowLabel(r);
        UILabel *title=label(b,box(67,10,w-182,25),name,16,.36,INK,0);
        b.nameLabel=title;
        if(text(r[@"note"]).length&&name.length<=4){
            double noteX=70+18*name.length;
            title.frame=box(67,10,name.length*18+1,25);
            if(w>noteX+135)label(b,box(noteX+5,11,w-noteX-119,24),r[@"note"],13,.02,MUTED,0);
        }
        NSString *shortStamp=EQ(prefix(r[@"date"],10),today())?piece(r[@"date"],11,5):F(@"%@ %@",
                EQ(prefix(r[@"date"],4),prefix(today(),4))?piece(r[@"date"],5,5):prefix(r[@"date"],10),piece(r[@"date"],11,5));
        NSString *detail=F(@"%@ · %@",moveRow(r)?prefix(r[@"date"],10):shortStamp,rowAccounts(r));
        if(EQ(r[@"type"],@"退款"))detail=F(@"%@ · %@",shortStamp,rowCategoryTitle(r,NO));
        else if(!pendingReimbursement(r)&&!moveRow(r)){
            if(refundedAmount(r))detail=F(@"%@ · %@",shortStamp,refundedAmount(r)>=CENTS(r)?@"已全退":@"部分退款");
            else if(N(r[@"coupon"]))detail=F(@"%@ · 含优惠",shortStamp);
        }
        label(b,box(67,36,w-182,21),detail,13,.02,MUTED,0);
        NSString *price=F(@"%@%@",Hidden||moveRow(r)?@"":plusRow(r)?@"+":@"−",money(CENTS(r)));
        b.priceLabel=label(b,box(w-116,14,101,40),price,17,.4,rowColor(r),2);
        b.accessibilityLabel=F(@"%@ %@ %@",name,price,detail);
}
- (void)openRow:(RowButton *)sender{
    openDetailFrom(self,sender.record,sender.mark,sender.nameLabel,sender.priceLabel);
}
- (double)rows:(NSArray *)list y:(double)y limit:(NSUInteger)limit{
    if(!list.count){
        UIView *v=block(scroll,box(18,y,width-36,108),PAPER,22);
        glyph(v,box(0,15,W(v),36),@"doc.text",24,MUTED);
        label(v,box(0,57,W(v),24),@"还没有账单",14,.1,MUTED,1);return y+108;
    }
    NSUInteger count=list.count<limit?list.count:limit;
    UIView *group=block(scroll,box(18,y,width-36,count*69),PAPER,21);
    for(NSUInteger i=0;i<count;i++){
        [self row:list[i] inView:group offset:i*69 split:i>0];
    }
    return y+H(group);
}
@end
