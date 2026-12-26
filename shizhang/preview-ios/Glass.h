// Each material is a UIKit view. WebKit retains the hit areas, accessibility,
// keyboard focus and gestures. Native glass never intercepts their events.
@interface UIGlassContainerEffect : NSObject
@property CGFloat spacing;
@end

static CGRect rectOf(NSDictionary *spec, double scale) {
    return box([spec[@"x"] doubleValue]*scale,[spec[@"y"] doubleValue]*scale,
               [spec[@"w"] doubleValue]*scale,[spec[@"h"] doubleValue]*scale);
}
static void rounded(UIView *view, double radius) {
    view.layer.cornerRadius=radius;
    view.layer.masksToBounds=YES;
}
static UIView *makeGroup(UIView *host,double spacing) {
    Class group=NSClassFromString(@"UIGlassContainerEffect");
    if (!group) return host;
    UIGlassContainerEffect *effect=[group new];
    effect.spacing=spacing;
    UIVisualEffectView *container=[[UIVisualEffectView alloc] initWithEffect:effect];
    container.frame=host.bounds;
    container.autoresizingMask=18;
    container.userInteractionEnabled=NO;
    [host addSubview:container];
    return container.contentView;
}
static UIVisualEffectView *material(BOOL tinted,BOOL interactive){
    UIGlassEffect *fx=[NSClassFromString(@"UIGlassEffect") effectWithStyle:0];
    fx.interactive=interactive;
    if(tinted) fx.tintColor=accent(.96);
    UIVisualEffectView *v=[[UIVisualEffectView alloc] initWithEffect:fx];
    v.userInteractionEnabled=NO;
    return v;
}

@interface GlassSlot : NSObject {
    UIVisualEffectView *surface;
    UIView *pill;
    UILabel *text[6];
    UIImageView *icons[6];
    NSString *previousSymbol[6];
    double previousSize[6];
    NSInteger selected;
    NSInteger pressed;
    BOOL orange;
}
- (void)apply:(NSDictionary *)spec parent:(UIView *)host scale:(double)scale;
- (void)hide;
@end
@implementation GlassSlot
- (void)hide {surface.hidden=YES;selected=-1;pressed=-1;}
- (void)apply:(NSDictionary *)spec parent:(UIView *)host scale:(double)scale {
    BOOL plus=[spec[@"orange"] boolValue];
    BOOL isNav=[spec[@"nav"] boolValue], white=plus||[spec[@"white"] boolValue];
    if(!surface || orange!=plus) {
        [surface removeFromSuperview];
        orange=plus;
        surface=material(orange,YES);
        pill=[UIView new];
        [surface.contentView addSubview:pill];
        for(int i=0;i<6;i++) {
            text[i]=nil;icons[i]=nil;previousSymbol[i]=nil;
        }
        selected=-1;pressed=-1;
    }
    BOOL fresh=surface.hidden||surface.superview!=host;
    surface.overrideUserInterfaceStyle=white&&!plus?2:0;
    if(surface.superview!=host)[host addSubview:surface];
    surface.hidden=NO;
    CGRect frame=rectOf(spec,scale);
    double radius=[spec[@"r"] doubleValue]*scale;
    NSInteger touch=[spec[@"pressed"] integerValue];
    NSArray *items=spec[@"items"];
    NSInteger count=(NSInteger)items.count;
    NSInteger selection=[spec[@"selected"] integerValue];
    BOOL segment=count>1;
    if(fresh || touch!=pressed || surface.frame.size.width!=frame.size.width) {
        surface.frame=frame;
        rounded(surface,radius);
    } else surface.frame=frame;
    if(!segment && touch>=0) {
        double dx=frame.size.width*.027,dy=frame.size.height*.027;
        surface.frame=box(frame.origin.x+dx,frame.origin.y+dy,frame.size.width-2*dx,frame.size.height-2*dy);
        rounded(surface,radius-dy);
    }
    pressed=touch;
    pill.hidden=!segment||selection<0;
    pill.backgroundColor=isNav?accent(.15):[UIColor colorWithRed:1 green:1 blue:1 alpha:white?.31:.18];
    if(!isNav && !white)pill.backgroundColor=[UIColor tertiarySystemFillColor];
    for(NSInteger i=0;i<6;i++){
        if(i>=count){text[i].hidden=YES;icons[i].hidden=YES;continue;}
        if(!text[i]){
            text[i]=[UILabel new];
            text[i].textAlignment=1;
            text[i].adjustsFontSizeToFitWidth=YES;
            text[i].minimumScaleFactor=.75;
            icons[i]=[UIImageView new];icons[i].contentMode=4;
            [surface.contentView addSubview:icons[i]];
            [surface.contentView addSubview:text[i]];
        }
        NSDictionary *item=items[i];
        CGRect b=rectOf(item,scale);
        if(!segment)b=surface.bounds;
        BOOL active=selection==i;
        if(active&&segment){
            rounded(pill,b.size.height*.5);
            if(!fresh && selected>=0 && selected!=selection && ![spec[@"reduce"] boolValue]) {
                [UIView animateWithDuration:.32 delay:0 usingSpringWithDamping:.83 initialSpringVelocity:.35 options:6
                                animations:^{self->pill.frame=b;} completion:nil];
            }else pill.frame=b;
        }
        UIColor *ink=(isNav&&active)?accent(1):plus?[UIColor whiteColor]:[UIColor labelColor];
        BOOL title=[item[@"title"] boolValue];
        double point=[item[@"size"] doubleValue];
        NSString *symbol=item[@"symbol"];
        BOOL image=symbol.length>0;
        text[i].hidden=image&&!isNav;icons[i].hidden=!image;
        text[i].textColor=ink;
        text[i].font=[UIFont systemFontOfSize:isNav?12:point weight:active||title?.35:.18];
        text[i].text=item[@"label"];
        icons[i].tintColor=ink;
        if(image&&(![previousSymbol[i] isEqualToString:symbol]||point!=previousSize[i])){
            previousSymbol[i]=symbol; previousSize[i]=point;
            icons[i].image=[UIImage systemImageNamed:symbol withConfiguration:
                [UIImageSymbolConfiguration configurationWithPointSize:point weight:5]];
        }
        double y=b.origin.y,h=b.size.height;
        if(isNav) {
            icons[i].frame=box(b.origin.x,y+h*.10,b.size.width,h*.46);
            text[i].frame=box(b.origin.x,y+h*.56,b.size.width,h*.34);
        }else{
            icons[i].frame=b;
            text[i].frame=box(b.origin.x+5,y,b.size.width-10,h);
        }
        text[i].alpha=icons[i].alpha=touch==i?.64:1;
    }
    selected=selection;
}
@end

