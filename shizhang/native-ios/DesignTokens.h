#pragma once
// Geometry and palette are also consumed by the standalone layout tests.
enum {
    RZTypeMicro=11, RZTypeSmall=12, RZTypeCaption=13, RZTypeNote=14, RZTypeValue=15,
    RZTypeBody=16, RZTypeLead=17, RZTypeSection=19, RZTypeAmount=21, RZTypeTitle=25,
    RZTypeHero=36, RZTypeEntry=42,
    RZSpaceXS=4, RZSpaceS=8, RZSpaceM=12, RZSpaceL=16, RZInset=16, RZPageInset=16, RZSpaceXL=24,
    RZRadiusBadge=7, RZRadiusIcon=10, RZRadiusControl=14, RZRadiusItem=17,
    RZRadiusCard=22, RZRadiusSheet=28,
    RZAction=44, RZFormRow=52, RZRecordRow=69, RZDisclosure=13, RZBadgeHeight=18,
    RZEmptyHeight=148, RZHalfSheet=-1, RZTimeSheet=344, RZDateSheet=504, RZCalendarSheet=552
};
static const double RZStroke=.5,RZSelectionDay=.09,RZSelectionNight=.17;
static const double RZRuleDay=.070,RZRuleNight=.14;
static const double RZPressDay=.045,RZPressNight=.070,RZKeyScale=.975,RZKeyAlpha=.88;
typedef enum { RZPressRow,RZPressKey } RZPressStyle;
typedef struct {double overlay,scale,alpha;} RZPressPose;
static RZPressPose pressPose(RZPressStyle style,int down,int dark,int allowScale){
    if(!down)return (RZPressPose){0,1,1};
    if(style==RZPressKey)return (RZPressPose){0,allowScale?RZKeyScale:1,RZKeyAlpha};
    return (RZPressPose){dark?RZPressNight:RZPressDay,1,1};
}
static const double RZRegular=0, RZMedium=.23, RZSemibold=.35, RZBold=.45, RZHeavy=.56;
typedef enum {
    RZCanvas,RZCard,RZSheet,RZFloating,RZText,RZSecondary,RZRule,RZInverse,RZScrim,
    RZPositive,RZNegative,RZReceipt,RZFunctionKey,RZColorCount
} RZSemanticColor;
typedef struct {unsigned day,night;} RZColorPair;
static const RZColorPair rzPalette[RZColorCount]={
    [RZCanvas]={0xf4f5f8,0x101216}, [RZCard]={0xffffff,0x1e2128},
    [RZSheet]={0xf2f3f7,0x15181e}, [RZFloating]={0xffffff,0x292d35},
    [RZText]={0x182033,0xeff3fa}, [RZSecondary]={0x566176,0xb4c1d4},
    [RZRule]={0x33425b,0xd1dcf0}, [RZInverse]={0xffffff,0xf5f8ff},
    [RZScrim]={0x0f1729,0x080d17},
    [RZReceipt]={0xfffef9,0x242b38},
    [RZFunctionKey]={0xe0e6ef,0x353f51},
    [RZPositive]={0x056845,0x60dfb1}, [RZNegative]={0xb92d40,0xff929a}
};
static const unsigned accents[]={0x1c50cf,0x7040c5,0xad306b,0xb93038,0x984403,0x0f7048,0x006c79,0x434755};
static const unsigned nights[]={0x98b9ff,0xc0a5ff,0xff9bc4,0xff9895,0xffbd7a,0x70e0b8,0x78dee5,0xc2c8d4};
typedef struct {double blur,dy,day,night;} RZShadow;
static const RZShadow RZCardShadow={9,3,.042,.13},RZOverlayShadow={18,7,.15,.27};
static const RZShadow RZKeyShadow={1.6,1.2,.085,.20};

