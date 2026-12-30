#pragma once
// The picker and the wallet share all printed positions and the same
// aspect-fill image, contrast film and privacy-aware monetary strings.
static NSString *passCount(NSString *key){
    NSDictionary *bill=creditStatement(key);
    if(text(bill[@"due"]).length&&outstandingCredit(key,bill)>0)return creditDueCaption(bill,today());
    return F(@"%lu 笔",rowsForAccount(key).count);
}
static UIView *passBrand(UIView *host,NSDictionary *spec,NSString *name,double x,double y,double side,UIColor *ink){
    NSString *badge=cardIssuer(spec,name);
    if(RZLibrary[@"logos"][badge])return tile(host,x,y,side,badge);
    long kind=N(spec[@"type"]);
    return glyph(host,box(x,y,side,side),kind==3?@"banknote":kind==1?@"building.columns":@"creditcard",side*.70,ink);
}
static UILabel *printPass(UIView *face,UIView *identity,UIView *heading,NSDictionary *spec,NSString *account,NSString *name,
                            NSString *unit,NSString *value,NSString *count,BOOL known,UIColor *ink){
    long kind=N(spec[@"type"]);
    NSString *title=kindTitle(kind),*caption=creditType(kind)||savingsType(kind)?fundName(kind):@"可支配余额";
    double w=W(face),h=H(face);
    UIColor *muted=alpha(ink,.85);
    UILabel *owner=label(identity,box(62,9,w*.44-34,41),name,19,.56,ink,0);
    owner.minimumScaleFactor=.56;
    if(!EQ(name,title))label(heading,box(w-117,12,63,36),title,13,.27,muted,2);
    glyph(heading,box(w-47,10,31,40),@"wave.3.right",19,ink);
    if(kind==1||kind==2)picture(face,box(w*.059,h*.337,w*.105,w*.079),[UIImage imageNamed:@"chip"],0);
    label(face,box(21,h-83,w-42,20),caption,14,.15,muted,0);
    label(face,box(21,h-49,39,24),unit,15,.5,muted,0);
    UILabel *amount=amountLabel(face,box(64,h-63,w-161,46),value,known?30:22,.55,ink,0);
    amount.minimumScaleFactor=.50;
    label(face,box(w-93,h-53,73,30),count,13,.25,ink,2);
    return amount;
}
@interface RZCardDIY:LedgerScreen {
 @public
    id selection;
    NSDictionary *spec;
    NSString *account,*name,*count,*value;
    BOOL known;
    void (^apply)(id);
 @private
    UIView *preview,*check;
    UIScrollView *gallery;
    UISegmentedControl *source;
    RZPhotoRequest *request;
    NSMutableArray *photos;
    NSArray *designs;
    BOOL personal;
}
@end
@implementation RZCardDIY
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"卡面 DIY";
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"使用" style:2 target:self action:@selector(useCover)];
    request=[RZPhotoRequest new];photos=[NSMutableArray new];
    designs=arrayOrEmpty(RZLibrary[@"cardDesigns"]);
    personal=selection&&!cardDesign(selection);
    if(personal)[photos addObject:selection];
    // Include saved card photos on active accounts, never receipt images,
    // hidden accounts or other files in the application container.
    for(NSString *key in accounts()){
        NSString *photo=photoKey(accountInfo(key));
        if(validPhotoKey(photo)&&![photos containsObject:photo])[photos addObject:photo];
    }
}
- (void)useCover{
    if(request.busy){notice(self,@"正在处理照片",nil);return;}
    if(selection&&!readableCover(selection)){notice(self,@"无法读取卡面",@"请重新选择一张图片。");return;}
    void (^finish)(id)=apply;id result=selection;
    [self dismissViewControllerAnimated:easeOn() completion:^{finish(result);}];
}
- (void)refreshCover{
    UIView *last=preview.subviews.lastObject;
    id image=selection;
    UIView *paper=passArtwork(preview,preview.bounds,spec,account,image,W(preview));
    passBrand(paper,spec,account,20,14,32,passInk(spec,account,image));
    printPass(paper,paper,paper,spec,account,name,spec[@"displayCurrency"],value,count,known,passInk(spec,account,image));
    if(!last)return;
    if(!fadeTime()){[last removeFromSuperview];return;}
    paper.alpha=0;
    rzAnimate(fadeTime(),0,^{paper.alpha=1;},^(BOOL done){[last removeFromSuperview];});
}
- (void)mark:(UIView *)tile{
    [check removeFromSuperview];check=nil;
    if(!tile)return;
    check=block(tile,tile.bounds,CLEAR,12);check.userInteractionEnabled=NO;
    check.layer.borderWidth=2.5;check.layer.borderColor=ORANGE.CGColor;
    UIView *dot=block(check,box(W(tile)-26,5,21,21),ORANGE,10.5);
    dot.layer.borderColor=WHITE.CGColor;dot.layer.borderWidth=1;
    glyph(dot,dot.bounds,@"checkmark",11,onAccent());
}
- (void)selectCover:(UIButton *)sender{
    id item=personal?photos[sender.tag]:designs[sender.tag][@"id"];
    if(!readableCover(item)){notice(self,@"该图片已不可用",nil);return;}
    selection=item;[self mark:sender];[self refreshCover];feedback();
}
- (void)defaultCover{
    selection=nil;[self mark:nil];[self refreshCover];feedback();
}
- (void)showChoices{
    empty(gallery);check=nil;
    double w=W(gallery),gap=10;
    long columns=w<350?2:3;
    double cell=(w-2*RZInset-gap*(columns-1))/columns,h=cell/1.605;
    long total=personal?photos.count:designs.count;
    double selectedY=0;
    for(long i=0;i<total;i++){
        double x=RZInset+i%columns*(cell+gap),y=8+i/columns*(h+gap);
        id item=personal?photos[i]:designs[i][@"id"];
        NSString *title=F(@"%@，第 %ld 张",personal?@"我的照片":designs[i][@"group"],i+1);
        UIButton *chip=tap(gallery,box(x,y,cell,h),title,self,@selector(selectCover:),i);
        if(personal){
            glyph(chip,chip.bounds,@"photo",RZTypeSection,MUTED);
            artwork(chip,chip.bounds,item,nil,RZRadiusControl,lo(cell,RZThumbPixels/[UIScreen mainScreen].scale));
        }else picture(chip,chip.bounds,[UIImage imageNamed:designs[i][@"thumb"]],RZRadiusControl).contentMode=2;
        if([selection isEqual:item]){[self mark:chip];selectedY=y;}
    }
    if(!total)button(gallery,box(RZInset,20,w-2*RZInset,50),@"从相册选择卡面",ORANGE,16,self,@selector(upload),0);
    gallery.contentSize=(CGSize){w,hi(H(gallery),18+(total+columns-1)/columns*(h+gap))};
    placeScroll(gallery,hi(0,selectedY-(H(gallery)-h)*.5));
}
- (void)upload{
    __weak RZCardDIY *weak=self;
    [request pick:self card:YES done:^(NSArray *items){
        RZCardDIY *page=weak;if(!page||!items.count)return;
        page->selection=items.firstObject;[page->photos insertObject:items.firstObject atIndex:0];
        page->personal=YES;page->source.selectedSegmentIndex=1;
        [page showChoices];[page refreshCover];feedback();
    }];
}
- (void)changeSource{
    personal=source.selectedSegmentIndex==1;[self showChoices];feedback();
}
- (void)draw{
    scroll.scrollEnabled=NO;
    double w=width-2*RZInset,h=w/1.605,y=top+12;
    preview=block(scroll,box(RZInset,y,w,h),CLEAR,RZRadiusCard);
    elevatedStyle(preview,RZRadiusCard,RZCardShadow);[self refreshCover];
    y+=h+10;
    button(scroll,box(RZInset,y,76,44),@"默认图案",MUTED,15,self,@selector(defaultCover),0);
    UIButton *upload=tap(scroll,box(width-RZInset-114,y,114,44),@"从相册选择",self,@selector(upload),0);
    glyph(upload,box(0,0,23,44),@"photo.badge.plus",17,ORANGE);
    label(upload,box(26,0,88,44),@"从相册选择",15,.26,ORANGE,2);
    y+=49;
    source=segments(@[F(@"鸣潮  %lu",designs.count),@"我的照片"],@"卡面来源");
    source.frame=box(RZInset,y,w,34);source.selectedSegmentIndex=personal?1:0;
    [source addTarget:self action:@selector(changeSource) forControlEvents:changedEvent];[scroll addSubview:source];
    y+=43;
    gallery=[[RZButtonScroll alloc]initWithFrame:box(0,y,width,hi(1,height-bottom-y))];
    boundScroll(gallery);[scroll addSubview:gallery];[self showChoices];
}
@end
