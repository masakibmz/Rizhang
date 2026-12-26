#pragma once
// The two compact controls share one draft timestamp. Dismissing either
// sheet without confirming leaves the entire value, including seconds, alone.
@interface RZEntryPicker:LedgerScreen{
 @public BOOL timeOnly;
    NSString *initial;
    Choice accept;
 @private UIDatePicker *picker;
}
@end
@implementation RZEntryPicker
- (void)viewDidLoad{
    [super viewDidLoad];
    self.title=timeOnly?@"选择时间":@"选择日期";
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"完成" style:2 target:self action:@selector(done)];
    picker=[UIDatePicker new];
    picker.locale=[NSLocale localeWithLocaleIdentifier:@"zh_CN"];
    picker.datePickerMode=timeOnly?0:1;
    picker.preferredDatePickerStyle=timeOnly?1:3;
    picker.date=toDate(initial)?:[NSDate date];
}
- (void)draw{
    double w=width-32;
    double h=timeOnly?216:hi(330,[picker sizeThatFits:(CGSize){w,500}].height);
    picker.frame=box(16,top,w,h);
    [scroll addSubview:picker];
    NSArray *shortcuts=timeOnly?@[@"现在"]:@[@"今天",@"昨天",@"前天"];
    double bw=(w+8)/shortcuts.count;
    for(long i=0;i<shortcuts.count;i++){
        UIButton *b=button(scroll,box(16+i*bw,top+h+6,bw-8,44),shortcuts[i],ORANGE,16,self,@selector(shortcut:),i);
        b.backgroundColor=PAPER;roundView(b,14);
    }
    [self finish:top+h+50];
}
- (void)shortcut:(UIButton *)b{
    picker.date=timeOnly?[NSDate date]:toDate(shift(today(),-b.tag,NO));
}
- (void)done{
    NSString *next=entryTimestamp(initial,stamp(picker.date),timeOnly);
    Choice handler=accept;
    [self dismissViewControllerAnimated:YES completion:^{handler(next);}];
}
@end
static void entryPicker(UIViewController *vc,NSString *current,BOOL timeOnly,Choice accept){
    RZEntryPicker *p=[RZEntryPicker new];p->initial=current;p->timeOnly=timeOnly;p->accept=[accept copy];
    UINavigationController *nav=[[UINavigationController alloc]initWithRootViewController:p];
    nav.modalPresentationStyle=1;nav.view.tintColor=ORANGE;
    UISheetPresentationController *sheet=nav.sheetPresentationController;
    double wanted=timeOnly?344:504;
    UISheetPresentationControllerDetent *size=[UISheetPresentationControllerDetent customDetentWithIdentifier:@"entryDate" resolver:^CGFloat(id<UISheetPresentationControllerDetentResolutionContext> context){
        return lo(wanted,context.maximumDetentValue);
    }];
    sheet.detents=@[size];
    sheet.prefersGrabberVisible=YES;
    [vc presentViewController:nav animated:YES completion:nil];
}