#if defined(__OBJC__) && !defined(GNUSTEP)
static BOOL isNight(void){return AppWindow.traitCollection.userInterfaceStyle==2;}
static UIColor *rgb(unsigned color){
    return [UIColor colorWithRed:((color>>16)&255)/255. green:((color>>8)&255)/255. blue:(color&255)/255. alpha:1];
}
static UIColor *alpha(UIColor *color,double a){return [color colorWithAlphaComponent:a];}
static UIColor *semantic(RZSemanticColor role){
    // UIKit can elevate a sheet independently of the window's appearance.
    static UIColor *colors[RZColorCount];
    if(!colors[role]){
        colors[role]=[UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits){
            RZColorPair pair=rzPalette[role==RZCard&&traits.userInterfaceLevel==1?RZFloating:role];
            return rgb(traits.userInterfaceStyle==2?pair.night:pair.day);
        }];
    }
    return colors[role];
}
#define INK semantic(RZText)
#define MUTED semantic(RZSecondary)
#define WHITE semantic(RZInverse)
#define PAPER semantic(RZCard)
#define BG semantic(RZSheet)
#define CLEAR [UIColor clearColor]
#define ORANGE themeColor()
#define GREEN receiptTint(YES)
static UIColor *themeColor(void){
    long n=N(Book[@"tint"]);BOOL dark=isNight();
    if(n==8){
        double hue=lo(360,hi(0,N(Book[@"hue"])))/360.;
        // Constrain the brightest channel for yellow/green custom tints too.
        return [UIColor colorWithHue:hue saturation:dark?.32:.81 brightness:dark?1:.43 alpha:1];
    }
    return rgb((dark?nights:accents)[n>=0&&n<8?n:0]);
}
static UIColor *onAccent(void){return isNight()?rgb(rzPalette[RZCanvas].night):WHITE;}
static UIColor *receiptTint(BOOL plus){
    return semantic(plus!=[Book[@"greenOut"] boolValue]?RZPositive:RZNegative);
}
static UIColor *rowColor(NSDictionary *r){return moveRow(r)?INK:receiptTint(plusRow(r));}
static UIColor *plain(void){return PAPER;}
static UIColor *selectionTint(void){return alpha(ORANGE,isNight()?RZSelectionNight:RZSelectionDay);}
static UIColor *hairlineColor(void){return alpha(semantic(RZRule),isNight()?RZRuleNight:RZRuleDay);}
static UIColor *pageTint(void){
    BOOL dark=isNight();
    double r=0,g=0,b=0,a=1,x=0,y=0,z=0;
    [ORANGE getRed:&r green:&g blue:&b alpha:&a];
    [rgb(dark?rzPalette[RZCanvas].night:rzPalette[RZCanvas].day) getRed:&x green:&y blue:&z alpha:&a];
    double mix=dark?.012:.010;
    return [UIColor colorWithRed:x+(r-x)*mix green:y+(g-y)*mix blue:z+(b-z)*mix alpha:1];
}
// The tabular variant only changes numerals, including those in mixed text.
static UIFont *rzFont(double size,double weight){
    double step=weight<.10?RZRegular:weight<.29?RZMedium:weight<.405?RZSemibold:weight<.52?RZBold:RZHeavy;
    return [UIFont monospacedDigitSystemFontOfSize:size weight:step];
}
static void roundView(UIView *v,double radius){v.layer.cornerCurve=@"continuous";v.layer.cornerRadius=radius;}
static void shade(UIView *v,double blur,double dy,double opacity){
    v.layer.shadowColor=semantic(RZScrim).CGColor;v.layer.shadowRadius=blur;v.layer.shadowOpacity=opacity;v.layer.shadowOffset=(CGSize){0,dy};
}
static void roundedShadow(UIView *v,double radius,double blur,double dy,double opacity){
    shade(v,blur,dy,opacity);
    v.layer.shadowPath=[UIBezierPath bezierPathWithRoundedRect:v.bounds cornerRadius:radius].CGPath;
}
static void surfaceStyle(UIView *v,double radius){
    v.backgroundColor=PAPER;roundView(v,radius);
    v.layer.borderColor=alpha(semantic(RZRule),isNight()?.10:.050).CGColor;v.layer.borderWidth=RZStroke;
}
static void elevatedStyle(UIView *v,double radius,RZShadow shadow){
    surfaceStyle(v,radius);
    roundedShadow(v,radius,shadow.blur,shadow.dy,isNight()?shadow.night:shadow.day);
}
#endif
