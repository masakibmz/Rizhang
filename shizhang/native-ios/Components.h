#pragma once
// Stable bounds and a single replaceable layer animation. The model text and
// accessibility value change immediately, even while the old digits roll out.
static UILabel *amountLabel(UIView *host,CGRect frame,NSString *value,double size,double weight,UIColor *ink,int align){
    UILabel *v=label(host,frame,value,size,weight,ink,align);
    v.minimumScaleFactor=.48;v.clipsToBounds=YES;
    return v;
}
static NSString *calendarAmount(NSInteger amount,BOOL income){
    if(Hidden||fabs((double)amount)<1.e10)return calendarFigure(amount,income);
    return F(@"%@%.1f亿",income?@"+":amount<0?@"退":@"−",fabs((double)amount)/1.e10);
}
static void rollAmount(UILabel *v,NSString *value,BOOL up){
    if(EQ(v.text,value))return;
    NSString *key=@"rz.amount";
    [v.layer removeAnimationForKey:key];
    // Recycled cells, concealed balances and first layout never expose a
    // previous number. The live graph already owns its interpolation clock.
    if(!Hidden&&v.window&&v.text.length&&value.length&&![v.text containsString:@"•"]&&
       ![value containsString:@"•"]&&motionLevel()!=RZMotionOff){
        CATransition *roll=[CATransition animation];
        roll.duration=motionSeconds(motionLevel(),MotionSpec.tap);
        roll.type=easeOn()?kCATransitionPush:kCATransitionFade;
        if(easeOn())roll.subtype=up?kCATransitionFromTop:kCATransitionFromBottom;
        [v.layer addAnimation:roll forKey:key];
    }
    v.text=value;
}
// Coordinated amounts share the chart's existing display link. A new target
// starts at the last displayed cent. Never animate from or to a privacy mask.
@interface RZRollingAmount:UILabel{
    NSInteger start,visible,goal;
    BOOL initialized;
}
- (void)moveTo:(NSInteger)cents;
- (void)resume;
- (void)paint:(double)fraction;
@end
@implementation RZRollingAmount
- (void)moveTo:(NSInteger)cents{
    goal=Hidden?0:cents;
    self.accessibilityLabel=money(goal);
    if(!initialized||Hidden||!self.window||!easeOn()){
        if(initialized&&!Hidden)rollAmount(self,money(goal),goal>=visible);
        else self.text=money(goal);
        initialized=!Hidden;visible=goal;
    }
    start=visible;
}
- (void)resume{start=visible;}
- (void)paint:(double)fraction{
    if(Hidden){if(initialized)[self moveTo:0];return;}
    if(visible==goal)return;
    NSInteger next=rzAmountAt(start,goal,fraction);
    if(next!=visible){self.text=money(next);visible=next;}
}
@end
static RZRollingAmount *rollingAmount(UIView *host,CGRect frame,double size,UIColor *ink,int align){
    RZRollingAmount *amount=[[RZRollingAmount alloc]initWithFrame:frame];
    amount.font=rzFont(size,size>RZTypeAmount?RZHeavy:RZBold);
    amount.textColor=ink;amount.textAlignment=align;
    amount.adjustsFontSizeToFitWidth=YES;amount.minimumScaleFactor=.42;amount.clipsToBounds=YES;
    [host addSubview:amount];return amount;
}
static void amountFieldStyle(UITextField *field,double size){
    field.font=rzFont(size,RZSemibold);field.keyboardType=8;
    [field addTarget:[HapticsManager class] action:@selector(amountKey:) forControlEvents:1<<17];
}
static UIImageView *disclosure(UIView *host,CGRect frame){
    return glyph(host,frame,@"chevron.right",RZTypeSmall,MUTED);
}
static void trailingValue(UIView *host,CGRect frame,NSString *value,double size,double weight,UIColor *ink){
    double x=frame.origin.x,y=frame.origin.y,w=frame.size.width,h=frame.size.height;
    label(host,box(x,y,w-RZDisclosure-6,h),value,size,weight,ink,2);
    disclosure(host,box(x+w-RZDisclosure,y,RZDisclosure,h));
}
static void selectionStyle(UIView *host,BOOL selected,UIColor *rest,double radius){
    roundView(host,radius);
    host.backgroundColor=selected?selectionTint():rest;
    host.layer.borderWidth=selected?1:0;
    host.layer.borderColor=selected?alpha(ORANGE,.48).CGColor:0;
}
static UIImageView *selectionMark(UIView *host,CGRect frame){
    return glyph(host,frame,@"checkmark.circle.fill",lo(RZTypeSection,frame.size.width-2),ORANGE);
}
static UIView *badgeSurface(UIView *host,CGRect frame,UIColor *ink){
    UIView *tag=block(host,frame,alpha(ink,isNight()?.15:.085),RZRadiusBadge);
    tag.userInteractionEnabled=NO;return tag;
}
static UISegmentedControl *segments(NSArray *items,NSString *title){
    UISegmentedControl *control=[[UISegmentedControl alloc]initWithItems:items];
    control.accessibilityLabel=title;
    return control;
}
// UIKit sizes switches differently across system designs. Align the actual
// control to the card gutter, then use its leading edge to lay out the text.
static UISwitch *rowSwitch(UIView *host,double y,double height,NSString *title,BOOL on){
    UISwitch *control=[UISwitch new];
    control.on=on;control.onTintColor=ORANGE;control.accessibilityLabel=title;
    [host addSubview:control];[control sizeToFit];
    control.center=(CGPoint){W(host)-RZInset-W(control)*.5,y+height*.5};
    return control;
}
static void menuChoices(UIButton *owner,NSArray *items,NSInteger selected,void (^select)(NSInteger)){
    NSMutableArray *actions=[NSMutableArray new];
    for(NSInteger i=0;i<items.count;i++){
        UIAction *action=[UIAction actionWithTitle:items[i] image:nil identifier:nil handler:^(UIAction *a){select(i);}];
        action.state=i==selected?1:0;
        [actions addObject:action];
    }
    owner.menu=[UIMenu menuWithTitle:@"" children:actions];owner.showsMenuAsPrimaryAction=YES;
}
// Right-aligned values in form rows share a baseline and an independent
// hit target covering the full row. A leading icon is optional.
static UIButton *valueRow(UIView *host,CGRect frame,NSString *name,NSString *value,double leading,
                          id target,SEL action,long tag){
    double w=frame.size.width,h=frame.size.height,space=w-leading-RZSpaceL;
    UIButton *row=tap(host,frame,F(@"%@，%@",name,value),target,action,tag);
    double title=lo(space*.50,hi(68,name.length*RZTypeBody+2));
    label(row,box(leading,0,title,h),name,RZTypeBody,RZMedium,INK,0);
    trailingValue(row,box(leading+title+RZSpaceS,0,space-title-RZSpaceS,h),value,RZTypeValue,RZRegular,MUTED);
    return row;
}
// Compact variants omit the hint before reducing the 44pt action.
static UIButton *emptyState(UIView *host,CGRect frame,NSString *icon,NSString *title,NSString *hint,
                            NSString *action,id target,SEL selector){
    UIView *panel=block(host,frame,CLEAR,0);
    double w=W(panel),h=H(panel),pad=RZSpaceM;
    BOOL explain=hint.length&&h>=RZEmptyHeight;
    double mark=h>=114?36:0,line=26,detail=explain?22:0;
    double y=hi(0,(h-mark-line-detail-RZAction-RZSpaceXS)*.5);
    if(mark){
        glyph(panel,box(0,y,w,mark),icon,RZTypeTitle,ORANGE);
        y+=mark;
    }
    label(panel,box(pad,y,w-2*pad,line),title,RZTypeBody,RZSemibold,INK,1);
    y+=line;
    if(explain)label(panel,box(pad,y,w-2*pad,detail),hint,RZTypeCaption,RZRegular,MUTED,1);
    y+=detail+RZSpaceXS;
    double bw=lo(w-2*pad,hi(112,action.length*RZTypeValue+2*RZSpaceL));
    UIButton *b=button(panel,box((w-bw)*.5,y,bw,RZAction),action,ORANGE,RZTypeValue,target,selector,0);
    b.backgroundColor=selectionTint();roundView(b,RZRadiusControl);
    return b;
}
// The sheet's safe area owns the viewport throughout detent changes.
// Only constrain it to the keyboard while the search field is editing.
static NSLayoutConstraint *anchorSearchTable(UITableView *table,UIView *host,double inset,double header,double gap){
    table.translatesAutoresizingMaskIntoConstraints=NO;
    [table.leadingAnchor constraintEqualToAnchor:host.leadingAnchor constant:inset].active=YES;
    [table.trailingAnchor constraintEqualToAnchor:host.trailingAnchor constant:-inset].active=YES;
    [table.topAnchor constraintEqualToAnchor:host.safeAreaLayoutGuide.topAnchor constant:header].active=YES;
    [table.heightAnchor constraintGreaterThanOrEqualToConstant:74].active=YES;
    NSLayoutConstraint *edge=[table.bottomAnchor constraintEqualToAnchor:host.safeAreaLayoutGuide.bottomAnchor constant:-gap];
    edge.priority=998;edge.active=YES;
    NSLayoutConstraint *limit=[table.bottomAnchor constraintLessThanOrEqualToAnchor:host.keyboardLayoutGuide.topAnchor constant:-gap];
    limit.priority=999;
    return limit;
}
static double searchEmptyHeight(UITableView *table){return lo(RZEmptyHeight,hi(74,H(table)));}
// Keep the action above the keyboard even in a compact detent.
static UIView *emptySearch(UIView *host,UITableView *table,NSString *title,NSString *action,id owner,SEL selector){
    CGRect f=table.frame;
    double h=searchEmptyHeight(table);
    UIView *panel=block(host,box(f.origin.x,f.origin.y,W(table),h),CLEAR,0);
    emptyState(panel,panel.bounds,@"magnifyingglass",title,nil,action,owner,selector);
    return panel;
}
