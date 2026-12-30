#pragma once
static NSString *badgeName(NSString *name){return cardIssuer(accountInfo(name),name);}
static NSString *kindTitle(long k){return savingsType(k)?@"银行存款":text(typeNames()[k][0]);}
static UIColor *material(NSDictionary *spec,NSString *name){
   long color=N(RZLibrary[@"tints"][cardIssuer(spec,name)]);
   long idx=N(spec[@"paint"]);if(idx<0||idx>5)idx=1;
   if(!color||N(spec[@"manual"]))color=N(RZLibrary[@"paint"][idx]);
   return rgb(color?:0x224dda);
}
static BOOL readableCover(id choice){
    return cardDesign(choice)!=nil||ledgerPhoto(choice)!=nil;
}
static UIColor *passInk(NSDictionary *spec,NSString *name,id photo){
    return !photo&&N(bankArtwork(spec,name)[@"light"])?rgb(0x19293a):WHITE;
}
@interface RZPassArtwork:UIView
@property(strong) RZArtworkView *imageLayer;
@end
@implementation RZPassArtwork @end
static RZPassArtwork *passArtwork(UIView *host,CGRect frame,NSDictionary *spec,NSString *name,id photo,double displayWidth){
    double w=frame.size.width,h=frame.size.height,r=lo(RZRadiusCard,lo(w,h)*.16);
    RZPassArtwork *paper=[[RZPassArtwork alloc]initWithFrame:frame];
    paper.backgroundColor=material(spec,name);roundView(paper,r);[host addSubview:paper];
    paper.clipsToBounds=YES;paper.userInteractionEnabled=NO;
    NSDictionary *design=bankArtwork(spec,name);
    if(photo||design[@"file"]){
        if(photo){
            NSDictionary *cover=cardDesign(photo);
            paper.imageLayer=artwork(paper,paper.bounds,photo,cover[@"file"],0,displayWidth);
            if(!paper.imageLayer.image&&cover)paper.imageLayer.image=[UIImage imageNamed:cover[@"thumb"]];
        }else{
            double side=hi(w,h);
            // Keep the engraved device in view in both orientations.
            paper.imageLayer=artwork(paper,box((w-side)*.93,(h-side)*.5,side,side),nil,design[@"file"],0,displayWidth);
        }
        BOOL light=!photo&&N(design[@"light"]);
        UIColor *ink=light?WHITE:semantic(RZScrim);
        UIView *coat=block(paper,paper.bounds,CLEAR,0);
        double opacity=photo?.7:light?.32:.25;
        CAGradientLayer *film=gradient(coat,alpha(ink,opacity),alpha(ink,opacity),0);
        if(photo){
            // Keep the centre clear. Protect both the full-width heading
            // visible in the stack and the bottom value against pale art.
            film.locations=@[@0,@.19,@.41,@.52,@.78,@1];
            film.colors=@[(__bridge id)alpha(ink,.72).CGColor,(__bridge id)alpha(ink,.56).CGColor,
                (__bridge id)alpha(ink,.06).CGColor,(__bridge id)alpha(ink,.065).CGColor,
                (__bridge id)alpha(ink,.61).CGColor,(__bridge id)alpha(ink,.76).CGColor];
        }else film.colors=@[(__bridge id)alpha(ink,opacity).CGColor,(__bridge id)CLEAR.CGColor,(__bridge id)alpha(ink,opacity).CGColor];
        film.startPoint=(CGPoint){.5,0};film.endPoint=(CGPoint){.5,1};
    }else{
        long k=N(spec[@"type"]),paint=N(spec[@"paint"]);
        BOOL automatic=!N(spec[@"manual"])&&N(RZLibrary[@"tints"][cardIssuer(spec,name)]);
        gradient(paper,alpha(WHITE,.10),alpha(semantic(RZScrim),.34),r);
        UIImageView *texture=picture(paper,paper.bounds,[UIImage imageNamed:F(@"card-%ld",automatic?(k==2?7L:6L):paint)],0);
        texture.contentMode=2;
    }
    paper.layer.borderColor=alpha(WHITE,.22).CGColor;paper.layer.borderWidth=.6;
    return paper;
}
#import "CardDIY.h"
static void editFunds(UIViewController *,NSString *,Choice);
static void chooseCardCurrency(UIViewController *,NSString *,Choice);
static void chooseBank(UIViewController *,NSString *,Choice);
@interface RZAccount:LedgerScreen{
 @public NSString *original;long initialKind;
 Choice callback;
 UIView *previewCard;
 void (^prepareArrival)(UIView *,UIView *);
 UITextField *nameField,*amountField;
 NSString *issuer,*currency;
 id draftCover;
 BOOL coverEdited;
 long kind,paint;
 BOOL manual,typed,saving,moreTypes,fundsEdited,requesting;
 NSMutableDictionary *bill;
 NSNumber *creditLimit;
 BOOL autoBilling;
 __weak UISwitch *reminderSwitch;
}
@end
@implementation RZAccount
- (void)viewDidLoad{
 [super viewDidLoad];self.title=original?@"编辑账户":@"新建账户";
 self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"保存" style:2 target:self action:@selector(save)];
 NSDictionary *spec=original?accountInfo(original):nil;
 bill=[dictOrEmpty(spec[@"statement"]) mutableCopy];
 creditLimit=spec[@"creditLimit"];
 autoBilling=automaticRule(bill)||!original;
 kind=original?accountKind(original):(initialKind?:1);paint=original?N(spec[@"paint"]):kind;manual=N(spec[@"manual"])!=0;
 if(paint<0||paint>5)paint=1;
 issuer=text(spec[@"issuer"]);
 currency=cardCurrency(original);
 draftCover=cardCover(spec);
 nameField=[UITextField new];nameField.text=original?accountDisplay(original):@"";nameField.placeholder=@"账户名称";
 nameField.returnKeyType=9;typed=original!=nil;
 [nameField addTarget:self action:@selector(named) forControlEvents:1<<17];
 [nameField addTarget:self action:@selector(done) forControlEvents:1<<19];
 amountField=[UITextField new];amountField.placeholder=@"未填写";amountField.textAlignment=2;amountField.keyboardType=8;amountField.font=rzFont(RZTypeAmount,RZBold);
 [amountField addTarget:self action:@selector(amountEdited) forControlEvents:1<<17];
 [amountField addTarget:self action:@selector(beginAmount) forControlEvents:1<<16];
 [amountField addTarget:self action:@selector(endAmount) forControlEvents:1<<18];
 [self loadAmount];
}
- (BOOL)concealFunds{
    return Hidden&&original&&knownAccount(original)&&creditType(kind)==creditType(accountKind(original));
}
- (void)loadAmount{
    fundsEdited=NO;amountField.text=@"";
    if(![self concealFunds]&&original&&knownAccount(original)&&creditType(kind)==creditType(accountKind(original))){
        long n=currentFunds(original)+savedAt(original);
        amountField.text=decimal(creditType(kind)&&n>0?0:n);
    }
    amountField.placeholder=creditType(kind)?@"待填写":savingsType(kind)?@"0.00":@"未填写";
}
- (void)amountEdited{fundsEdited=YES;[HapticsManager amountKey:amountField];}
- (NSString *)amountInput{
    NSString *s=text(amountField.text);
    if(creditType(kind)&&([s hasPrefix:@"-"]||[s hasPrefix:@"−"]))s=[s substringFromIndex:1];
    return s;
}
- (void)beginAmount{if(creditType(kind))amountField.text=[self amountInput];}
- (void)endAmount{
    if(!creditType(kind))return;
    long n=parseAmount([self amountInput]);
    if(n>=0)amountField.text=decimal(-n);
}
- (void)named{typed=!!nameField.text.length;}
- (void)done{[self.view endEditing:YES];}
- (void)pickCurrency{
    [self done];
    if(self.presentedViewController)return;
    chooseCardCurrency(self,currency,^(NSString *code){
        if(EQ(code,self->currency))return;
        self->currency=code;
        [self reload];feedback();
    });
}
- (NSDictionary *)spec{
 NSMutableDictionary *spec=[dictOrEmpty(original?accountInfo(original):nil) mutableCopy];
 spec[@"displayCurrency"]=currency;
 if(coverEdited)applyCardCover(spec,draftCover);
 [spec addEntriesFromDictionary:@{@"label":text(nameField.text),@"issuer":issuer?:@"",@"type":@(kind),@"paint":@(paint),@"manual":@(manual)}];
 if(creditType(kind)){
    if(creditLimit)spec[@"creditLimit"]=creditLimit;else [spec removeObjectForKey:@"creditLimit"];
    NSMutableDictionary *statement=[bill mutableCopy];
    BOOL enabled=autoBilling&&N(statement[@"day"])&&N(statement[@"dueDay"]);
    if(enabled){
        statement[@"automatic"]=@YES;
        NSDictionary *saved=dictOrEmpty(spec[@"statement"]);
        // A settled manual bill starts a fresh cycle. A card merely waiting
        // for dates retains its conversion day and original exclusions.
        if((statement[@"amount"]||saved[@"amount"])&&(!automaticRule(saved)||!statement[@"automaticSince"])){
            NSString *start=today();
            if(!EQ(start,statement[@"automaticSince"]))[statement removeObjectForKey:@"priorDayRows"];
            statement[@"automaticSince"]=start;
        }
    }else [statement removeObjectForKey:@"automatic"];
    if(statement.count)spec[@"statement"]=[statement copy];else [spec removeObjectForKey:@"statement"];
 }
 return spec;
}
- (void)changeArtwork{
    [self done];if(self.presentedViewController)return;
    RZCardDIY *picker=[RZCardDIY new];
    picker->spec=[self spec];picker->selection=draftCover;
    picker->name=text(nameField.text).length?nameField.text:issuer.length?issuer:kindTitle(kind);
    picker->account=original?:picker->name;
    picker->count=original?passCount(original):@"0 笔";
    if(fundsEdited&&[self amountInput].length&&parseAmount([self amountInput])>=0){
        long n=parseAmount([self amountInput]);
        picker->value=cardDigits(creditType(kind)?-n:n-savedAt(original));picker->known=YES;
    }else if(original&&creditType(kind)==creditType(accountKind(original))&&knownAccount(original)){
        picker->value=cardBalance(original);picker->known=YES;
    }else picker->value=creditType(kind)?@"待填写":@"未填写";
    __weak RZAccount *weak=self;
    picker->apply=^(id cover){
        RZAccount *page=weak;if(!page)return;
        page->draftCover=cover;page->coverEdited=YES;
        [page reload];feedback();
    };
    showSheet(self,picker);
}
- (void)restoreArtwork{
    [self done];draftCover=nil;coverEdited=YES;[self reload];feedback();
}
// Keep the manual amount, ID, date and reminder in the draft. Only the
// committed mode chooses which statement drives payments and reminders.
- (BOOL)hasOpenCycle{
    if(!original||!automaticRule(dictOrEmpty(accountInfo(original)[@"statement"])))return NO;
    NSDictionary *active=creditStatement(original);
    return N(active[@"remaining"])>0||N(active[@"unbilled"])>0;
}
- (void)changeMode:(UISegmentedControl *)sender{
    BOOL next=sender.selectedSegmentIndex==0;
    sender.selectedSegmentIndex=autoBilling?0:1;
    if(requesting||self.presentedViewController||next==autoBilling)return;
    [self done];
    if(!next&&[self hasOpenCycle]){
        notice(self,@"还有未结账款",@"请先核对本期应还和未出账金额，结清后再切换为手动。");return;
    }
    NSDictionary *saved=original?dictOrEmpty(accountInfo(original)[@"statement"]):nil;
    BOOL unresolved=saved[@"amount"]&&!automaticRule(saved)&&outstandingCredit(original,saved)>0;
    if(next&&(unresolved||(bill[@"amount"]&&outstandingCredit(original,bill)>0))){
        notice(self,@"手动账期尚未结清",@"请先登记实际还款，或按发卡方账单核对本期剩余应还并保存。");return;
    }
    void (^apply)(void)=^{
        self->autoBilling=next;
        if(!next)[self->bill removeObjectForKey:@"automatic"];
        [self reload];feedback();
    };
    if(!original){apply();return;}
    NSString *message=@"已有流水和还款记录会保留。请按发卡方账单核对本期应还、还款日期和提醒。";
    if(next){
        if(!creditType(accountKind(original)))message=@"改为信用账户后开始归期，之前的普通账户流水不计入信用账单。";
        else if(bill[@"amount"]||saved[@"amount"])message=@"保留旧账期和还款记录，从今天起按账单日归期。初始余额和校准不分摊。";
        else if(text(bill[@"automaticSince"]).length)message=F(@"从 %@ 转为信用账户后开始归期。之前的普通账户流水不计入信用账单。",bill[@"automaticSince"]);
        else message=@"按账单日整理已有流水。初始余额和余额校准不分摊，实际应还请与发卡方核对。";
    }
    UIAlertController *ask=[UIAlertController alertControllerWithTitle:next?@"改为自动账期？":@"改为手动账期？" message:message preferredStyle:1];
    [ask addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [ask addAction:[UIAlertAction actionWithTitle:@"切换" style:0 handler:^(UIAlertAction *action){apply();}]];
    [self presentViewController:ask animated:easeOn() completion:nil];
}
- (void)hiddenValue{notice(self,@"金额已隐藏",@"请先在钱包显示金额，再编辑已有数值。");}
- (void)changeBill:(UIButton *)button{
    [self done];
    if(requesting||self.presentedViewController)return;
    if(button.tag==3){
        if(Hidden&&creditLimit){[self hiddenValue];return;}
        inputText(self,@"总额度（留空取消设置）",creditLimit?decimal(N(creditLimit)):@"",YES,^(NSString *value){
            NSInteger amount=parseAmount(value);
            if(value.length&&amount<=0){notice(self,@"请填写大于零的额度",@"最多保留两位小数。");return;}
            self->creditLimit=value.length?@(amount):nil;
            [self reload];feedback();
        });
        return;
    }
    if(button.tag==1&&!autoBilling){
        NSString *day=text(bill[@"due"]);
        if(!day.length)day=upcomingDueDate(today(),N(bill[@"dueDay"])?:N(piece(today(),8,2)));
        entryPicker(self,F(@"%@ 09:00:00",day),NO,^(NSString *s){
            self->bill[@"due"]=prefix(s,10);self->bill[@"dueDay"]=@(N(piece(s,8,2)));
            [self reload];
        });
        return;
    }
    if(button.tag==2){
        if(Hidden&&bill[@"amount"]){[self hiddenValue];return;}
        NSString *old=bill[@"amount"]?decimal(outstandingCredit(original,bill)):@"";
        inputText(self,@"本期剩余应还（填正数）",old,YES,^(NSString *value){
            NSInteger amount=parseAmount(value);
            if(value.length&&amount<0){notice(self,@"请检查应还金额",nil);return;}
            if(value.length){
                self->bill[@"amount"]=@(amount);self->bill[@"since"]=today();
                self->bill[@"id"]=[[NSUUID UUID] UUIDString];
                if([text(self->bill[@"due"]) compare:today()]<0&&N(self->bill[@"dueDay"]))
                    self->bill[@"due"]=upcomingDueDate(today(),N(self->bill[@"dueDay"]));
            }else{
                for(NSString *k in @[@"amount",@"since",@"id",@"notify"])[self->bill removeObjectForKey:k];
            }
            [self reload];
        });
        return;
    }
    NSString *field=button.tag?@"dueDay":@"day";
    if(!button.tag&&[self hasOpenCycle]){
        notice(self,@"暂时不能更改账单日",@"本期或未出账部分还有待还，请先核对结清。");return;
    }
    inputText(self,button.tag?@"每月还款日（1 至 31）":@"每月账单日（1 至 31）",
              bill[field]?[bill[field] description]:@"",YES,^(NSString *value){
        NSInteger day=N(value);
        if(value.length&&(day<1||day>31||value.length>2||parseAmount(value)!=day*100||[value containsString:@"."])){
            notice(self,@"请填写 1 至 31 的整数",nil);return;
        }
        if(value.length)self->bill[field]=@(day);else [self->bill removeObjectForKey:field];
        [self reload];feedback();
    });
}
- (void)reminder:(UISwitch *)sw{
    if(!sw.on||Demo){bill[@"notify"]=@(sw.on);return;}
    if(autoBilling?(!N(bill[@"day"])||!N(bill[@"dueDay"])):(!text(bill[@"due"]).length||!bill[@"amount"])){
        sw.on=NO;notice(self,autoBilling?@"请先设置账单日和还款日":@"请先填写还款日和本期应还",nil);return;
    }
    requesting=YES;sw.userInteractionEnabled=NO;
    [[UNUserNotificationCenter currentNotificationCenter] requestAuthorizationWithOptions:6 completionHandler:^(BOOL granted,NSError *error){
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            self->requesting=NO;self->bill[@"notify"]=@(granted);
            UISwitch *live=self->reminderSwitch?:sw;
            live.on=granted;live.userInteractionEnabled=YES;
            if(!granted&&self.view.window)notice(self,@"未开启通知",@"可在系统设置中允许日账通知。钱包仍会显示到期提示。");
        }];
    }];
}
- (double)creditOptions:(double)y width:(double)w{
    double row=RZFormRow,left=RZSpaceL,count=autoBilling?5:6;
    UIView *group=block(scroll,box(RZInset,y,w,row*count),PAPER,RZRadiusCard);
    valueRow(group,box(0,0,w,row),@"总额度",creditLimit?money(N(creditLimit)):@"未设置",left,self,@selector(changeBill:),3);
    label(group,box(left,row,80,row),@"账期方式",RZTypeBody,RZMedium,INK,0);
    UISegmentedControl *mode=segments(@[@"自动",@"手动"],@"账期方式");
    mode.frame=box(104,row+(row-36)*.5,w-104-left,36);mode.selectedSegmentIndex=autoBilling?0:1;
    [mode addTarget:self action:@selector(changeMode:) forControlEvents:changedEvent];[group addSubview:mode];
    NSString *day=N(bill[@"day"])?F(@"每月 %ld 日",N(bill[@"day"])):@"未设置";
    NSString *due=autoBilling?(N(bill[@"dueDay"])?F(@"每月 %ld 日",N(bill[@"dueDay"])):@"未设置"):
        text(bill[@"due"]).length?bill[@"due"]:@"未设置";
    valueRow(group,box(0,row*2,w,row),@"账单日",day,left,self,@selector(changeBill:),0);
    valueRow(group,box(0,row*3,w,row),autoBilling?@"还款日":@"本期还款日",due,left,self,@selector(changeBill:),1);
    if(!autoBilling){
        NSString *amount=bill[@"amount"]?money(outstandingCredit(original,bill)):@"待填写";
        valueRow(group,box(0,row*4,w,row),@"本期应还",amount,left,self,@selector(changeBill:),2);
    }
    for(NSInteger i=1;i<count;i++)separator(group,left,i*row);
    double last=(count-1)*row;
    label(group,box(left,last,w-100,row),@"到期提醒",RZTypeBody,RZMedium,INK,0);
    UISwitch *sw=[UISwitch new];sw.frame=box(w-left-51,last+(row-31)*.5,51,31);sw.onTintColor=ORANGE;
    sw.accessibilityLabel=@"到期提醒";sw.on=N(bill[@"notify"])!=0;sw.userInteractionEnabled=!requesting;
    reminderSwitch=sw;
    [sw addTarget:self action:@selector(reminder:) forControlEvents:changedEvent];[group addSubview:sw];
    NSString *guide=autoBilling?@"账单日当天计入本期，还款日取出账后的首次约定日期。短月按月末计算。初始余额和校准不计入账期。":
        @"按发卡方账单填写本期剩余应还和还款日期，后续还款会自动抵扣。每期需重新核对。";
    if(autoBilling&&original){
        NSDictionary *raw=dictOrEmpty(accountInfo(original)[@"statement"]);
        NSString *start=text(bill[@"automaticSince"]);
        if(!creditType(accountKind(original)))guide=F(@"仅计算改为信用账户后的流水。%@",guide);
        else if((bill[@"amount"]||raw[@"amount"])&&!automaticRule(raw))guide=F(@"从今天起归期。%@",guide);
        else if(start.length)guide=F(@"从 %@ 起归期。%@",start,guide);
    }
    if(original&&Book[@"balances"][original]&&!knownAccount(original))guide=F(@"旧版可用额度已保留，请另填总待还和总额度。%@",guide);
    if(sw.on)guide=F(@"%@ 到期前 3 天和当天提醒。",guide);
    double tipW=w-RZSpaceS;
    UILabel *tip=label(scroll,box(RZInset+RZSpaceXS,y+H(group)+RZSpaceS,tipW,1),guide,RZTypeCaption,RZRegular,MUTED,0);
    tip.numberOfLines=0;
    double h=[tip sizeThatFits:(CGSize){tipW,500}].height+RZSpaceXS;
    tip.frame=box(RZInset+RZSpaceXS,y+H(group)+RZSpaceS,tipW,h);
    return y+H(group)+h+RZSpaceXL;
}
- (void)draw{
 double w=width-2*RZInset,y=top+RZSpaceM;
 UIView *card=block(scroll,box(RZInset,y,w,99),PAPER,RZRadiusCard);
 NSDictionary *draft=[self spec];
 id cover=draftCover;
 NSString *account=original?:nameField.text;
 UIView *face=passArtwork(card,box(12,12,w*.345,75),draft,account,cover,w*.345);previewCard=face;
 NSString *badge=cardIssuer(draft,account);
 tile(face,8,7,22,badge.length?badge:@"银行卡");
 if(kind==1||kind==2)picture(face,box(10,37,18,14),[UIImage imageNamed:@"chip"],0);
 label(face,box(W(face)-49,6,42,22),currency,12,.46,passInk(draft,account,cover),2);
 tap(card,face.frame,@"预览与选择卡面",self,@selector(changeArtwork),0);
 double x=W(face)+24;
 nameField.frame=box(x,7,w-x-12,38);[card addSubview:nameField];separator(card,x,48);
 BOOL custom=cover!=nil||photoKey(draft).length;
 if(custom){
    button(card,box(x,51,w-x-12,42),@"恢复默认图案",ORANGE,15,self,@selector(restoreArtwork),0);
 }else{
    label(card,box(x,53,w-x-76,38),@"自动配色",14,.1,MUTED,0);
    UISwitch *sw=[UISwitch new];sw.on=!manual;sw.onTintColor=ORANGE;sw.frame=box(w-65,56,51,31);
    [sw addTarget:self action:@selector(adapt:) forControlEvents:changedEvent];[card addSubview:sw];
 }
 y+=110;
 if(manual&&!custom){for(long i=0;i<6;i++){
  UIButton *dot=button(scroll,box(RZInset+w*(i+.5)/6-17,y,34,34),i==paint?@"✓":@"",WHITE,17,self,@selector(color:),i);
  dot.backgroundColor=rgb(N(RZLibrary[@"paint"][i]));roundView(dot,17);
 }y+=45;}
 card=block(scroll,box(RZInset,y,w,165),PAPER,RZRadiusCard);
 NSString *artwork=cardDesign(draftCover)[@"group"]?:(custom?@"我的照片":@"内置卡面与相册");
 valueRow(card,box(0,0,w,53),@"卡面 DIY",artwork,RZSpaceL,self,@selector(changeArtwork),0);
 separator(card,RZSpaceL,53);
 UIButton *unit=tap(card,box(0,53,w,53),F(@"卡片币种，%@，%@",currencyName(currency),currency),self,@selector(pickCurrency),0);
 label(unit,box(15,0,86,53),@"卡片币种",16,.25,INK,0);
 label(unit,box(103,0,w-194,53),currencyName(currency),15,.1,MUTED,2);
 label(unit,box(w-90,0,54,53),currency,16,.45,ORANGE,2);
 disclosure(unit,box(w-30,0,18,53));separator(card,15,106);
 label(card,box(15,107,86,58),savedAt(original)>0?@"实际余额":fundName(kind),16,.25,INK,0);
 amountField.frame=box(103,107,w-119,58);
 if([self concealFunds])
    button(card,amountField.frame,@"金额已隐藏",MUTED,RZTypeValue,self,@selector(hiddenValue),0);
 else [card addSubview:amountField];
 y+=177;
 if(!EQ(currency,@"CNY")){
    label(scroll,box(23,y-8,w-10,25),@"只更改卡片单位，金额和汇总不换算。",13,.06,MUTED,0);y+=26;
 }
 if(creditType(kind))y=[self creditOptions:y width:w];
 if(savingsType(kind)||savedAt(original)>0){
    NSString *guide=savingsType(kind)?@"用于实际银行存款。设置存钱目标请在钱包点「存钱」。":F(@"实际余额含已存 %@，可支配 %@",money(savedAt(original)),fundText(original));
    label(scroll,box(23,y-7,w-10,26),guide,13,.06,MUTED,0);y+=27;
 }
 label(scroll,box(RZInset,y,w,32),@"账户类型",16,.42,INK,0);y+=37;
 NSArray *types=typeNames();
 BOOL expanded=moreTypes||kind>=5;
 long shown=expanded?types.count:lo(5,types.count);
 double cw=(w-14)/3;
 for(long i=0;i<shown;i++){
   UIButton *b=button(scroll,box(RZInset+i%3*(cw+7),y+i/3*49,cw,42),kindTitle(i),i==kind?ORANGE:INK,14,self,@selector(type:),i);
   selectionStyle(b,i==kind,PAPER,RZRadiusControl);
 }
 if(types.count>5&&kind<5){
   chevronButton(scroll,box(RZInset+shown%3*(cw+7),y+shown/3*49-1,cw,44),expanded?@"收起":@"更多类型",
       expanded?@"chevron.up":@"chevron.down",ORANGE,14,self,@selector(toggleTypes),0);
   shown++;
 }
 y+=((shown+2)/3)*49+5;
 BOOL banking=bankAccountKind(kind);
 NSString *selected=banking?(matchedBank(issuer)?:issuer):issuer;
 NSArray *type=typeNames()[kind];
 NSArray *bank=banking?quickBanks(selected):type.count>3?type[3]:nil;
 if(bank.count){
  label(scroll,box(RZInset,y,w-136,36),banking?@"所属银行":@"平台",16,.42,INK,0);
  if(banking){
      chevronButton(scroll,box(width-RZInset-122,y-4,122,44),@"全部银行",@"chevron.right",ORANGE,15,self,@selector(allBanks),0);
  }
  y+=42;
  double gw=(w-18)/4;
  for(long i=0;i<bank.count;i++){
    NSString *s=bank[i];UIButton *b=tap(scroll,box(RZInset+i%4*(gw+6),y+i/4*70,gw,64),s,self,@selector(pick:),i);
    selectionStyle(b,EQ(selected,s),PAPER,RZRadiusControl);
    tile(b,(gw-27)/2,6,27,s);label(b,box(2,37,gw-4,22),s,12.5,.18,EQ(s,selected)?ORANGE:INK,1);
  }
  y+=((bank.count+3)/4)*70;
 }
 [self finish:y+10];
}
- (void)adapt:(UISwitch *)s{manual=!s.on;[self reload];}
- (void)toggleTypes{[self done];moreTypes=!moreTypes;[self reload];appear(scroll,moreTypes?RZSpaceXS:-RZSpaceXS);feedback();}
- (void)color:(UIButton *)b{paint=b.tag;[self reload];}
- (void)type:(UIButton *)b{
 [self done];if(kind==b.tag)return;BOOL changed=creditType(kind)!=creditType(b.tag);
 kind=b.tag;issuer=@"";if(changed)[self loadAmount];if(!manual)paint=N(typeNames()[kind][2]);
 if(!typed)nameField.text=kindTitle(kind);feedback();[self reload];
}
- (void)selectIssuer:(NSString *)name{
 issuer=name;
 if(!typed)nameField.text=issuer.length?(bankAccountKind(kind)?bankAccountTitle(issuer,kind):issuer):kindTitle(kind);
 feedback();[self reload];
}
- (void)allBanks{
    [self done];if(self.presentedViewController||!bankAccountKind(kind))return;
    chooseBank(self,matchedBank(issuer)?:issuer,^(NSString *name){[self selectIssuer:name];});
}
- (void)pick:(UIButton *)b{
    [self done];
    NSString *current=bankAccountKind(kind)?(matchedBank(issuer)?:issuer):issuer;
    [self selectIssuer:EQ(current,b.accessibilityLabel)?@"":b.accessibilityLabel];
}
- (void)save{
 if(saving||requesting)return;
 NSString *name=[text(nameField.text) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
 if(!name.length){notice(self,@"请输入账户名称",nil);return;}
 if(accountTitleUsed(name,original)){
    notice(self,@"已有同名账户",@"请换一个账户名称。");return;
 }
 NSString *input=[self amountInput];
 if(fundsEdited&&amountField.text.length&&parseAmount(input)<0){notice(self,@"请检查金额",@"最多保留两位小数");return;}
 if((savedAt(original)>0&&(creditType(kind)||savingsType(kind)))||(savedIn(original)>0&&!savingsType(kind))){
    notice(self,@"请先取回关联的留存",@"切换账户类型前，请先在钱包中释放留存金额。");return;
 }
 if(fundsEdited&&input.length&&(parseAmount(input)<savedAt(original)||parseAmount(input)<savedIn(original))){
    notice(self,@"金额低于已留存部分",@"请先在钱包中取回相应的存款。");return;
 }
 if([self hasOpenCycle]&&(!creditType(kind)||!autoBilling||N(bill[@"day"])!=N(accountInfo(original)[@"statement"][@"day"]))){
    notice(self,@"账期尚未结清",@"请先核对本期和未出账的待还金额。");return;
 }
 if(creditType(kind)){
    BOOL day=N(bill[@"day"])>0,dueDay=N(bill[@"dueDay"])>0,notify=N(bill[@"notify"])!=0;
    BOOL established=original&&automaticRule(dictOrEmpty(accountInfo(original)[@"statement"]));
    if(autoBilling&&(day!=dueDay||(!day&&(notify||bill[@"amount"]||bill[@"due"]||established)))){
        notice(self,@"请同时设置账单日和还款日",@"可补齐日期，或切换到手动模式。");return;
    }
    if(!autoBilling&&notify&&(!text(bill[@"due"]).length||!bill[@"amount"])){
        notice(self,@"请先填写还款日和本期应还",nil);return;
    }
 }
 nameField.text=name;
 NSString *uid=original?:freshAccountKey(name);
 NSMutableDictionary *config=[[self spec] mutableCopy];
 NSString *key=nil;
 if([draftCover isKindOfClass:[NSData class]]){
     key=writeCardImage(draftCover);
     if(!key){notice(self,@"卡面未能保存",ReadError?:@"请检查本机存储空间。");return;}
     config[@"cardArtwork"]=key;
 }
 if(!configureAccount(uid,config,fundsEdited?input:@"")){
    if(key)discardNewPhoto(key);
    notice(self,@"未保存",ReadError?:@"请核对余额和账户状态。");return;
 }
 saving=YES;Choice fn=callback;
 BOOL arrival=!original&&prepareArrival&&easeOn()&&previewCard.window;
 if(arrival)prepareArrival(previewCard,self.navigationController.view);else impact();
 [self dismissViewControllerAnimated:!arrival&&easeOn() completion:^{
    if(fn)fn(uid);refreshPage();
    if(self->original)showResult(@"账户已保存");
 }];
}
@end
static void newAccountOfKind(UIViewController *vc,long kind,Choice cb){
 RZAccount *a=[RZAccount new];a->initialKind=kind;a->callback=[cb copy];showSheet(vc,a);
}
static void editFunds(UIViewController *vc,NSString *original,Choice cb){
 RZAccount *a=[RZAccount new];a->original=original;a->callback=[cb copy];showSheet(vc,a);
}
typedef void (^RZReleaseChoice)(NSArray *);
static void chooseRelease(UIViewController *vc,NSDictionary *err,BOOL mask,RZReleaseChoice confirm){
    NSArray *sources=err[@"sources"];NSInteger deficit=N(err[@"deficit"]);
    UIAlertController *list=[UIAlertController alertControllerWithTitle:@"选择取回来源"
        message:@"选一个金额足够的来源，或按顺序取回差额。确认后将同时记账。" preferredStyle:0];
    for(NSDictionary *source in sources){
        NSString *title=F(@"%@ · %@  %@",source[@"goal"]?@"目标":@"存款",source[@"name"],moneyWithPrivacy(N(source[@"amount"]),mask));
        UIAlertAction *choice=[UIAlertAction actionWithTitle:title style:0 handler:^(UIAlertAction *action){confirm(@[source]);}];
        choice.enabled=N(source[@"amount"])>=deficit;
        [list addAction:choice];
    }
    NSString *automatic=mask?@"按列表顺序自动扣满差额":F(@"按列表顺序自动扣满 %@",moneyWithPrivacy(deficit,mask));
    [list addAction:[UIAlertAction actionWithTitle:automatic style:0 handler:^(UIAlertAction *action){confirm(sources);}]];
    [list addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [vc presentViewController:list animated:easeOn() completion:nil];
}
static void warnBalance(UIViewController *vc,NSDictionary *err,NSString *context,BOOL mask,Choice swap,RZReleaseChoice confirm){
 NSString *a=err[@"name"];BOOL known=err[@"actual"]!=nil,reserved=err[@"deficit"]!=nil;
 NSString *title=reserved?@"可支配余额不足":known?@"实际余额不足":@"余额未填写";
 NSString *caption=shortfallMessage(err,mask);
 NSArray *sources=err[@"sources"];
 NSInteger available=0;for(NSDictionary *s in sources)available+=N(s[@"amount"]);
 BOOL canRelease=reserved&&confirm&&available>=N(err[@"deficit"]);
 if(reserved&&!canRelease)caption=F(@"%@\n请先在钱包核对并取回相关留存。",caption);
 UIAlertController *alert=[UIAlertController alertControllerWithTitle:title message:F(@"%@\n%@",context?:accountDisplay(a),caption) preferredStyle:1];
 if(canRelease){
     UIAlertAction *release=[UIAlertAction actionWithTitle:releaseTitle(err,mask) style:0 handler:^(UIAlertAction *x){
         if(sources.count==1)confirm(sources);else chooseRelease(vc,err,mask,confirm);
     }];
     [alert addAction:release];alert.preferredAction=release;
 }
 if(swap)[alert addAction:[UIAlertAction actionWithTitle:@"更换账户" style:0 handler:^(UIAlertAction *x){swap(a);}]];
 if(!reserved)[alert addAction:[UIAlertAction actionWithTitle:known?@"修改余额":@"填写余额" style:0 handler:^(UIAlertAction *x){editFunds(vc,a,nil);}]];
 [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];[vc presentViewController:alert animated:easeOn() completion:nil];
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
#import "TrendChoices.h"
static void wrapTrendCaption(UILabel *caption){
    caption.numberOfLines=0;
    caption.lineBreakMode=1; // NSLineBreakByCharWrapping, including unbroken names
    caption.adjustsFontSizeToFitWidth=NO;
}
@interface RZChooser:LedgerScreen <UITableViewDataSource,UITableViewDelegate,UISearchBarDelegate,UIGestureRecognizerDelegate>{
 @public NSArray *names; NSString *chosen; Choice chooseBlock; BOOL account,currencyList,bankList;
 UITableView *table;UISearchBar *search;NSArray *filtered;
 NSString *categoryKind,*parent;
 CategorySync updated;
 RZTrendChoices *trendChoices;
 @private NSString *removed,*createKey;
 BOOL tileMode,choosing;
 NSMutableDictionary *bandHeights;
 UILabel *captionProbe;
 NSLayoutConstraint *keyboardLimit;
 RZDetailGrid subGrid;
 UIView *placeholder;
 UIButton *undoButton;
 RZChoiceCell *openRow;
 double startTravel;
 BOOL startedOpen,armed;
}
- (void)closeActions;
- (void)offerUndo:(NSString *)key;
- (BOOL)manageTile:(NSString *)key removing:(BOOL)remove;
- (BOOL)manage:(RZChoiceCell *)row deleting:(BOOL)deleting;
@end
@implementation RZChooser
- (void)viewDidLoad{
 [super viewDidLoad];filtered=names;search=[UISearchBar new];search.delegate=self;search.placeholder=account?@"搜索账户":@"搜索分类或品牌";search.searchBarStyle=2;[self.view addSubview:search];
 table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];boundScroll(table);table.rowHeight=RZFormRow;table.dataSource=self;table.keyboardDismissMode=1;table.separatorStyle=0;surfaceStyle(table,RZRadiusCard);table.clipsToBounds=YES;[self.view addSubview:table];scroll.hidden=YES;
 keyboardLimit=anchorSearchTable(table,self.view,RZSpaceL,60,15);
 if(currencyList)search.placeholder=@"搜索币种名称或代码";
 if(bankList){
    search.placeholder=@"银行名称、简称或拼音";
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"自定义" style:0 target:self action:@selector(customBank)];
 }
 if((account||categoryKind)&&[names.lastObject hasPrefix:@"＋ "]){
    createKey=names.lastObject;
    names=[names subarrayWithRange:(NSRange){0,names.count-1}];filtered=names;
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:account?@"新建账户":parent.length?@"添加细项":@"添加分类" style:0 target:self action:@selector(createOption)];
 }
 if(returnHandler)[table.panGestureRecognizer requireGestureRecognizerToFail:returnHandler->pan];
 tileMode=trendChoices||parent.length>0||EQ(categoryKind,@"支出")||(!account&&names==RZLibrary[@"gameLibrary"]);
 if(tileMode){
    table.tag=RZHorizontalSurface;
    if(trendChoices){
        search.placeholder=[trendChoices isSecondary]?@"搜索二级分类或品牌":@"搜索一级分类";
        table.delegate=self;
        bandHeights=[NSMutableDictionary new];
        captionProbe=[UILabel new];wrapTrendCaption(captionProbe);
    }else search.placeholder=parent.length?@"搜索细项或品牌 · 长按管理":categoryKind?@"搜索分类 · 长按管理":@"搜索游戏";
    table.delaysContentTouches=YES;
 }else if(categoryKind){
    table.tag=RZHorizontalSurface;
    search.placeholder=@"搜索分类 · 左滑管理";
    table.delegate=self;
    UIPanGestureRecognizer *pan=[[UIPanGestureRecognizer alloc]initWithTarget:self action:@selector(rowPan:)];
    pan.delegate=self;pan.maximumNumberOfTouches=1;
    [table addGestureRecognizer:pan];
    [table.panGestureRecognizer requireGestureRecognizerToFail:pan];
 }
}
- (void)customBank{
    if(!bankList||self.presentedViewController)return;
    [search resignFirstResponder];
    inputText(self,@"自定义银行",search.text?:@"",NO,^(NSString *raw){
        NSString *name=[raw stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if(!name.length||name.length>32){notice(self,@"请输入 1 至 32 个字的银行名称",nil);return;}
        Choice apply=self->chooseBlock;
        [self dismissViewControllerAnimated:easeOn() completion:^{apply(matchedBank(name)?:name);}];
    });
}
- (void)createOption{
    NSString *key=createKey;Choice f=chooseBlock;
    [self dismissViewControllerAnimated:easeOn() completion:^{f(key);}];
}
- (NSString *)display:(NSString *)key{
    if(trendChoices)return [trendChoices titleForKey:key];
    if(account&&[removedAccounts() containsObject:key]){
        NSString *title=accountDisplay(key);long n=0,total=0;
        for(NSString *other in removedAccounts())if(EQ(title,accountDisplay(other))){
            ++total;if(EQ(key,other))n=total;
        }
        return total>1?F(@"%@ · %ld/%ld",title,n,total):title;
    }
    if([key hasPrefix:@"＋ "])return [key substringFromIndex:2];
    if(!categoryKind)return account?accountDisplay(key):key;
    if(!key.length)return F(@"只记%@",categoryTitle(categoryKind,nil,parent));
    return categoryTitle(categoryKind,parent,key);
}
- (NSUInteger)choiceCount{return trendChoices?trendChoices.count:filtered.count;}
- (NSString *)choiceAt:(NSUInteger)i{return trendChoices?[trendChoices keyAt:i]:filtered[i];}
- (void)refreshPlaceholder{
    [placeholder removeFromSuperview];placeholder=nil;
    if([self choiceCount])return;
    BOOL searching=search.text.length>0;
    NSString *title=searching?@"没有匹配的结果":account?@"暂无可选账户":@"暂无可选项目";
    NSString *action=searching?@"清除搜索":createKey?[self display:createKey]:@"返回";
    SEL selector=searching?@selector(clearSearch):createKey?@selector(createOption):@selector(close);
    if(bankList){action=@"自定义银行";selector=@selector(customBank);}
    placeholder=emptySearch(self.view,table,title,action,self,selector);
}
- (void)clearSearch{
    search.text=@"";
    [self searchBar:search textDidChange:@""];
}
- (void)draw{
    [self closeActions];surfaceStyle(table,RZRadiusCard);search.frame=box(8,top,width-16,54);
    if(tileMode){
        subGrid=detailGrid(width-2*RZSpaceL);table.rowHeight=subGrid.row;table.estimatedRowHeight=0;
        if(trendChoices){
            [bandHeights removeAllObjects];
            captionProbe.font=rzFont(subGrid.cell-4<74?13:14,.43);
        }
    }
    [table reloadData];[self refreshPlaceholder];
}
- (void)layoutPageForWidthChange:(BOOL)newWidth{
    // A half-sheet drag changes the height every frame. Preserve visible
    // cells, their column positions and the scroll position throughout.
    if(newWidth){[UIView performWithoutAnimation:^{[self reload];}];return;}
    if(search.frame.origin.y!=top)search.frame=box(8,top,width-16,54);
}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    if(placeholder&&(H(placeholder)!=searchEmptyHeight(table)||placeholder.frame.origin.y!=table.frame.origin.y))
        [self refreshPlaceholder];
}
- (void)searchBarTextDidBeginEditing:(UISearchBar *)bar{keyboardLimit.active=YES;}
- (void)searchBarTextDidEndEditing:(UISearchBar *)bar{keyboardLimit.active=NO;}
- (void)searchBarSearchButtonClicked:(UISearchBar *)bar{[bar resignFirstResponder];}
- (NSInteger)tableView:(UITableView *)tv numberOfRowsInSection:(NSInteger)section{
    if(!tileMode)return filtered.count;
    return subGrid.cols?detailBands(subGrid,[self choiceCount]):0;
}
- (CGFloat)tableView:(UITableView *)tv heightForRowAtIndexPath:(NSIndexPath *)path{
    if(!trendChoices||!subGrid.cols)return tv.rowHeight;
    NSNumber *row=@(path.row);
    if(bandHeights[row])return [bandHeights[row] doubleValue];
    // A long name only grows its own horizontal band. Use the caption's
    // actual wrapping width, including for scripts without word separators.
    double h=subGrid.row;
    for(int c=0;c<subGrid.cols;c++){
        NSUInteger i=path.row*subGrid.cols+c;if(i>=trendChoices.count)break;
        captionProbe.text=[self display:[self choiceAt:i]];
        CGSize size=[captionProbe sizeThatFits:(CGSize){subGrid.cell-8,1000000}];
        h=hi(h,subGrid.icon+23+size.height);
    }
    bandHeights[row]=@(h);return h;
}
- (void)chooseTile:(UIButton *)button{
    if(choosing||button.tag<0||button.tag>=[self choiceCount]||self.presentedViewController)return;
    if(trendChoices)choosing=YES;
    NSString *s=[self choiceAt:button.tag];Choice f=chooseBlock;
    feedback();
    [self dismissViewControllerAnimated:easeOn() completion:^{f(s);}];
}
- (BOOL)manageTile:(NSString *)key removing:(BOOL)remove{
    if(!categoryKind||!updated||!key.length||![filtered containsObject:key]||[key hasPrefix:@"＋ "])return NO;
    if(!remove){
        renameCategory(self,categoryKind,parent,key,^{
            self->chosen=self->updated(RZCatRename,key);
            [self searchBar:self->search textDidChange:self->search.text];
        });
        return YES;
    }
    if(defaultCategoryKey(categoryKind,parent,key))return NO;
    NSString *why=nil;
    if(!changeCategory(categoryKind,parent,key,nil,RZCatDelete,&why)){notice(self,@"未能删除",why);return NO;}
    chosen=updated(RZCatDelete,key);
    [self searchBar:search textDidChange:search.text];
    [self offerUndo:key];return YES;
}
- (void)holdTile:(UILongPressGestureRecognizer *)g{
    if(g.state!=1||self.presentedViewController)return;
    NSInteger ix=g.view.tag;if(ix<0||ix>=filtered.count)return;
    NSString *key=filtered[ix];[search resignFirstResponder];feedback();
    UIAlertController *menu=[UIAlertController alertControllerWithTitle:[self display:key] message:nil preferredStyle:0];
    [menu addAction:[UIAlertAction actionWithTitle:@"改名" style:0 handler:^(UIAlertAction *a){[self manageTile:key removing:NO];}]];
    if(!defaultCategoryKey(categoryKind,parent,key))
        [menu addAction:[UIAlertAction actionWithTitle:parent.length?@"删除细项":@"删除分类" style:2 handler:^(UIAlertAction *a){[self manageTile:key removing:YES];}]];
    [menu addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [self presentViewController:menu animated:easeOn() completion:nil];
}
- (UITableViewCell *)tileBand:(UITableView *)tv path:(NSIndexPath *)p{
    UITableViewCell *cell=[tv dequeueReusableCellWithIdentifier:@"tiles"];
    if(!cell){cell=[[UITableViewCell alloc]initWithStyle:0 reuseIdentifier:@"tiles"];cell.selectionStyle=0;cell.backgroundColor=PAPER;}
    UIView *content=cell.contentView;empty(content);
    double w=subGrid.cell-4,h=[self tableView:tv heightForRowAtIndexPath:p]-6,side=subGrid.icon;
    for(int c=0;c<subGrid.cols;c++){
        long ix=p.row*subGrid.cols+c;if(ix>=[self choiceCount])break;
        NSString *key=[self choiceAt:ix],*title=[self display:key];
        BOOL checked=trendChoices?[trendChoices isSelected:key]:categoryKind&&EQ(chosen,key);
        BOOL add=!trendChoices&&[key hasPrefix:@"＋ "];
        UIButton *b=tap(content,box(8+c*subGrid.cell,3,w,h),checked?F(@"%@，已选中",title):title,self,@selector(chooseTile:),ix);
        if(checked)selectionStyle(b,YES,CLEAR,RZRadiusItem);
        CGRect mark=box((w-side)*.5,9,side,side);
        if(trendChoices&&!key.length){
            block(b,mark,selectionTint(),side*.32).userInteractionEnabled=NO;
            glyph(b,mark,key?@"tray":@"square.grid.2x2.fill",21,ORANGE);
        }else if(add){
            block(b,mark,alpha(ORANGE,.09),side*.32).userInteractionEnabled=NO;
            glyph(b,mark,@"plus",21,ORANGE);
        }else tile(b,mark.origin.x,mark.origin.y,side,key.length?key:parent);
        if(checked)selectionMark(b,box(w-19,3,17,18));
        UILabel *caption=label(b,box(2,12+side,w-4,h-side-15),title,w<74?13:14,checked?.43:.21,checked||add?ORANGE:INK,1);
        if(trendChoices){
            wrapTrendCaption(caption);
            if(h>subGrid.row-6){
                double needed=[caption sizeThatFits:(CGSize){w-4,1000000}].height;
                caption.frame=box(2,12+side,w-4,hi(subGrid.row-side-21,needed));
            }
            continue; // historical labels are selectable, never editable
        }
        caption.numberOfLines=2;caption.minimumScaleFactor=.82;
        if(!categoryKind||!updated||add||!key.length)continue;
        UILongPressGestureRecognizer *hold=[[UILongPressGestureRecognizer alloc]initWithTarget:self action:@selector(holdTile:)];
        hold.minimumPressDuration=.38;hold.allowableMovement=10;[b addGestureRecognizer:hold];
        __weak RZChooser *owner=self;
        NSMutableArray *actions=[NSMutableArray new];
        BOOL fixed=defaultCategoryKey(categoryKind,parent,key);
        for(int j=0;j<(fixed?1:2);j++){
            [actions addObject:[[UIAccessibilityCustomAction alloc]initWithName:j?@"删除":@"改名" actionHandler:^BOOL(UIAccessibilityCustomAction *a){
                return [owner manageTile:key removing:j==1];
            }]];
        }
        b.accessibilityCustomActions=actions;
    }
    return cell;
}
- (UITableViewCell *)tableView:(UITableView *)tv cellForRowAtIndexPath:(NSIndexPath *)p{
 if(tileMode){
    // Newly exposed bands must not inherit the sheet's spring. Otherwise
    // every new button interpolates from a zero frame at the left edge.
    __block UITableViewCell *band;
    [UIView performWithoutAnimation:^{band=[self tileBand:tv path:p];}];
    return band;
 }
 RZChoiceCell *cell=(RZChoiceCell *)[tv dequeueReusableCellWithIdentifier:@"choice"];
 if(!cell){cell=[[RZChoiceCell alloc]initWithStyle:0 reuseIdentifier:@"choice"];cell.selectionStyle=0;cell.backgroundColor=PAPER;}
 if(cell==openRow)openRow=nil;
 [cell dragTo:0];cell->key=nil;cell->check=nil;cell->editButton=cell->deleteButton=nil;
 cell.accessibilityCustomActions=nil;
 UIView *body=cell.contentView;empty(body);NSString *s=filtered[p.row];double w=W(tv);
 if(currencyList){
    BOOL current=EQ(chosen,s);
    UIButton *unit=tap(body,box(0,0,w,RZFormRow),F(@"%@，%@%@",s,currencyName(s),current?@"，已选中":@""),self,@selector(useCurrency:),p.row);
    label(unit,box(17,0,53,RZFormRow),s,16,.49,current?ORANGE:INK,0);
    cell->nameLabel=label(unit,box(81,0,w-123,RZFormRow),currencyName(s),16,.18,current?ORANGE:INK,0);
    if(current)cell->check=selectionMark(unit,box(w-40,10,26,32));
    if(p.row+1<filtered.count)separator(unit,81,RZFormRow-RZStroke);
    return cell;
 }
 UIView *b;
 if(categoryKind){
    b=block(body,box(0,0,w,RZFormRow),CLEAR,0);b.clipsToBounds=YES;
    cell.accessibilityLabel=[self display:s];
 }else b=tap(body,box(0,0,w,RZFormRow),s,self,@selector(use:),p.row);
 NSString *badge=account?badgeName(s):s.length?s:parent;
 if([s hasPrefix:@"＋"])glyph(b,box(14,7,32,38),@"plus",19,ORANGE);else tile(b,14,9,34,badge);
 BOOL checked=EQ(chosen,s);
 NSString *title=[self display:s];
 cell->nameLabel=label(b,box(60,7,w-97-(account?99:0),38),title,16,.22,checked||[s hasPrefix:@"＋"]?ORANGE:INK,0);
 if(checked)cell->check=selectionMark(b,box(w-32,11,24,30));
 if(account&&![s hasPrefix:@"＋"]&&!EQ(s,@"不指定账户")&&!EQ(s,@"最近使用"))amountLabel(b,box(w-148,7,110,38),paymentText(s),14,.25,MUTED,2);
 if(categoryKind&&s.length&&![s hasPrefix:@"＋"]){
    cell->key=s;cell->rowWidth=w;cell->nameLabel.minimumScaleFactor=.86;
    BOOL fixed=defaultCategoryKey(categoryKind,parent,s);
    UIColor *red=semantic(RZNegative);
    __weak RZChooser *owner=self;
    __weak RZChoiceCell *weakCell=cell;
    NSMutableArray *access=[NSMutableArray new];
    for(int i=0;i<(fixed?1:2);i++){
        UIColor *tint=i?red:ORANGE;
        NSString *name=i?@"删除":@"改名";
        UIButton *action=button(b,box(w,4,60,44),name,tint,15,self,@selector(rowButton:),i);
        action.backgroundColor=alpha(tint,isNight()?.19:.11);roundView(action,RZRadiusControl);
        if(i)cell->deleteButton=action;else cell->editButton=action;
        [access addObject:[[UIAccessibilityCustomAction alloc]initWithName:name actionHandler:^BOOL(UIAccessibilityCustomAction *a){
            return [owner manage:weakCell deleting:i==1];
        }]];
    }
    cell.accessibilityCustomActions=access;
    [cell dragTo:0];
 }
 if(p.row+1<filtered.count)block(b,box(60,RZFormRow-RZStroke,w-72,.5),hairlineColor(),0).userInteractionEnabled=NO;
 return cell;
}
- (void)searchBar:(UISearchBar *)bar textDidChange:(NSString *)q{
 [self closeActions];
 if(trendChoices){
    [trendChoices filter:q];[bandHeights removeAllObjects];
    [table reloadData];[self refreshPlaceholder];placeScroll(table,0);return;
 }
 NSMutableArray *out=[NSMutableArray new];
 if(currencyList||bankList)q=[q stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]].lowercaseString;
 for(NSString *s in names){
    if(bankList){
        if(bankMatchesQuery(s,q))[out addObject:s];
        continue;
    }
    if(currencyList){
        if(!q.length||[currencySearchText(s) containsString:q])[out addObject:s];
        continue;
    }
    if(categoryKind&&categoryRemoved(categoryKind,parent,s))continue;
    if(!q.length||[F(@"%@ %@ %@",[self display:s],s,text(RZLibrary[@"keywords"][s])).lowercaseString containsString:q.lowercaseString]||
       (account&&bankAccountKind(accountKind(s))&&bankMatchesQuery(badgeName(s),q)))
        [out addObject:s];
 }
 filtered=out;
 [table reloadData];[self refreshPlaceholder];
 if(currencyList||bankList||(tileMode&&q.length))placeScroll(table,0);
}
- (void)useCurrency:(UIButton *)sender{
    if(!currencyList||sender.tag<0||sender.tag>=filtered.count)return;
    NSString *code=filtered[sender.tag];Choice apply=chooseBlock;
    [self dismissViewControllerAnimated:easeOn() completion:^{apply(code);}];
}
- (void)tableView:(UITableView *)tv didSelectRowAtIndexPath:(NSIndexPath *)path{
    if(tileMode||!categoryKind||path.row<0||path.row>=filtered.count)return;
    if(openRow){[self closeActions];return;}
    NSString *key=filtered[path.row];Choice f=chooseBlock;
    [self dismissViewControllerAnimated:easeOn() completion:^{f(key);}];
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
    rzAnimate(fadeTime(),0,^{banner.alpha=0;},^(BOOL ok){
        [banner removeFromSuperview];
        if(banner==self->undoButton){self->undoButton=nil;self->removed=nil;}
    });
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
        if(crossed&&!armed)[HapticsManager send:RZWarning];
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
    [self refreshPlaceholder];
    [self offerUndo:key];return YES;
}
- (void)use:(UIButton *)b{
 NSString *s=b.accessibilityLabel;Choice f=chooseBlock;
 [self dismissViewControllerAnimated:easeOn() completion:^{f(s);}];
}
@end
static void chooseCurrency(UIViewController *vc,NSString *title,NSString *current,Choice apply){
    RZChooser *picker=[RZChooser new];picker.title=title;picker->currencyList=YES;
    NSMutableArray *codes=[cardCurrencies() mutableCopy];
    [codes removeObject:current];[codes insertObject:current atIndex:0];
    picker->names=codes;picker->chosen=current;picker->chooseBlock=[apply copy];
    showSheet(vc,picker);
}
static void chooseCardCurrency(UIViewController *vc,NSString *current,Choice apply){
    chooseCurrency(vc,@"卡片币种",current,apply);
}
static void chooseBank(UIViewController *vc,NSString *current,Choice apply){
    RZChooser *picker=[RZChooser new];picker.title=@"所属银行";picker->bankList=YES;
    picker->names=bankOptions(current);picker->chosen=current;picker->chooseBlock=[apply copy];
    showSheet(vc,picker);
}
static void choices(UIViewController *vc,NSString *title,NSArray *names,NSString *current,BOOL account,Choice block){
 RZChooser *picker=[RZChooser new];picker.title=title;picker->names=names;picker->chosen=current;picker->account=account;picker->chooseBlock=[block copy];showSheet(vc,picker);
}
static void categoryChoices(UIViewController *vc,NSString *kind,NSString *parent,NSArray *names,NSString *current,CategorySync updated,Choice block){
    RZChooser *picker=[RZChooser new];
    picker.title=parent.length?categoryTitle(kind,nil,parent):F(@"%@分类",kind);
    picker->categoryKind=kind;picker->parent=parent;picker->names=names;picker->chosen=current;
    picker->updated=[updated copy];picker->chooseBlock=[block copy];
    presentSheet(vc,picker,parent.length?RZHalfSheet:0);
}