@interface LedgerGlass : NSObject {
    UIView *back,*foreground,*snapshot,*shade;
    UIView *groups[4];
    GlassSlot *slots[14];
    UIVisualEffectView *panel;
    BOOL sheet;
}
- (void)installIn:(UIView *)base web:(WKWebView *)web;
- (void)layout:(NSDictionary *)p web:(WKWebView *)web;
- (void)prepareSheet:(WKWebView *)web;
- (void)reset;
@end
@implementation LedgerGlass
- (void)installIn:(UIView *)base web:(WKWebView *)web {
    web.opaque=NO;web.backgroundColor=[UIColor clearColor];web.scrollView.backgroundColor=[UIColor clearColor];
    back=[[UIView alloc] initWithFrame:base.bounds];
    back.autoresizingMask=18; back.hidden=YES;back.userInteractionEnabled=NO;
    [base insertSubview:back belowSubview:web];
    shade=[[UIView alloc] initWithFrame:base.bounds]; shade.autoresizingMask=18;
    shade.backgroundColor=[UIColor colorWithRed:.05 green:.04 blue:.07 alpha:.34];
    [back addSubview:shade];
    panel=material(NO,NO);
    [makeGroup(back,8) addSubview:panel];
    foreground=[[UIView alloc] initWithFrame:base.bounds];
    foreground.autoresizingMask=18;foreground.userInteractionEnabled=NO;
    [base addSubview:foreground];
    for(int i=0;i<4;i++)groups[i]=makeGroup(foreground,i==0?11:9);
    for(int i=0;i<14;i++)slots[i]=[GlassSlot new];
}
- (void)prepareSheet:(WKWebView *)web {
    if (sheet) return;
    [snapshot removeFromSuperview];
    snapshot=[web snapshotViewAfterScreenUpdates:NO];
    if(snapshot){
        snapshot.frame=back.bounds;
        snapshot.autoresizingMask=18;
        [back insertSubview:snapshot belowSubview:shade];
    }
}
- (void)reset {
    for(int i=0;i<14;i++) [slots[i] hide];
    [snapshot removeFromSuperview];snapshot=nil;sheet=NO;back.hidden=YES;
}
- (void)layout:(NSDictionary *)p web:(WKWebView *)web {
    double viewport=[p[@"width"] doubleValue];
    if(viewport<=0)return;
    double scale=web.bounds.size.width/viewport;
    BOOL dark=[p[@"dark"] boolValue];
    foreground.overrideUserInterfaceStyle=back.overrideUserInterfaceStyle=dark?2:1;
    NSDictionary *body=p[@"panel"];
    if(body){
        // Sandwich the real material between the last scene and the transparent
        // WebKit sheet. Text, lists and fields always sit above the effect.
        if(!sheet){
            if(!snapshot)[self prepareSheet:web];
            sheet=YES;back.hidden=NO;
        }
        panel.frame=rectOf(body,scale);
        rounded(panel,[body[@"r"] doubleValue]*scale);
    }else if(sheet){
        sheet=NO;back.hidden=YES;[snapshot removeFromSuperview];snapshot=nil;
    }
    NSArray *specs=p[@"controls"];
    for(NSUInteger i=0;i<14;i++){
        if(i>=specs.count){[slots[i] hide];continue;}
        NSDictionary *spec=specs[i];
        NSUInteger group=[spec[@"group"] integerValue];
        if(group>=4){[slots[i] hide];continue;}
        [slots[i] apply:spec parent:groups[group] scale:scale];
    }
}
@end
