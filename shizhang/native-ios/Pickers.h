#pragma once
static NSString *badgeName(NSString *name){NSString *s=text(accountInfo(name)[@"issuer"]);return s.length?s:standardLabel(name);}
static NSString *kindTitle(long k){return text(typeNames()[k][0]);}
static UIColor *material(NSDictionary *spec,NSString *name){
   NSString *badge=text(spec[@"issuer"]);if(!badge.length)badge=standardLabel(name);
   long color=N(RZLibrary[@"tints"][badge]);
   long idx=N(spec[@"paint"]);if(idx<0||idx>5)idx=1;
   if(!color||[spec[@"manual"] boolValue])color=N(RZLibrary[@"paint"][idx]);
   return rgb(color?:0x224dda);
}
static UIView *passArtwork(UIView *host,CGRect frame,NSDictionary *spec,NSString *name,long number){
   long k=N(spec[@"type"]),paint=N(spec[@"paint"]);
   BOOL autoInk=!N(spec[@"manual"])&&N(RZLibrary[@"tints"][text(spec[@"issuer"])?:@""]);
   UIView *paper=block(host,frame,material(spec,name),lo(22,frame.size.height*.16));
   paper.clipsToBounds=YES;
   gradient(paper,alpha(WHITE,.13),alpha([UIColor blackColor],.30),paper.layer.cornerRadius);
   picture(paper,paper.bounds,[UIImage imageNamed:F(@"card-%ld",autoInk?(k==2?7L:6L):paint)],0);
   if(k==1||k==2)picture(paper,box(W(paper)*.064,H(paper)*.34,W(paper)*.1,W(paper)*.077),[UIImage imageNamed:@"chip"],0);
   return paper;
}
static void editFunds(UIViewController *,NSString *,Choice);
@interface RZAccount:LedgerScreen{
 @public NSString *original;long initialKind;
 Choice callback;
 UITextField *nameField,*amountField;
 NSString *issuer;
 long kind,paint;
 BOOL manual,typed,saving,moreTypes;
}
@end
@implementation RZAccount
- (void)viewDidLoad{
 [super viewDidLoad];self.title=original?@"编辑账户":@"新建账户";
 self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"保存" style:2 target:self action:@selector(save)];
 NSDictionary *spec=original?accountInfo(original):nil;
 kind=original?accountKind(original):(initialKind?:1);paint=original?N(spec[@"paint"]):kind;manual=N(spec[@"manual"])!=0;
 if(paint<0||paint>5)paint=1;
 issuer=text(spec[@"issuer"]);
 nameField=[UITextField new];nameField.text=original?accountDisplay(original):@"";nameField.placeholder=@"账户名称";
 nameField.returnKeyType=9;typed=original!=nil;
 [nameField addTarget:self action:@selector(named) forControlEvents:1<<17];
 [nameField addTarget:self action:@selector(done) forControlEvents:1<<19];
 amountField=[UITextField new];amountField.placeholder=@"未填写";amountField.textAlignment=2;amountField.keyboardType=8;amountField.font=[UIFont systemFontOfSize:21 weight:.5];
 if(original&&knownAccount(original))amountField.text=decimal(currentFunds(original));
}
- (void)named{typed=!!nameField.text.length;}
- (void)done{[self.view endEditing:YES];}
- (NSDictionary *)spec{
 return @{@"label":text(nameField.text),@"issuer":issuer?:@"",@"type":@(kind),@"paint":@(paint),@"manual":@(manual)};
}
- (void)draw{
 double w=width-36,y=top+12;
 UIView *card=block(scroll,box(18,y,w,99),PAPER,21);
 UIView *face=passArtwork(card,box(12,12,w*.345,75),[self spec],nameField.text,0);
 tile(face,8,7,22,issuer.length?issuer:@"银行卡");
 double x=W(face)+24;
 nameField.frame=box(x,7,w-x-12,38);[card addSubview:nameField];separator(card,x,48);
 label(card,box(x,53,w-x-76,38),@"自动配色",14,.1,MUTED,0);
 UISwitch *sw=[UISwitch new];sw.on=!manual;sw.onTintColor=ORANGE;sw.frame=box(w-65,56,51,31);[sw addTarget:self action:@selector(adapt:) forControlEvents:changedEvent];[card addSubview:sw];
 y+=110;
 if(manual){for(long i=0;i<6;i++){
  UIButton *dot=button(scroll,box(18+w*(i+.5)/6-17,y,34,34),i==paint?@"✓":@"",WHITE,17,self,@selector(color:),i);
  dot.backgroundColor=rgb(N(RZLibrary[@"paint"][i]));roundView(dot,17);
 }y+=45;}
 card=block(scroll,box(18,y,w,62),PAPER,18);
 label(card,box(15,0,86,62),fundName(kind),16,.25,INK,0);
 amountField.frame=box(103,2,w-119,58);[card addSubview:amountField];y+=74;
 label(scroll,box(22,y,w,32),@"账户类型",16,.42,INK,0);y+=37;
 NSArray *types=typeNames();
 BOOL expanded=moreTypes||kind>=5;
 long shown=expanded?types.count:lo(5,types.count);
 double cw=(w-14)/3;
 for(long i=0;i<shown;i++){
   UIButton *b=button(scroll,box(18+i%3*(cw+7),y+i/3*49,cw,42),kindTitle(i),i==kind?ORANGE:INK,14,self,@selector(type:),i);
   b.backgroundColor=i==kind?alpha(ORANGE,.11):PAPER;roundView(b,14);
   if(i==kind){b.layer.borderColor=ORANGE.CGColor;b.layer.borderWidth=1.2;}
 }
 if(types.count>5&&kind<5){
   button(scroll,box(18+shown%3*(cw+7),y+shown/3*49,cw,42),expanded?@"收起  ⌃":@"更多类型  ⌄",ORANGE,14,self,@selector(toggleTypes),0);
   shown++;
 }
 y+=((shown+2)/3)*49+5;
 NSArray *bank=kind==1||kind==2||kind==5?RZLibrary[@"bankNames"]:typeNames()[kind];
 if(bank==typeNames()[kind])bank=bank.count>3?bank[3]:nil;
 if(bank.count){
  label(scroll,box(22,y,w,32),kind==1||kind==2||kind==5?@"所属银行":@"平台",16,.42,INK,0);y+=36;
  double gw=(w-18)/4;
  for(long i=0;i<bank.count;i++){
    NSString *s=bank[i];UIButton *b=tap(scroll,box(18+i%4*(gw+6),y+i/4*70,gw,64),s,self,@selector(pick:),i);
    b.backgroundColor=EQ(issuer,s)?alpha(ORANGE,.09):PAPER;roundView(b,14);
    tile(b,(gw-27)/2,6,27,s);label(b,box(2,37,gw-4,22),s,12.5,.18,EQ(s,issuer)?ORANGE:INK,1);
    if(EQ(s,issuer)){b.layer.borderColor=ORANGE.CGColor;b.layer.borderWidth=1.3;}
  }
  y+=((bank.count+3)/4)*70;
 }
 [self finish:y+10];
}
- (void)adapt:(UISwitch *)s{manual=!s.on;[self reload];}
- (void)toggleTypes{[self done];moreTypes=!moreTypes;[self reload];feedback();}
- (void)color:(UIButton *)b{paint=b.tag;[self reload];}
- (void)type:(UIButton *)b{
 [self done];if(kind==b.tag)return;kind=b.tag;issuer=@"";if(!manual)paint=N(typeNames()[kind][2]);
 if(!typed)nameField.text=kindTitle(kind);feedback();[self reload];
}
- (void)pick:(UIButton *)b{
 [self done];issuer=EQ(issuer,b.accessibilityLabel)?@"":b.accessibilityLabel;
 if(!typed)nameField.text=issuer.length?((kind==1||kind==2||kind==5)?F(@"%@%@",issuer,kindTitle(kind)):issuer):kindTitle(kind);
 feedback();[self reload];
}
- (void)save{
 if(saving)return;
 NSString *name=[text(nameField.text) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
 if(!name.length){notice(self,@"请输入账户名称",nil);return;}
 for(NSString *a in accounts())if(!EQ(a,original)&&(EQ(a,name)||EQ(accountDisplay(a),name))){notice(self,@"已有同名账户",nil);return;}
 if(amountField.text.length&&parseAmount(amountField.text)<0){notice(self,@"请检查金额",@"最多保留两位小数");return;}
 nameField.text=name;
 NSString *uid=original?:name;
 if(!configureAccount(uid,[self spec],text(amountField.text))){notice(self,@"未保存",ReadError);return;}
 saving=YES;impact();Choice fn=callback;
 [self dismissViewControllerAnimated:YES completion:^{if(fn)fn(uid);refreshPage();}];
}
@end
static void newAccountOfKind(UIViewController *vc,long kind,Choice cb){
 RZAccount *a=[RZAccount new];a->initialKind=kind;a->callback=[cb copy];showSheet(vc,a);
}
static void editFunds(UIViewController *vc,NSString *original,Choice cb){
 RZAccount *a=[RZAccount new];a->original=original;a->callback=[cb copy];showSheet(vc,a);
}
static void warnBalance(UIViewController *vc,NSDictionary *err,Choice swap,Choice edited){
 NSString *a=err[@"name"];BOOL credit=creditType(accountKind(a)),known=knownAccount(a);
 NSString *noun=credit?@"额度":@"余额";
 NSString *caption=known?F(@"本次需扣 %@，可用 %@",money(N(err[@"need"])),money(currentFunds(a))):F(@"请先填写%@",fundName(accountKind(a)));
 UIAlertController *alert=[UIAlertController alertControllerWithTitle:F(@"%@%@",known?@"可用":@"",known?F(@"%@不足",noun):F(@"%@未填写",noun)) message:F(@"%@\n%@",accountDisplay(a),caption) preferredStyle:1];
 if(swap)[alert addAction:[UIAlertAction actionWithTitle:@"更换账户" style:0 handler:^(UIAlertAction *x){swap(a);}]];
 [alert addAction:[UIAlertAction actionWithTitle:F(@"%@%@",known?@"修改":@"填写",noun) style:0 handler:^(UIAlertAction *x){editFunds(vc,a,edited);}]];
 [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];[vc presentViewController:alert animated:YES completion:nil];
}
#import "ChoiceRow.h"
typedef NSString *(^CategorySync)(RZCategoryAction,NSString *);
static void renameCategory(UIViewController *vc,NSString *kind,NSString *parent,NSString *key,void (^done)(void)){
    NSString *current=categoryTitle(kind,parent,key);
    inputText(vc,parent.length?@"细项改名":@"分类改名",current,NO,^(NSString *value){
        if(EQ(cleanCategoryName(value),current))return;
        NSString *why=nil;
        if(!changeCategory(kind,parent,key,value,RZCatRename,&why)){notice(vc,@"未能改名",why);return;}
        done();
    });
}
@interface RZChooser:LedgerScreen <UITableViewDataSource,UITableViewDelegate,UISearchBarDelegate,UIGestureRecognizerDelegate>{
 @public NSArray *names; NSString *chosen; Choice chooseBlock; BOOL account;
 UITableView *table;UISearchBar *search;NSArray *filtered;
 NSString *categoryKind,*parent;
 CategorySync updated;
 @private NSString *removed,*createKey;
 UIButton *undoButton;
 RZChoiceCell *openRow;
 double startTravel;
 BOOL startedOpen,armed;
}
- (void)closeActions;
- (BOOL)manage:(RZChoiceCell *)row deleting:(BOOL)deleting;
@end
@implementation RZChooser
- (void)viewDidLoad{
 [super viewDidLoad];filtered=names;search=[UISearchBar new];search.delegate=self;search.placeholder=account?@"搜索账户":@"搜索分类或品牌";search.searchBarStyle=2;[self.view addSubview:search];
 table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];boundScroll(table);table.rowHeight=58;table.dataSource=self;table.keyboardDismissMode=1;table.separatorStyle=0;table.backgroundColor=PAPER;roundView(table,21);table.clipsToBounds=YES;[self.view addSubview:table];scroll.hidden=YES;
 if((account||categoryKind)&&[names.lastObject hasPrefix:@"＋ "]){
    createKey=names.lastObject;
    names=[names subarrayWithRange:(NSRange){0,names.count-1}];filtered=names;
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:account?@"新建账户":parent.length?@"添加细项":@"添加分类" style:0 target:self action:@selector(createOption)];
 }
 if(categoryKind){
    search.placeholder=parent.length?@"搜索细项或品牌 · 左滑管理":@"搜索分类 · 左滑管理";
    table.delegate=self;
    UIPanGestureRecognizer *pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(rowPan:)];
    pan.delegate=self;pan.maximumNumberOfTouches=1;
    [table addGestureRecognizer:pan];
    [table.panGestureRecognizer requireGestureRecognizerToFail:pan];
 }
}
- (void)createOption{
    NSString *key=createKey;Choice f=chooseBlock;
    [self dismissViewControllerAnimated:YES completion:^{f(key);}];
}
- (NSString *)display:(NSString *)key{
    if([key hasPrefix:@"＋ "])return [key substringFromIndex:2];
    if(!categoryKind)return account?accountDisplay(key):key;
    if(!key.length)return F(@"只记%@",categoryTitle(categoryKind,nil,parent));
    return categoryTitle(categoryKind,parent,key);
}
- (void)draw{[self closeActions];search.frame=box(8,top,width-16,54);table.frame=box(16,top+60,width-32,height-top-bottom-75);[table reloadData];}
- (NSInteger)tableView:(UITableView *)tv numberOfRowsInSection:(NSInteger)section{return filtered.count;}
- (UITableViewCell *)tableView:(UITableView *)tv cellForRowAtIndexPath:(NSIndexPath *)p{
 RZChoiceCell *cell=(RZChoiceCell *)[tv dequeueReusableCellWithIdentifier:@"choice"];
 if(!cell){cell=[[RZChoiceCell alloc]initWithStyle:0 reuseIdentifier:@"choice"];cell.selectionStyle=0;}
 if(cell==openRow)openRow=nil;
 [cell dragTo:0];cell->key=nil;cell->check=nil;cell->editButton=cell->deleteButton=nil;
 cell.accessibilityCustomActions=nil;
 UIView *body=cell.contentView;empty(body);NSString *s=filtered[p.row];double w=W(tv);
 UIView *b;
 if(categoryKind){
    b=block(body,box(0,0,w,58),CLEAR,0);b.clipsToBounds=YES;
    cell.accessibilityLabel=[self display:s];
 }else b=tap(body,box(0,0,w,58),s,self,@selector(use:),p.row);
 NSString *badge=account?badgeName(s):s.length?s:parent;
 if([s hasPrefix:@"＋"])glyph(b,box(14,10,32,38),@"plus",19,ORANGE);else tile(b,14,12,34,badge);
 BOOL checked=EQ(chosen,s);
 NSString *title=[self display:s];
 cell->nameLabel=label(b,box(60,10,w-97-(account?99:0),38),title,16,.22,checked||[s hasPrefix:@"＋"]?ORANGE:INK,0);
 if(checked)cell->check=glyph(b,box(w-32,14,24,30),@"checkmark",17,ORANGE);
 if(account&&![s hasPrefix:@"＋"]&&!EQ(s,@"不指定账户")&&!EQ(s,@"最近使用"))label(b,box(w-148,10,110,38),fundText(s),14,.25,MUTED,2);
 if(categoryKind&&s.length&&![s hasPrefix:@"＋"]){
    cell->key=s;cell->rowWidth=w;cell->nameLabel.minimumScaleFactor=.86;
    BOOL fixed=defaultCategoryKey(categoryKind,parent,s);
    UIColor *red=rgb(isNight()?0xff858c:0xc83946);
    __weak RZChooser *owner=self;
    __weak RZChoiceCell *weakCell=cell;
    NSMutableArray *access=[NSMutableArray new];
    for(int i=0;i<(fixed?1:2);i++){
        UIColor *tint=i?red:ORANGE;
        NSString *name=i?@"删除":@"改名";
        UIButton *action=button(b,box(w,7,60,44),name,tint,15,self,@selector(rowButton:),i);
        action.backgroundColor=alpha(tint,isNight()?.19:.11);roundView(action,15);
        if(i)cell->deleteButton=action;else cell->editButton=action;
        [access addObject:[[UIAccessibilityCustomAction alloc]initWithName:name actionHandler:^BOOL(UIAccessibilityCustomAction *a){
            return [owner manage:weakCell deleting:i==1];
        }]];
    }
    cell.accessibilityCustomActions=access;
    [cell dragTo:0];
 }
 if(p.row+1<filtered.count)block(b,box(60,57.5,w-72,.5),alpha([UIColor separatorColor],.4),0).userInteractionEnabled=NO;
 return cell;
}
- (void)searchBar:(UISearchBar *)bar textDidChange:(NSString *)q{
 [self closeActions];
 NSMutableArray *out=[NSMutableArray new];
 for(NSString *s in names){
    if(categoryKind&&categoryRemoved(categoryKind,parent,s))continue;
    if(!q.length||[F(@"%@ %@ %@",[self display:s],s,text(RZLibrary[@"keywords"][s])).lowercaseString containsString:q.lowercaseString])
        [out addObject:s];
 }
 filtered=out;
 [table reloadData];
}
- (void)tableView:(UITableView *)tv didSelectRowAtIndexPath:(NSIndexPath *)path{
    if(!categoryKind||path.row<0||path.row>=filtered.count)return;
    if(openRow){[self closeActions];return;}
    NSString *key=filtered[path.row];Choice f=chooseBlock;
    [self dismissViewControllerAnimated:YES completion:^{f(key);}];
}
- (BOOL)tableView:(UITableView *)tv canEditRowAtIndexPath:(NSIndexPath *)path{return NO;}
- (void)undoRemoval{
    if(!removed)return;
    NSString *why=nil;
    if(!changeCategory(categoryKind,parent,removed,nil,RZCatRestore,&why)){
        notice(self,@"未能恢复",why);return;
    }
    chosen=updated(RZCatRestore,removed);
    removed=nil;[undoButton removeFromSuperview];undoButton=nil;
    [self searchBar:search textDidChange:search.text];feedback();
}
- (void)expireRemoval:(UIButton *)banner{
    if(banner!=undoButton)return;
    [UIView animateWithDuration:easeOn()?.18:0 animations:^{banner.alpha=0;} completion:^(BOOL ok){
        [banner removeFromSuperview];
        if(banner==self->undoButton){self->undoButton=nil;self->removed=nil;}
    }];
}
- (void)offerUndo:(NSString *)key{
    [undoButton removeFromSuperview];removed=key;
    double w=lo(320,width-54);
    undoButton=tap(self.view,box((width-w)*.5,height-bottom-62,w,49),@"撤销删除",self,@selector(undoRemoval),0);
    undoButton.backgroundColor=INK;roundView(undoButton,19);roundedShadow(undoButton,19,8,3,.16);
    label(undoButton,box(16,0,w-94,49),F(@"已移除「%@」",[self display:key]),14,.18,PAPER,0);
    label(undoButton,box(w-72,0,56,49),@"撤销",15,.48,PAPER,2);
    appear(undoButton,7);
    [self performSelector:@selector(expireRemoval:) withObject:undoButton afterDelay:3.2];
}
- (void)closeActions{
    [openRow settle:0];openRow=nil;armed=NO;
}
- (void)scrollViewWillBeginDragging:(UIScrollView *)view{[self closeActions];}
- (void)tableView:(UITableView *)tv didEndDisplayingCell:(UITableViewCell *)cell forRowAtIndexPath:(NSIndexPath *)path{
    if(cell==openRow)[self closeActions];
}
- (RZChoiceCell *)originFor:(UIPanGestureRecognizer *)pan{
    CGPoint point=[pan locationInView:table],delta=[pan translationInView:table];
    NSIndexPath *path=[table indexPathForRowAtPoint:(CGPoint){point.x-delta.x,point.y-delta.y}];
    return path?(RZChoiceCell *)[table cellForRowAtIndexPath:path]:nil;
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)gesture{
    UIPanGestureRecognizer *pan=(UIPanGestureRecognizer *)gesture;
    CGPoint v=[pan velocityInView:table];
    if(fabs(v.x)<=fabs(v.y)*1.18||table.decelerating)return NO;
    RZChoiceCell *row=[self originFor:pan];
    return row&&row->editButton&&(v.x<0||row==openRow||row->travel>0);
}
- (void)rowPan:(UIPanGestureRecognizer *)pan{
    if(pan.state==1){
        RZChoiceCell *row=[self originFor:pan];
        if(!row||!row->editButton)return;
        startedOpen=row==openRow;
        if(!startedOpen)[self closeActions];
        openRow=row;startTravel=row->travel;armed=NO;
    }
    RZChoiceCell *row=openRow;if(!row)return;
    BOOL canDelete=row->deleteButton!=nil;
    RZChoiceSize size=choiceSize(row->rowWidth,canDelete);
    double delta=[pan translationInView:table].x;
    double travel=hi(0,startTravel-delta);
    if(pan.state<=2){
        [row dragTo:lo(size.threshold,travel)];
        BOOL crossed=canDelete&&travel>=size.threshold;
        if(crossed&&!armed)feedback();
        armed=crossed;return;
    }
    double speed=[pan velocityInView:table].x;
    int dest=pan.state==3?choiceDestination(row->rowWidth,travel,speed,canDelete):startedOpen;
    if(dest==2){[self manage:row deleting:YES];return;}
    if(dest)[row settle:size.span];else [self closeActions];
}
- (void)rowButton:(UIButton *)button{
    RZChoiceCell *row=openRow;
    if(row&&(button==row->editButton||button==row->deleteButton))[self manage:row deleting:button==row->deleteButton];
}
- (BOOL)manage:(RZChoiceCell *)row deleting:(BOOL)deleting{
    if(!row||!row->key.length||self.presentedViewController)return NO;
    NSIndexPath *path=[table indexPathForCell:row];
    NSString *key=row->key;
    if(!path||path.row>=filtered.count||!EQ(filtered[path.row],key))return NO;
    [search resignFirstResponder];
    if(!deleting){
        [self closeActions];
        renameCategory(self,categoryKind,parent,key,^{
            self->chosen=self->updated(RZCatRename,key);
            [self searchBar:self->search textDidChange:self->search.text];
        });
        return YES;
    }
    if(!row->deleteButton||defaultCategoryKey(categoryKind,parent,key))return NO;
    NSString *why=nil;
    if(!changeCategory(categoryKind,parent,key,nil,RZCatDelete,&why)){
        [self closeActions];notice(self,@"未能删除",why);return NO;
    }
    openRow=nil;armed=NO;
    NSMutableArray *next=[filtered mutableCopy];[next removeObjectAtIndex:path.row];filtered=next;
    chosen=updated(RZCatDelete,key);
    [table deleteRowsAtIndexPaths:@[path] withRowAnimation:easeOn()?2:5];
    [self offerUndo:key];return YES;
}
- (void)use:(UIButton *)b{
 NSString *s=b.accessibilityLabel;Choice f=chooseBlock;
 [self dismissViewControllerAnimated:YES completion:^{f(s);}];
}
@end
static void choices(UIViewController *vc,NSString *title,NSArray *names,NSString *current,BOOL account,Choice block){
 RZChooser *picker=[RZChooser new];picker.title=title;picker->names=names;picker->chosen=current;picker->account=account;picker->chooseBlock=[block copy];showSheet(vc,picker);
}
static void categoryChoices(UIViewController *vc,NSString *kind,NSString *parent,NSArray *names,NSString *current,CategorySync updated,Choice block){
    RZChooser *picker=[RZChooser new];
    picker.title=parent.length?categoryTitle(kind,nil,parent):F(@"%@分类",kind);
    picker->categoryKind=kind;picker->parent=parent;picker->names=names;picker->chosen=current;
    picker->updated=[updated copy];picker->chooseBlock=[block copy];
    showSheet(vc,picker);
}
