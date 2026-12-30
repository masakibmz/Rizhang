#pragma once
#import "Kit.h"
#import "CelebrationMotion.h"
typedef void (^Choice)(NSString *);
static void choose(UIViewController *vc,NSString *title,NSArray *options,Choice action){
    UIAlertController *picker=[UIAlertController alertControllerWithTitle:title message:nil preferredStyle:0];
    for(NSString *s in options)[picker addAction:[UIAlertAction actionWithTitle:s style:0 handler:^(UIAlertAction *a){action(s);}]];
    [picker addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [vc presentViewController:picker animated:easeOn() completion:nil];
}
static void inputText(UIViewController *vc,NSString *title,NSString *old,BOOL number,Choice save){
    UIAlertController *a=[UIAlertController alertControllerWithTitle:title message:nil preferredStyle:1];
    [a addTextFieldWithConfigurationHandler:^(UITextField *f){f.text=old;f.keyboardType=number?8:0;}];
    UITextField *input=a.textFields.firstObject;
    if(number)amountFieldStyle(input,RZTypeLead);
    [a addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [a addAction:[UIAlertAction actionWithTitle:@"确定" style:0 handler:^(UIAlertAction *x){save(input.text?:@"");}]];
    [vc presentViewController:a animated:easeOn() completion:nil];
}
static void dismissToRoot(void){
    refreshPage();
    [Tabs dismissViewControllerAnimated:easeOn() completion:^{[Tabs setNeedsStatusBarAppearanceUpdate];}];
}
// UIKit routes full-screen presentations to the tab controller. A list
// pushed inside a reminder sheet instead owns its own presentation chain.
static LedgerScreen *presentedLedgerList(void);
static BOOL revealRepeatedRow(LedgerScreen *list,NSDictionary *record);
static void finishEntry(LedgerScreen *list,NSString *savedID,void (^completion)(void)){
    UIViewController *host=entryPresentationHost(list);
    long epoch=BookEpoch;
    if(!list&&savedID){lastSavedRecord=savedID;returnToDay();}
    refreshPage();
    [list reload];
    dismissOverlays(host,^{
        if(epoch!=BookEpoch)return;
        [Tabs setNeedsStatusBarAppearanceUpdate];
        if(completion)completion();
    });
}
// Keep the exact pre-save ledger for a single, short-lived undo. Subsequent
// transactions or settings writes invalidate it instead of losing new work.
@interface RZSaveBanner:UIView{
 @public NSDictionary *before,*after;
    NSString *previousDay;
    BOOL removal;
    BOOL scoped;
    __weak LedgerScreen *context;
    double deadline;
}
- (void)expire;
@end
static RZSaveBanner *saveConfirmation;
static void showResult(NSString *message);
@implementation RZSaveBanner
- (void)expire{
    if(saveConfirmation!=self)return;
    saveConfirmation=nil;before=after=nil;self.userInteractionEnabled=NO;
    rzAnimate(fadeTime(),0,^{self.alpha=0;},^(BOOL ok){[self removeFromSuperview];});
}
- (void)undo{
    if(saveConfirmation!=self||!before)return;
    LedgerScreen *page=context;
    if((scoped&&!page)||CACurrentMediaTime()>deadline||after!=Book||!self.window||!resultPageVisible(page)){
        [self expire];showResult(@"未撤销，账本已变化或操作已超时");return;
    }
    if(!undoSavedEntry(before,after)){notice(page?:Tabs,@"未能撤销",ReadError?:@"原记录仍已保存。");return;}
    if(!removal){Day=previousDay;lastSavedRecord=nil;}
    [self expire];[page reload];refreshPage();if(saveFeedbackEnabled())feedback();
    if(!removal)showResult(@"已撤销");
}
@end
// Keep navigation usable during the undo window. Use the wallet's own
// section header, which scrolls and disappears with this particular wallet.
static void showWalletUndo(UIView *header,NSString *title,NSDictionary *prior,NSDictionary *saved){
    if(!header.superview||!prior||saved!=Book)return;
    [saveConfirmation expire];
    RZSaveBanner *row=[[RZSaveBanner alloc]initWithFrame:header.frame];
    row->before=prior;row->after=saved;row->removal=YES;row->deadline=CACurrentMediaTime()+5;
    saveConfirmation=row;row.backgroundColor=pageTint();
    [header.superview addSubview:row];
    double w=W(row),h=H(row);
    label(row,box(0,0,w-95,h),title,15,RZMedium,MUTED,0);
    UIButton *undo=button(row,box(w-92,0,92,h),@"撤销移出",ORANGE,15,row,@selector(undo),0);
    undo.accessibilityLabel=F(@"撤销移出%@",title);
    [row performSelector:@selector(expire) withObject:nil afterDelay:5];
}
// A single non-modal result row leaves the wallet and keypad visible.
// Only its trailing button can undo. Amounts follow the ledger privacy switch.
static void presentResult(NSString *title,NSDictionary *prior,NSDictionary *saved,NSString *day,
                          LedgerScreen *page,NSString *action,NSDictionary *row){
    if(!Tabs.view.window)return;
    if(prior&&(saved!=Book||!resultPageVisible(page)))return;
    UIView *host=page?page.view:Tabs.view;
    if(!prior){
        UIViewController *top=Tabs;
        while(top.presentedViewController)top=top.presentedViewController;
        host=top==Tabs&&selectedNavigation().viewControllers.count>1?visibleNavigationPage().view:top.view;
        if(saveConfirmation&&saveConfirmation->before&&saveConfirmation->after==Book&&saveConfirmation.superview==host)return;
    }
    [saveConfirmation expire];
    double bottom=H(host)-hi(8,host.safeAreaInsets.bottom);
    if(host==Tabs.view){
        bottom=[Tabs.tabBar convertPoint:(CGPoint){0,0} toView:host].y;
        if(bottom<H(host)*.55||bottom>=H(host))bottom=H(host)-host.safeAreaInsets.bottom-60;
    }
    BOOL details=row&&saveFeedbackEnabled();
    double w=lo(436,W(host)-2*RZInset),h=details?64:52;
    RZSaveBanner *pill=[[RZSaveBanner alloc]initWithFrame:box((W(host)-w)*.5,bottom-h-10,w,h)];
    saveConfirmation=pill;pill->before=prior;pill->after=saved;pill->previousDay=day;pill->context=page;pill->scoped=page!=nil;
    pill->removal=prior&&![arrayOrEmpty(prior[@"removedAccounts"]) isEqual:arrayOrEmpty(saved[@"removedAccounts"])];
    double lifetime=prior?5:1.85;pill->deadline=CACurrentMediaTime()+lifetime;
    pill.backgroundColor=PAPER;roundView(pill,18);
    roundedShadow(pill,18,RZOverlayShadow.blur,RZOverlayShadow.dy,isNight()?RZOverlayShadow.night:RZOverlayShadow.day);
    [host addSubview:pill];
    double right=prior?76:16;
    if(details){
        NSString *key=categoryOf(row),*amount=money(CENTS(row));
        tile(pill,13,13,38,key);
        NSString *sign=Hidden||moveRow(row)?@"":plusRow(row)?@"+":@"−";
        NSString *main=F(@"%@  %@%@",displayRowLabel(row),sign,amount);
        amountLabel(pill,box(62,7,w-62-right,26),main,16,RZSemibold,INK,0);
        NSString *result=EQ(title,@"修改已保存")?@"已修改":F(@"已记%@",row[@"type"]);
        label(pill,box(62,32,w-62-right,22),F(@"%@ · %@",result,rowAccounts(row)),13,RZRegular,MUTED,0);
    }else label(pill,box(16,0,w-16-right,h),title.length?title:@"已保存",15,RZMedium,INK,prior?0:1);
    if(prior){
        block(pill,box(w-69,(h-24)*.5,.5,24),hairlineColor(),0);
        UIButton *b=button(pill,box(w-68,0,66,h),@"撤销",ORANGE,15,pill,@selector(undo),0);
        b.accessibilityLabel=action;
    }else pill.userInteractionEnabled=NO;
    if(easeOn()){pill.alpha=0;pill.transform=transform(0,1,0,9);
        rzAnimate(MotionSpec.focus,0,^{pill.alpha=1;pill.transform=transform(0,1,0,0);},nil);}
    [pill performSelector:@selector(expire) withObject:nil afterDelay:lifetime];
}
static void showResult(NSString *message){
    if(message.length&&!Demo)presentResult(message,nil,nil,nil,nil,nil,nil);
}
static void showSaveConfirmation(NSString *title,NSDictionary *prior,NSDictionary *saved,NSString *day,LedgerScreen *page,NSString *action){
    presentResult(title,prior,saved,day,page,action,nil);
}
#import "EntryLayout.h"
#import "EntryDraft.h"
#import "ExchangeService.h"
#import "EntryPicker.h"
#import "PhotoPicker.h"
#import "OCRParser.h"
#import "Pickers.h"
#import "TransferAccounts.h"

// Shared keycaps for entry and the compact savings editor.
typedef enum { RZDigitKey,RZToolKey,RZActionKey } RZKeyStyle;
static RZPressButton *amountKeyButton(UIView *host,CGRect frame,NSString *title,RZKeyStyle style,id owner,SEL action,long tag){
    BOOL primary=style==RZActionKey,backspace=EQ(title,@"删除");
    double h=frame.size.height,r=lo(RZRadiusControl,h*.31);
    double font=primary||EQ(title,@"清空")?RZTypeLead:h<44?22:25;
    RZPressButton *b=button(host,frame,backspace?@"":title,primary?onAccent():INK,font,owner,action,tag);
    b.accessibilityLabel=title;
    b.backgroundColor=primary?ORANGE:style==RZToolKey?semantic(RZFunctionKey):PAPER;
    roundView(b,r);
    if(style==RZDigitKey){
        b.clipsToBounds=NO;
        roundedShadow(b,r,RZKeyShadow.blur,RZKeyShadow.dy,isNight()?RZKeyShadow.night:RZKeyShadow.day);
    }
    if(backspace){[b setImage:symbol(@"delete.left",21) forState:0];b.tintColor=INK;}
    return b;
}

// One live label, one baseline. The old price is never drawn over the
// toolbar. A new keystroke discards the previous mask immediately.
static void revealEntryDigits(UILabel *label,NSString *previous){
    if(!easeOn()||Hidden||!label.window||W(label)<=0)return;
    NSString *value=label.text;
    NSRange span=entryChangedDigits(previous,value);
    if(!span.length)return;
    NSDictionary *font=@{NSFontAttributeName:label.font};
    double w=W(label),h=H(label),width=[value sizeWithAttributes:font].width;
    double scale=lo(1,w/hi(1,width));
    if(scale<label.minimumScaleFactor)return;
    double left=hi(0,w-[[value substringFromIndex:span.location] sizeWithAttributes:font].width*scale);
    double right=w-[[value substringFromIndex:span.location+span.length] sizeWithAttributes:font].width*scale;
    if(right<=left)return;
    UIView *mask=[[UIView alloc]initWithFrame:label.bounds];
    if(left>0)block(mask,box(0,0,left,h),WHITE,0);
    if(right<w)block(mask,box(right,0,w-right,h),WHITE,0);
    UIView *digits=block(mask,box(left,0,right-left,h),WHITE,0);
    digits.alpha=.42;label.maskView=mask;
    rzAnimate(.105,0,^{digits.alpha=1;},^(BOOL ok){
        if(label.maskView==mask)label.maskView=nil;
    });
}
static void entryArrival(UIView *view,double dx){
    if(motionLevel()==RZMotionOff||!view)return;
    view.transform=transform(0,1,easeOn()?dx:0,0);view.alpha=.45;
    rzAnimate(MotionSpec.settle,0,^{
        view.transform=transform(0,1,0,0);view.alpha=1;
    },nil);
}
static void entryMark(UIView *v,CGRect frame,NSString *name,BOOL all){
    if(!all){tile(v,frame.origin.x,frame.origin.y,frame.size.width,name);return;}
    UIView *badge=block(v,frame,selectionTint(),frame.size.width*.27);
    badge.userInteractionEnabled=NO;
    glyph(badge,badge.bounds,@"square.grid.2x2.fill",frame.size.width*.56,ORANGE);
}
static NSString *const lastEntryUnitKey=@"RZLastEntryUnit";
static NSString *lastEntryUnit(void){
    NSString *code=[[NSUserDefaults standardUserDefaults] stringForKey:bookPreference(lastEntryUnitKey)];
    return !Demo&&code&&[cardCurrencies() containsObject:code]?code:@"CNY";
}
@interface Entry:LedgerScreen{
@public
    NSMutableDictionary *item;
    RZEntryAmount *calculator;
    __weak UIButton *actionKey;
    BOOL editing,accountPicked,repeating,shortcut;
    NSString *captureSource,*initialAction;
    NSString *originalTime;
    NSDictionary *repaySuggestion;
    UISegmentedControl *mode;
    UITextField *note;
    UILabel *amount;
@private
    NSMutableDictionary *drafts;
    BOOL committed,transferUpward,savingsPhysical,readingScreenshot,keyboardLifted;
    RZEntryLayout layout;
    RZCategoryGrid grid;
    UIButton *caption;
    NSArray *photoItems;
    RZPhotoRequest *photoRequest;
    UIButton *photoButton;
    UIView *captionIcon,*body,*meta,*tools,*badges;
    UILabel *captionText;
    UIImageView *caret;
    NSArray *allNames,*quickNames;
    NSMutableArray *quickButtons;
    NSString *activeCategory,*unit,*fxStatus;
    NSDictionary *quote;
    NSInteger fxRequest;
    UIView *currencyBar;
    UILabel *rateValue,*rateDetail;
}
- (void)pressKey:(NSString *)key;
- (void)drawCurrencyBarFrom:(BOOL)wasForeign;
- (void)refreshQuote;
- (void)readScreenshot;
- (void)save;
- (void)saveWithReleases:(NSDictionary *)selections;
- (void)editFlag;
- (void)editTags;
- (void)applyCapture:(NSDictionary *)draft source:(NSString *)source;
@end
static void showCapturedEntry(UIViewController *owner,NSDictionary *draft,NSString *source){
    if(!owner.view.window||owner.presentedViewController||!draft)return;
    if([owner isKindOfClass:[Entry class]]){
        [(Entry *)owner applyCapture:draft source:source];return;
    }
    // Only the standalone voice shortcut needs to create an editor.
    Entry *entry=[Entry new];entry->item=[draft mutableCopy];entry->captureSource=source;entry->shortcut=owner==Tabs;
    showSheet(owner,entry);
}
#import "VoiceRecorder.h"
@implementation Entry
- (void)voice{
    [self endNote];
    if(!committed&&!readingScreenshot&&!photoRequest.busy&&entryCanCapture(editing,repaySuggestion,item))
        openVoice(self,unit,quote);
}
- (void)scanPayment:(id)source{
    if(!self.view.window||readingScreenshot||committed)return;
    if(!source){notice(self,@"未读到截图",@"请先复制付款截图并允许粘贴，或使用「识别截图」从相册选择。");return;}
    long epoch=BookEpoch;__weak Entry *weak=self;
    NSString *code=unit;
    readingScreenshot=YES;[self drawCurrencyBar];[self showConversion];
    recognizePaymentImage(source,^(NSString *raw){
        Entry *current=weak;
        if(!current||current->committed||epoch!=BookEpoch)return;
        current->readingScreenshot=NO;[current drawCurrencyBar];[current showConversion];
        if(!current.view.window||current.presentedViewController||!EQ(code,current->unit))return;
        NSDictionary *draft=ocrDraftInUnit(raw,stamp([NSDate date]),code,current->quote);
        if(!draft){notice(current,@"未识别出唯一金额",F(@"请核对币种，选择一张实付金额清晰的 %@ 截图，或手动记账。",current->unit));return;}
        showCapturedEntry(current,draft,@"截图识别");
    });
}
- (void)pasteScreenshot{
    // This is reachable only after an explicit menu tap. A URL or app
    // launch must never inspect the system pasteboard.
    if(!self.view.window||readingScreenshot||photoRequest.busy||self.presentedViewController||committed)return;
    if(!entryCanCapture(editing,repaySuggestion,item))return;
    [self scanPayment:[UIPasteboard generalPasteboard].image];
}
- (void)readScreenshot{
    if(readingScreenshot||photoRequest.busy||self.presentedViewController||committed)return;
    if(!entryCanCapture(editing,repaySuggestion,item))return;
    [self endNote];
    long epoch=BookEpoch;__weak Entry *weak=self;
    [photoRequest pickScreenshot:self done:^(NSArray *items){
        if(epoch==BookEpoch)[weak scanPayment:items.firstObject];
    }];
}
- (NSArray *)availableKinds{return captureSource?captureEntryKinds():entryKinds();}
#import "EntryExchange.h"
- (void)configureEntryKinds{
    NSArray *kinds=[self availableKinds];
    mode=segments(kinds,@"账单类型");
    mode.frame=box(0,0,lo(252,hi(184,W(self.view)-134)),34);
    [mode addTarget:self action:@selector(switchType) forControlEvents:changedEvent];
    if([kinds containsObject:item[@"type"]]){
        mode.selectedSegmentIndex=[kinds indexOfObject:item[@"type"]];
        self.navigationItem.titleView=mode;
    }else self.title=item[@"type"];
}
- (void)startPendingQuote{
    if(!EQ(fxStatus,@"待刷新"))return;
    if(!repeating)quote=fxFallback(Book[@"fxRates"],unit,nil);
    [self refreshQuote];
}
- (void)applyCapture:(NSDictionary *)draft source:(NSString *)source{
    if(committed||!entryCanCapture(editing,repaySuggestion,item)||!replaceCapturedDraft(item,calculator,draft))return;
    [self endNote];
    fxRequest++;captureSource=source;originalTime=item[@"date"];
    unit=item[@"currency"]?:@"CNY";quote=item[@"fxRate"];
    fxStatus=!EQ(unit,@"CNY")&&!quote?@"待刷新":@"已锁定";
    [drafts removeAllObjects];accountPicked=YES;repeating=transferUpward=savingsPhysical=NO;
    // Attachments live separately from the recognized row and remain in
    // the same unsaved session. A cancelled recognition never enters here.
    note.text=item[@"note"];
    [UIView performWithoutAnimation:^{
        [self configureEntryKinds];[self reload];placeScroll(self->scroll,0);
    }];
    [self startPendingQuote];feedback();
}
- (void)viewDidLoad{
    [super viewDidLoad];
    if(!editing)prepareCues();
    BOOL blank=!item;
    if(blank)item=freshEntry(defaultCategory(NO));
    drafts=[NSMutableDictionary new];
    photoItems=arrayOrEmpty(item[@"receiptPhotos"]);
    photoRequest=[RZPhotoRequest new];
    accountPicked=!blank&&(!editing||moveRow(item));
    savingsPhysical=!blank&&savingsDirection(item)&&!reserveChange(item);
    [self suggestAccount];
    originalTime=item[@"date"];
    unit=blank?lastEntryUnit():item[@"currency"]?:@"CNY";quote=item[@"fxRate"];fxStatus=@"已锁定";
    if(!editing&&!EQ(unit,@"CNY")&&!quote)fxStatus=@"待刷新";
    NSInteger original=entryOriginalAmount(item);
    calculator=[RZEntryAmount new];
    calculator->digits=(editing||original>0)?decimal(original):[Review hasSuffix:@"-entry"]?@"26.80":@"";
    [self configureEntryKinds];
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"选项" style:0 target:self action:@selector(more)];
    note=[UITextField new];note.text=item[@"note"];note.placeholder=@"添加备注…";note.font=rzFont(RZTypeValue,RZRegular);
    note.returnKeyType=9;[note addTarget:self action:@selector(endNote) forControlEvents:1<<19];
    [note addTarget:self action:@selector(noteFocus) forControlEvents:(1<<16)|(1<<18)];
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    [self startPendingQuote];
    if(EQ(initialAction,@"ocr")){initialAction=nil;[self readScreenshot];}
}
- (void)endNote{
    BOOL restore=keyboardLifted||note.firstResponder;
    [note resignFirstResponder];
    if(restore){keyboardLifted=YES;placeScroll(scroll,0);[self.view setNeedsLayout];}
}
- (void)updatePhotos{
    empty(photoButton);
    double w=W(photoButton),h=H(photoButton);
    photoButton.accessibilityLabel=photoItems.count?F(@"查看或编辑 %lu 张图片",photoItems.count):@"添加图片";
    id first=Hidden?nil:photoItems.firstObject;
    if(!first){glyph(photoButton,box(3,0,32,h),@"photo.badge.plus",19,photoItems.count?ORANGE:MUTED);}
    else artwork(photoButton,box(5,(h-26)*.5,26,26),first,nil,6,26);
    if(photoItems.count)label(photoButton,box(31,0,w-34,h),F(@"%lu",photoItems.count),13,.42,ORANGE,1);
}
- (void)editPhotos{
    if(readingScreenshot||photoRequest.busy||self.presentedViewController)return;
    [self endNote];__weak Entry *weak=self;
    RZPicturesChosen finish=^(NSArray *items){
        Entry *page=weak;if(!page)return;
        page->photoItems=[items copy];[page updatePhotos];feedback();
    };
    if(!photoItems.count){[photoRequest pick:self card:NO done:finish];return;}
    RZReceiptPhotos *gallery=[RZReceiptPhotos new];gallery->items=[photoItems mutableCopy];
    gallery->update=finish;showSheet(self,gallery);
}
- (void)noteFocus{[self.view setNeedsLayout];}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    if(!meta)return;
    double keyboard=self.view.keyboardLayoutGuide.layoutFrame.origin.y;
    RZEntryScroll state=entryScroll(height,bottom,top+layout.end,meta.frame.origin.y+H(meta),
                                    keyboard,note.firstResponder,keyboardLifted);
    keyboardLifted=state.lifted;
    BOOL overflow=state.content>height+.5&&!keyboardLifted;
    if(scroll.bounces!=overflow)scroll.bounces=scroll.alwaysBounceVertical=overflow;
    if(scroll.contentSize.height!=state.content)scroll.contentSize=(CGSize){width,state.content};
    if(state.place)placeScroll(scroll,state.offset);
}
- (void)clearRepaymentSuggestion{
    if(!repaySuggestion)return;
    repaySuggestion=nil;[calculator pressKey:@"清空"];item[@"amount"]=@0;
    [self updateAmount];
    [self drawCurrencyBar];[self showConversion];
}
- (void)switchType{
    [self endNote];placeScroll(scroll,0);
    NSInteger n=mode.selectedSegmentIndex;
    NSArray *kinds=[self availableKinds];
    if(n<0||n>=kinds.count)return;
    NSInteger prior=[kinds indexOfObject:item[@"type"]];
    NSString *target=kinds[n];
    if(captureSource){
        if(EQ(target,item[@"type"]))return;
        BOOL income=EQ(target,@"收入");
        if(income!=EQ(item[@"type"],@"收入")){item[@"category"]=defaultCategory(income);item[@"sub"]=@"";}
        item[@"type"]=target;[self updateCaption];[self drawBody];[self updateTools];feedback();return;
    }
    BOOL returning=drafts[target]!=nil;
    NSString *fallback=returning||n==3?nil:n==2?categoriesFor(@"转账").firstObject:defaultCategory(n==1);
    BOOL wasTransfer=moveRow(item);
    if(!entrySwitch(item,drafts,target,fallback,&accountPicked))return;
    [self clearRepaymentSuggestion];
    if(!returning)[self suggestAccount];
    feedback();
    if(wasTransfer!=moveRow(item)&&height-top-hi(10,bottom)<512){[self reload];return;}
    [self updateCaption];[self drawBody];[self updateTools];
    entryArrival(body,n>prior?16:-16);entryArrival(tools,n>prior?7:-7);
}
- (void)suggestAccount{
    if(!editing&&!accountPicked&&!moveRow(item)&&!EQ(item[@"type"],@"退款"))
        item[@"from"]=entryAccount(item[@"type"],item[@"category"],item[@"sub"]);
}
- (void)updateAmount{
    NSString *digits=calculator->digits,*op=calculator->op;
    NSString *s=digits.length?digits:@"0";
    if(![s containsString:@"."])s=F(@"%@.00",s);
    NSString *symbol=EQ(unit,@"CNY")?@"¥":F(@"%@ ",unit);
    NSString *value=op?F(@"%@%@ %@ %@",symbol,decimal(calculator->accumulator),op,digits.length?s:@""):F(@"%@%@",symbol,s);
    NSString *title=[calculator actionTitle];
    if(actionKey&&!EQ(actionKey.accessibilityLabel,title)){
        [UIView performWithoutAnimation:^{
            self->actionKey.accessibilityLabel=title;
            [self->actionKey setTitle:title forState:0];
            self->actionKey.titleLabel.font=rzFont(op?25:RZTypeLead,RZSemibold);
        }];
    }
    [self showConversion];
    NSString *previous=amount.text;
    amount.maskView=nil;
    amount.text=value;
    amount.textColor=digits.length||op?rowColor(item):MUTED;
    double name=[captionText sizeThatFits:(CGSize){4096,layout.head}].width+1;
    double price=[amount sizeThatFits:(CGSize){4096,layout.head}].width+1;
    RZReadout r=entryReadout(layout,name,price,!caret.hidden);
    double h=layout.head;
    caption.frame=box(layout.pad,top,r.amountX-3,h);
    double scale=r.icon/W(captionIcon);
    captionIcon.transform=transform(0,scale,0,0);
    captionIcon.center=(CGPoint){r.icon*.5,h*.5};
    captionText.frame=box(r.icon+8,0,r.name,h);
    caret.frame=box(r.caret,0,14,h);
    amount.frame=box(layout.pad+r.amountX,top,layout.w-r.amountX,h);
    revealEntryDigits(amount,previous);
    [self showPaymentAmount];
}
- (void)updateCaption{
    BOOL dropdown=!moveRow(item)&&(!EQ(item[@"type"],@"退款")||!text(item[@"ref"]).length);
    caption.userInteractionEnabled=dropdown;caret.hidden=!dropdown;
    captionText.text=displayRowLabel(item);
    caption.accessibilityLabel=dropdown?F(@"选择细项，当前%@",captionText.text):captionText.text;
    [captionIcon removeFromSuperview];
    captionIcon=tile(caption,0,0,lo(46,layout.head*.70),categoryOf(item));
    [self updateAmount];
}
- (void)paintCategory:(UIButton *)b name:(NSString *)name selected:(BOOL)on all:(BOOL)last{
    NSString *display=last?name:categoryTitle(rowCategoryKind(item),nil,name);
    empty(b);b.accessibilityLabel=last?@"全部分类":on?F(@"%@，已选中",display):display;
    double w=W(b),h=H(b);
    double y=(h-grid.icon-grid.caption-grid.gutter)*.5;
    if(on){
        UIView *bg=block(b,box(1.5,1.5,w-3,h-3),CLEAR,0);
        selectionStyle(bg,YES,CLEAR,lo(RZRadiusItem,h*.25));
        bg.userInteractionEnabled=NO;
    }
    entryMark(b,box((w-grid.icon)*.5,y,grid.icon,grid.icon),on?categoryOf(item):name,last);
    double font=w<60||grid.cellH<56?12:width>=410?14:13.5;
    UILabel *title=label(b,box(2,y+grid.icon+grid.gutter,w-4,grid.caption),display,font,on?.44:.2,on?ORANGE:INK,1);
    title.minimumScaleFactor=.8;
}
- (void)drawCategories{
    // Keep the quick grid tap-only. Its left swipes must not dismiss Entry.
    body.tag=RZHorizontalSurface;
    allNames=categories(EQ(item[@"type"],@"收入"));
    NSString *value=item[@"category"];
    if(categoryRemoved(rowCategoryKind(item),nil,value))value=@"";
    long count=(long)allNames.count+(value.length&&![allNames containsObject:value]);
    grid=entryGrid(layout,count);
    quickNames=entryQuickNames(allNames,value,grid.visible);
    quickButtons=[NSMutableArray new];activeCategory=value;
    for(long j=0;j<=quickNames.count;j++){
        BOOL last=j==quickNames.count;
        NSString *c=last?@"全部分类":quickNames[j];
        double x=entryCellX(grid,j),y=grid.inset+j/grid.cols*grid.cellH;
        UIButton *b=tap(body,box(x,y,grid.cellW,grid.cellH),c,self,@selector(category:),last?-1:j);
        if(!last)[quickButtons addObject:b];
        [self paintCategory:b name:c selected:!last&&EQ(value,c) all:last];
    }
}
- (void)refreshCategory{
    [self updateCaption];
    NSString *selected=categoryRemoved(rowCategoryKind(item),nil,item[@"category"])?@"":item[@"category"];
    NSArray *next=entryQuickNames(allNames,selected,grid.visible);
    if(next.count!=quickButtons.count){
        [self drawBody];[self updateTools];return;
    }
    for(NSInteger i=0;i<quickButtons.count;i++){
        NSString *value=next[i];BOOL on=EQ(value,item[@"category"]);
        if(!on&&!EQ(activeCategory,quickNames[i])&&EQ(value,quickNames[i]))continue;
        UIButton *b=quickButtons[i];
        [self paintCategory:b name:value selected:on all:NO];
        if(on&&easeOn())pop(b);
    }
    activeCategory=item[@"category"];quickNames=next;
    [self updateTools];
}
- (void)savingsMethod{
    NSInteger dir=savingsDirection(item);if(!dir)return;
    NSString *reserveOption=dir>0?@"留在原账户，仅扣减可支配余额":@"释放留存，恢复原账户可支配余额";
    if(dir<0&&savedPair(item[@"to"],item[@"from"])<=0&&reserveChange(item)>=0){
        notice(self,@"没有可释放的留存",@"如果钱已从存款账户实际转出，请直接记录转账。");return;
    }
    choose(self,@"存款方式",@[reserveOption,@"已实际转账，更新两边的实际余额"],^(NSString *s){
        self->savingsPhysical=!EQ(s,reserveOption);[self drawBody];
    });
}
- (void)reverseTransfer:(UIButton *)sender{
    if(![body isKindOfClass:[RZTransferAccounts class]]||sender.superview!=body)return;
    if(!entryReverseTransfer(item,&transferUpward)){
        notice(self,@"请选择两个不同的账户",nil);return;
    }
    accountPicked=YES;
    [(RZTransferAccounts *)body reverseWithDraft:item upward:transferUpward];
    feedback();
}
- (void)drawBody{
    [body removeFromSuperview];
    double w=layout.w,h=layout.grid;
    quickButtons=nil;allNames=quickNames=nil;
    CGRect frame=box(layout.pad,top+layout.head+RZEntryToolbar+layout.toolGap,w,h);
    if(moveRow(item)){
        RZTransferAccounts *accountsView=[[RZTransferAccounts alloc]initWithFrame:frame];
        accountsView.physical=savingsPhysical;
        elevatedStyle(accountsView,RZRadiusCard,RZCardShadow);
        [scroll addSubview:accountsView];body=accountsView;
        [accountsView configure:item upward:transferUpward target:self];
        [self showPaymentAmount];
        return;
    }
    body=block(scroll,frame,PAPER,RZRadiusCard);
    if(EQ(item[@"type"],@"退款")&&text(item[@"ref"]).length){
        NSDictionary *parent=catalog()[@"byId"][item[@"ref"]];
        label(body,box(16,h*.5-40,w-32,26),parent?displayRowLabel(parent):@"原单不在当前账本",17,.36,INK,0);
        if(parent)label(body,box(16,h*.5-7,w-32,31),F(@"支出 %@    已退 %@",money(CENTS(parent)),money(refundedAmount(parent))),16,.08,MUTED,0);
    }else [self drawCategories];
}
- (void)metaButton:(CGRect)frame tag:(NSInteger)tag value:(NSString *)value title:(NSString *)title{
    BOOL account=tag==0;
    SEL action=account?@selector(account:):@selector(pickDate:);
    UIButton *b=tap(tools,frame,F(@"%@，%@",title,value),self,action,tag);
    double w=W(b),h=H(b),icon=account?21:16,arrow=account?14:0,gap=width<365?4:6;
    if(width<365&&tag==2){icon=0;gap=0;}
    UILabel *l=label(b,b.bounds,value,width<365?13:14.5,.24,INK,1);
    double textW=lo(w-icon-gap-arrow-10,[l sizeThatFits:(CGSize){1000,h}].width+1);
    double x=(w-icon-gap-textW-arrow)*.5;
    if(account){
        NSString *a=text(item[@"from"]);
        if(a.length)tile(b,x,(h-icon)*.5,icon,badgeName(a));
        else glyph(b,box(x,0,icon,h),@"wallet.bifold",16,MUTED);
        glyph(b,box(x+icon+gap+textW+2,0,12,h),@"chevron.down",10,MUTED);
    }else if(icon)glyph(b,box(x,0,icon,h),tag==1?@"calendar":@"clock",14,MUTED);
    l.frame=box(x+icon+gap,0,textW,h);l.minimumScaleFactor=.82;
}
- (void)updateTools{
    empty(tools);
    NSString *d=prefix(item[@"date"],10);
    NSString *day=dayName(d);
    if(!EQ(prefix(d,4),prefix(today(),4))&&![day hasSuffix:@"天"])
        day=[d stringByReplacingOccurrencesOfString:@"-" withString:@"/"];
    double w=layout.w,h=layout.meta,aw=moveRow(item)?0:round(w*.385);
    double timeW=round((w-aw)*.45);
    if(aw){
        NSString *a=text(item[@"from"]);
        [self metaButton:box(0,0,aw,h) tag:0 value:a.length?accountDisplay(a):@"未指定" title:@"选择账户"];
        block(tools,box(aw,(h-17)*.5,.5,17),hairlineColor(),0);
    }
    [self metaButton:box(aw,0,w-timeW-aw,h) tag:1 value:day title:@"选择日期"];
    block(tools,box(w-timeW,(h-17)*.5,.5,17),hairlineColor(),0);
    [self metaButton:box(w-timeW,0,timeW,h) tag:2 value:piece(item[@"date"],11,5) title:@"选择时间"];
}
- (void)pickDate:(UIButton *)button{
    [self endNote];
    entryPicker(self,item[@"date"],button.tag==2,^(NSString *picked){
        self->item[@"date"]=picked;
        if(self->repaySuggestion&&!EQ(self->repaySuggestion[@"date"],prefix(picked,10)))[self clearRepaymentSuggestion];
        [self updateTools];
    });
}
- (void)updateBadges{
    [badges removeFromSuperview];badges=nil;
    NSString *flag=text(item[@"flag"]),*tags=text(item[@"tags"]);
    double row=layout.meta;
    NSString *tagTitle=tags.length?F(@"#%@",tags):@"";
    NSDictionary *style=@{NSFontAttributeName:rzFont(12,RZSemibold)};
    RZEntryBadges sizes=entryBadges(layout.w,[flag sizeWithAttributes:style].width,[tagTitle sizeWithAttributes:style].width);
    if(flag.length||tags.length){
        badges=block(meta,box(46+sizes.note,row,sizes.flag+sizes.tags,row),CLEAR,0);
        for(int i=0;i<2;i++){
            double span=i?sizes.tags:sizes.flag;if(span<16)continue;
            NSString *title=i?tagTitle:flag;
            UIButton *b=tap(badges,box(i?sizes.flag:0,0,span,row),F(@"修改%@，%@",i?@"标签":@"账单标记",title),
                            self,i?@selector(editTags):@selector(editFlag),0);
            UIView *pill=badgeSurface(b,box(2,(row-24)*.5,span-4,24),ORANGE);
            UILabel *badgeText=label(pill,box(5,0,span-14,24),title,12,RZSemibold,ORANGE,1);
            badgeText.minimumScaleFactor=.82;
        }
    }
    note.frame=box(41,row,sizes.note,row);
}
- (void)draw{
    self.view.backgroundColor=BG;
    layout=entryLayoutWithTools(width,height-top-hi(10,bottom),moveRow(item));
    double w=layout.w,h=layout.head,pad=layout.pad;
    caption=tap(scroll,box(pad,top,w*.5,h),@"",self,@selector(pickSub),0);
    captionText=label(caption,caption.bounds,@"",width<365?15:17,.4,INK,0);
    captionText.minimumScaleFactor=.8;
    caret=glyph(caption,box(0,0,14,h),@"chevron.down",12,MUTED);
    amount=amountLabel(scroll,box(pad,top,w,h),@"",lo(RZTypeEntry,h*.69),RZHeavy,INK,2);
    amount.minimumScaleFactor=.34;
    currencyBar=block(scroll,box(pad,top+h,w,RZEntryToolbar),CLEAR,0);
    [self drawCurrencyBar];
    [self updateCaption];
    [self drawBody];
    double row=layout.meta;
    meta=block(scroll,box(pad,top+layout.keysY-layout.gap-2*row,w,row*2),PAPER,RZRadiusCard);
    tools=block(meta,box(0,0,w,row),CLEAR,0);
    [self updateTools];
    separator(meta,13,row);
    glyph(meta,box(13,row,20,row),@"square.and.pencil",15,MUTED);
    [meta addSubview:note];[self updateBadges];
    photoButton=tap(meta,box(w-55,row,53,row),@"添加图片",self,@selector(editPhotos),0);
    [self updatePhotos];

    NSArray *keys=entryAmountKeys();
    for(int j=0;j<16;j++){
        RZKeyFrame f=keyFrame(w,layout.keyH,layout.keyGap,j);
        CGRect frame=box(pad+f.x,top+layout.keysY+f.y,f.w,f.h);
        NSString *key=j==15?[calculator actionTitle]:keys[j];
        RZKeyStyle style=j==15?RZActionKey:j%4==3?RZToolKey:RZDigitKey;
        UIButton *b=amountKeyButton(scroll,frame,key,style,self,@selector(key:),j);
        if(j==15){
            actionKey=b;b.titleLabel.font=rzFont(calculator->op?25:RZTypeLead,RZSemibold);
            [b addTarget:self action:@selector(primeSave) forControlEvents:1<<0];
        }else if(j==3){
            UILongPressGestureRecognizer *hold=[[UILongPressGestureRecognizer alloc]initWithTarget:self action:@selector(holdDelete:)];
            hold.minimumPressDuration=.48;hold.cancelsTouchesInView=YES;[b addGestureRecognizer:hold];
            __weak Entry *owner=self;
            b.accessibilityCustomActions=@[[[UIAccessibilityCustomAction alloc]initWithName:@"清空金额" actionHandler:^BOOL(UIAccessibilityCustomAction *a){
                [owner clearAmount];return YES;
            }]];
        }
    }
    scroll.delaysContentTouches=NO;
    scroll.contentSize=(CGSize){width,hi(height,top+layout.end+hi(10,bottom))};
}
- (void)account:(UIButton *)sender{
    [self endNote];
    BOOL incoming=sender.tag!=0,repay=EQ(item[@"type"],@"还款");
    NSString *key=incoming?@"to":@"from";
    NSArray *names=repay?repaymentAccounts(incoming,item[incoming?@"from":@"to"]):accounts();
    NSMutableArray *opts=[names mutableCopy];
    if(!moveRow(item))[opts addObject:@"不指定账户"];
    [opts addObject:@"＋ 新建账户"];
    NSString *title=repay?(incoming?@"还款至":@"付款账户"):moveRow(item)?(incoming?@"转入账户":@"转出账户"):@"选择账户";
    choices(self,title,opts,item[key],YES,^(NSString *s){
       Choice apply=^(NSString *a){
           entryChooseAccount(self->item,key,a);
           if(self->repaySuggestion&&!EQ(self->repaySuggestion[@"to"],self->item[@"to"]))[self clearRepaymentSuggestion];
           if(incoming||!EQ(self->item[@"type"],@"转账"))self->accountPicked=YES;
           if(moveRow(self->item))[self drawBody];else [self updateTools];
       };
       if([s hasPrefix:@"＋"])newAccountOfKind(self,repay&&incoming?2:1,apply);
       else apply(EQ(s,@"不指定账户")?@"":s);
    });
}
- (void)categoriesChanged{
    NSString *kind=rowCategoryKind(item),*c=item[@"category"];
    // Leave a historic bill untouched if its category is no longer offered.
    // Only a new, unsaved selection needs a live replacement.
    NSDictionary *original=editing?catalog()[@"byId"][item[@"id"]]:nil;
    BOOL historic=original&&EQ(original[@"type"],item[@"type"])&&EQ(original[@"category"],c);
    if(!historic&&categoryRemoved(kind,nil,c)){
        item[@"category"]=defaultCategory(EQ(kind,@"收入"));item[@"sub"]=@"";[self suggestAccount];
    }else if((!historic||!EQ(original[@"sub"],item[@"sub"]))&&categoryRemoved(kind,c,item[@"sub"])){
        item[@"sub"]=@"";[self suggestAccount];
    }
    [self drawBody];[self updateCaption];[self updateTools];
    generation=Generation;
}
- (CategorySync)syncPicker:(BOOL)child{
    // The chooser is modal. Restore its one pending deletion together with
    // the active selection and suggested account, without saving the draft.
    __block NSDictionary *prior=nil;
    NSString *field=child?@"sub":@"category";
    return ^NSString *(RZCategoryAction change,NSString *key){
        NSMutableDictionary *draft=self->item;
        if(change==RZCatDelete){
            prior=EQ(draft[field],key)?@{@"category":draft[@"category"],@"sub":draft[@"sub"],@"from":draft[@"from"]}:nil;
        }else if(change==RZCatRestore&&prior&&EQ(prior[field],key)){
            [draft addEntriesFromDictionary:prior];prior=nil;
        }
        [self categoriesChanged];
        if(change==RZCatRename)refreshPage();
        return draft[field];
    };
}

- (void)addCategory:(NSString *)parent apply:(Choice)apply{
    NSString *kind=rowCategoryKind(item);
    inputText(self,parent.length?@"自定义细项":@"自定义分类",@"",NO,^(NSString *value){
        NSString *why=nil;
        NSString *key=changeCategory(kind,parent,nil,value,RZCatAdd,&why);
        if(!key){notice(self,@"未能添加",why);return;}
        apply(key);
    });
}
- (void)pickSub{
    if(moveRow(item)||(EQ(item[@"type"],@"退款")&&text(item[@"ref"]).length))return;
    [self endNote];
    NSString *c=item[@"category"],*kind=rowCategoryKind(item);
    if(!c.length){[self showAllCategories];return;}
    NSMutableArray *a=[itemsInCategory(kind,c) mutableCopy];[a insertObject:@"" atIndex:0];
    if(EQ(c,@"游戏"))[a insertObject:@"＋ 添加游戏" atIndex:1];
    [a addObject:@"＋ 自定义细项"];
    Choice apply=^(NSString *sub){self->item[@"sub"]=sub;[self suggestAccount];[self refreshCategory];};
    categoryChoices(self,kind,c,a,item[@"sub"],[self syncPicker:YES],^(NSString *s){
        if(EQ(s,@"＋ 添加游戏")){
            choices(self,@"游戏库",RZLibrary[@"gameLibrary"],@"",NO,^(NSString *game){
                NSString *why=nil;
                if(categoryRemoved(kind,c,game)){
                    if(!changeCategory(kind,c,game,nil,RZCatRestore,&why)){notice(self,@"未能恢复",why);return;}
                }else{
                    NSMutableArray *g=[arrayOrEmpty(Book[@"myGames"]) mutableCopy];mergeNames(g,@[game]);
                    if(!commit(@{@"myGames":g})){notice(self,@"未能添加",ReadError);return;}
                }
                apply(game);
            });
        }else if(EQ(s,@"＋ 自定义细项"))[self addCategory:c apply:apply];
        else apply(s);
    });
}
- (void)useCategory:(NSString *)s{
    BOOL same=EQ(s,item[@"category"]),added=![allNames containsObject:s];
    if(!same){
        item[@"category"]=s;item[@"sub"]=@"";[self suggestAccount];feedback();
    }
    if(added){[self drawBody];[self updateCaption];[self updateTools];}
    else if(!same)[self refreshCategory];
    if((same&&!added)||EQ(s,@"游戏")||EQ(s,@"AI 订阅")||EQ(standardLabel(s),@"会员订阅"))[self pickSub];
}
- (void)showAllCategories{
    NSString *kind=rowCategoryKind(item);
    __weak Entry *owner=self;
    categoryChoices(self,kind,nil,[allNames arrayByAddingObject:@"＋ 自定义分类"],item[@"category"],[self syncPicker:NO],^(NSString *s){
        if(EQ(s,@"＋ 自定义分类"))[self addCategory:nil apply:^(NSString *name){[owner useCategory:name];}];
        else [self useCategory:s];
    });
}
- (void)category:(UIButton *)b{
    [self endNote];
    if(b.tag==-1)[self showAllCategories];
    else if((NSUInteger)b.tag<quickNames.count)[self useCategory:quickNames[b.tag]];
}
- (void)editFlag{
    [self endNote];
    choose(self,@"账单标记",@[@"正常计入",@"不计收支",@"不计预算",@"不计收支&预算"],^(NSString *flag){
        self->item[@"flag"]=EQ(flag,@"正常计入")?@"":flag;[self updateBadges];
    });
}
- (void)editTags{
    [self endNote];
    inputText(self,@"标签",item[@"tags"],NO,^(NSString *value){
        self->item[@"tags"]=value;[self updateBadges];
    });
}
- (void)more{
    [self endNote];
    NSMutableArray *options=[NSMutableArray array];
    if(!moveRow(item)&&!EQ(item[@"type"],@"退款"))[options addObject:@"二级分类"];
    if(moveRow(item))[options addObject:@"手续费"];
    if(EQ(item[@"type"],@"支出"))[options addObject:@"优惠券"];
    [options addObjectsFromArray:@[@"标签",@"账单标记"]];
    if(entryCanCapture(editing,repaySuggestion,item))[options addObject:@"粘贴截图记账"];
    choose(self,@"更多选项",options,^(NSString *v){
        if(EQ(v,@"粘贴截图记账")){[self performSelector:@selector(pasteScreenshot) withObject:nil afterDelay:.35];return;}
        if(EQ(v,@"二级分类")){[self performSelector:@selector(pickSub) withObject:nil afterDelay:.32];return;}
        if(EQ(v,@"账单标记")){[self editFlag];return;}
        if(EQ(v,@"标签")){[self editTags];return;}
        NSString *k=EQ(v,@"手续费")?@"fee":@"coupon";
        inputText(self,F(@"%@金额（%@，记账金额填实付）",v,self->unit),decimal(N(self->item[k])),YES,^(NSString *value){
            long n=parseAmount(value);
            if(n<0){notice(self,@"请输入正确的金额",nil);return;}
            if(self->repaySuggestion&&EQ(k,@"fee")){
                NSInteger total=suggestedDebit(self->repaySuggestion,n,N(self->item[@"coupon"]));
                if(!total){notice(self,@"请核对含手续费的实付金额",nil);return;}
                self->item[@"amount"]=@(total);self->calculator->digits=decimal(total);
            }
            self->item[k]=@(n);[self updateAmount];
        });
    });
}
- (NSInteger)result{return [calculator result];}
- (void)primeSave{if(!calculator->op)[HapticsManager prepareSave];}
- (void)clearAmount{
    if(committed)return;
    if(!N(Book[@"muteKeys"]))[HapticsManager send:RZLight];
    [self pressKey:@"清空"];
}
- (void)holdDelete:(UILongPressGestureRecognizer *)hold{if(hold.state==1)[self clearAmount];}
- (void)key:(UIButton *)b{
    if(committed)return;
    NSString *key=b.accessibilityLabel;
    // A successful save replaces the keypad tick. On a rejected or
    // unchanged draft only the ordinary keypad preference applies.
    BOOL waitForSave=EQ(key,@"完成")&&saveFeedbackEnabled();
    if(!waitForSave)[HapticsManager amountKey:b];
    [self pressKey:key];
    if(waitForSave&&!committed)[HapticsManager amountKey:b];
}
- (void)pressKey:(NSString *)k{
    [self endNote];
    if(EQ(k,@"完成")&&!calculator->op){[self save];return;}
    if(repaySuggestion){
        // Treat the prefill like selected text. Typing replaces it in one tap.
        if(EQ(k,@"+")||EQ(k,@"−")){
            repaySuggestion=nil;[self drawCurrencyBar];[self showConversion];
        }
        else{
            [self clearRepaymentSuggestion];
            if(EQ(k,@"删除")||EQ(k,@"清空"))return;
        }
    }
    NSString *error=[calculator pressKey:EQ(k,@"完成")?@"=":k];
    if(error){showResult(error);return;}
    [self updateAmount];
}
- (void)altAccount{[self account:nil];}
- (void)save{[self saveWithReleases:nil];}
- (void)saveWithReleases:(NSDictionary *)selections{
    if(committed)return;
    if(!currentRepaymentSuggestion(repaySuggestion,item)){
        [self clearRepaymentSuggestion];
        notice(self,@"请重新核对还款",@"账期、还款金额或日期已变化。已清除预填金额，请按实际还款重新输入。");return;
    }
    if(readingScreenshot||photoRequest.busy){notice(self,@"正在处理图片",@"请稍等片刻再保存。");return;}
    if(!quote&&EQ(fxStatus,@"获取中")){showResult(@"正在获取参考汇率，也可点汇率栏手动输入");return;}
    if(!EQ(unit,@"CNY")&&!validFXRate(quote)){notice(self,@"缺少汇率",@"请点金额下方的汇率栏，刷新或手动输入。");return;}
    NSMutableDictionary *prepared=fxPreparedRow(item,[self result],unit,quote);
    if(!prepared){notice(self,@"折算金额无效",@"请核对汇率，金额折算后须至少为 1 分且不能超出上限。");return;}
    long n=CENTS(prepared);
    if(n<1||n>999999999999||N(prepared[@"fee"])>n+N(prepared[@"coupon"])){notice(self,@"请核对金额和手续费",nil);return;}
    if(moveRow(prepared)){
        BOOL repay=EQ(prepared[@"type"],@"还款");
        if(repay&&n+N(prepared[@"coupon"])-N(prepared[@"fee"])<=0){
            notice(self,@"还款到账金额须大于零",@"请核对实付金额和手续费。");return;
        }
        if(!text(prepared[@"from"]).length||!text(prepared[@"to"]).length){
            notice(self,repay?@"请先选择付款账户和还款账户":@"请选择转出和转入账户",nil);return;
        }
        if(EQ(prepared[@"from"],prepared[@"to"])){
            notice(self,repay?@"付款账户和还款账户不能相同":@"转出和转入账户不能相同",nil);return;
        }
    }
    long refunded=refundedAmount(prepared);
    if(refunded&&(!EQ(prepared[@"type"],@"支出")||n<refunded)){
        notice(self,@"已有退款关联",@"原支出不能低于已退款金额，也不能改为其他类型。");return;
    }
    if(EQ(prepared[@"type"],@"退款")){
        NSDictionary *parent=catalog()[@"byId"][prepared[@"ref"]];
        long prior=editing?CENTS(catalog()[@"byId"][prepared[@"id"]]):0;
        if(parent&&refundedAmount(parent)-prior+n>CENTS(parent)){notice(self,@"退款超过原支出",@"请核对可退金额。");return;}
    }
    if(editing&&EQ(prefix(originalTime,16),prefix(prepared[@"date"],16)))prepared[@"date"]=originalTime;
    prepared[@"amount"]=@(n);prepared[@"note"]=note.text?:@"";
    NSDictionary *previous=editing?catalog()[@"byId"][prepared[@"id"]]:nil;
    if(editing&&!previous){notice(self,@"账单已变动",@"请返回后重新打开这笔账单。");return;}
    NSInteger modeForSavings=savingsFlow(prepared,savingsPhysical);
    if(modeForSavings)prepared[@"savingsFlow"]=@(modeForSavings);
    else [prepared removeObjectForKey:@"savingsFlow"];
    NSString *problem=savingsConflict(previous,prepared);
    if(problem){notice(self,@"请核对存款",problem);return;}
    // A round trip through the segments must not mark an import as edited,
    // reorder records with equal timestamps or initialize a recipient balance.
    BOOL photosOnly=previous&&[prepared isEqual:previous];
    LedgerScreen *list=shortcut?nil:presentedLedgerList();
    if(photosOnly&&[photoItems isEqual:arrayOrEmpty(previous[@"receiptPhotos"])]){
        committed=YES;
        if(!list)Day=prefix(previous[@"date"],10);
        finishEntry(list,previous[@"id"],nil);return;
    }
    NSDictionary *priorBook=Book;
    for(NSDictionary *err in entryShortfalls(previous,prepared)){
        NSString *key=err[@"name"];
        if(selections[key])continue;
        Choice swap=nil;
        if(EQ(err[@"name"],prepared[@"from"])&&!plusRow(prepared))
            swap=^(NSString *name){ [self performSelector:@selector(altAccount) withObject:nil afterDelay:.35]; };
        warnBalance(self,err,nil,Hidden,swap,^(NSArray *sources){
            if(priorBook!=Book||![fxPreparedRow(self->item,[self result],self->unit,self->quote)[@"amount"] isEqual:prepared[@"amount"]]){
                notice(self,@"请重新核对",@"账本或折算金额已变化，未取回存钱。草稿已保留。");return;
            }
            NSMutableDictionary *choices=[selections mutableCopy]?:[NSMutableDictionary new];
            choices[key]=sources;[self saveWithReleases:choices];
        });
        return;
    }
    NSMutableDictionary *saving=[prepared mutableCopy];
    linkPayment(saving,previous);
    if(editing&&(EQ(prepared[@"origin"],@"qianji")||prepared[@"sent"]))saving[@"edited"]=@YES;
    if(!previous||!EQ(previous[@"category"],prepared[@"category"])||!EQ(previous[@"sub"],prepared[@"sub"])||!EQ(previous[@"from"],prepared[@"from"])||!EQ(previous[@"type"],prepared[@"type"]))saving[@"accountUse"]=@(N(Book[@"revision"])+1);
    NSString *undoDay=previous&&!list?prefix(previous[@"date"],10):Day;
    BOOL success=selections.count?saveFundedEntry(priorBook,saving,photoItems,selections):
        saveRowWithPhotos(photosOnly?previous:saving,photoItems,photosOnly);
    if(!success){
        notice(self,@"未保存",ReadError?:@"请检查图片和本机存储空间。");return;
    }
    NSDictionary *savedBook=Book;
    committed=YES;
    if(!Demo&&!editing&&!moveRow(item)&&!text(item[@"ref"]).length)
        [[NSUserDefaults standardUserDefaults] setObject:unit forKey:bookPreference(lastEntryUnitKey)];
    savedFeedback(RZRecorded,!previous);
    NSString *message=saveFeedbackTitle(editing,item[@"type"]);
    // A repeat can land in another month or outside a fixed snapshot. The
    // day tab can always focus the new id without changing the old filter.
    if(repeating&&list&&!revealRepeatedRow(list,saving))list=nil;
    if(list)Day=undoDay;
    finishEntry(list,saving[@"id"],^{
        presentResult(message,priorBook,savedBook,undoDay,list,selections.count?@"撤销记账和取回":@"撤销上笔",saving);
    });
}
@end
static void openEntry(UIViewController *vc,NSDictionary *record){
    [saveConfirmation expire];
    Entry *entry=[Entry new];entry->item=[record mutableCopy];entry->editing=record!=nil;
    showSheet(vc,entry);
}
static void openCycleRepayment(UIViewController *vc,NSString *recipient,NSDictionary *bill){
    if(vc.presentedViewController)return;
    if(!recipient.length||accountRemoved(recipient)||!creditType(accountKind(recipient))){
        notice(vc,@"账户已变化",@"请重新打开信用账户。");return;
    }
    [saveConfirmation expire];
    Entry *entry=[Entry new];entry->item=newRow();
    entry->repaySuggestion=suggestRepayment(entry->item,recipient,bill);
    if(!currentRepaymentSuggestion(entry->repaySuggestion,entry->item)){
        notice(vc,@"账期已更新",@"请重新打开账户核对当前应还。");return;
    }
    showSheet(vc,entry);
}
@protocol RZRecordClosing
- (void)returnFromDetail;
@end
// A potentially large JSON snapshot is prepared and checked outside the
// animation thread. Only an unchanged book can promote it to its next slot.
extern int rename(const char *,const char *);
static void stageTrashRecord(NSDictionary *base,NSDictionary *record,void (^finish)(BOOL)){
    static NSOperationQueue *writer;
    if(!writer){writer=[NSOperationQueue new];writer.maxConcurrentOperationCount=1;}
    NSURL *folder=activeLedgerDirectory();
    NSURL *stage=[folder URLByAppendingPathComponent:F(@".trash-%@",[[NSUUID UUID] UUIDString])];
    BOOL demo=Demo;
    [writer addOperationWithBlock:^{@autoreleasepool{
        NSDictionary *patch=trashPatch(base,record),*next=preparedLedger(base,patch,NO);
        NSData *data=next&&!demo?[NSJSONSerialization dataWithJSONObject:next options:0 error:0]:nil;
        BOOL ready=next&&(demo||(stage&&[data writeToURL:stage atomically:YES]&&
            [data isEqualToData:[NSData dataWithContentsOfURL:stage]]));
        NSArray *rows=next[@"rows"];
        NSDictionary *summary=ready?profileRows(rows):nil;
        NSDictionary *index=ready?buildAccountIndex(rows):nil;
        NSDictionary *reserves=ready?buildSavingsIndex(rows):nil;
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            BOOL current=ready&&Book==base&&!ReadError&&demo==Demo&&
                (demo||[folder isEqual:activeLedgerDirectory()]);
            if(current&&!demo){
                NSURL *target=slotIn(folder,N(next[@"revision"]));
                current=rename([stage.path fileSystemRepresentation],[target.path fileSystemRepresentation])==0;
            }
            if(current){
                cachedCatalog=summary;catalogRows=rows;cachedAccounts=index;accountRows=rows;
                cachedSavings=reserves;savingsRows=rows;
                publishPreparedLedger(next,patch,NO);
            }else if(stage&&!demo)[[NSFileManager defaultManager] removeItemAtURL:stage error:0];
            finish(current);
        }];
    }}];
}
@interface Detail:LedgerScreen{
@public NSDictionary *record;
    UIView *mark,*metaPanel;
    UILabel *nameLabel,*priceLabel;
    BOOL claimChanged,deleting;
}
@property(weak) id<RZRecordClosing> flightOwner;
@property(weak) LedgerScreen *originPage;
@end
@implementation Detail
- (BOOL)canSwipeBack{return !deleting&&!self.flightOwner&&[super canSwipeBack];}
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"账单详情";
    if(self.flightOwner)self.navigationItem.leftBarButtonItem=navButton(@"chevron.left",self,@selector(close));
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"编辑" style:0 target:self action:@selector(edit)];
}
- (void)close{if(self.flightOwner)[self.flightOwner returnFromDetail];else [super close];}
- (void)draw{
    double y=top+RZSpaceXL;
    mark=tile(scroll,(width-56)/2,y,56,categoryOf(record));
    nameLabel=label(scroll,box(RZInset,y+67,width-2*RZInset,26),displayRowLabel(record),18,.4,INK,1);
    priceLabel=amountLabel(scroll,box(RZSpaceL,y+95,width-2*RZSpaceL,48),money(CENTS(record)),RZTypeHero,RZHeavy,rowColor(record),1);
    double fieldY=y+165;
    metaPanel=block(scroll,box(0,fieldY,width,1),CLEAR,0);y=0;
    NSDictionary *meta=record[@"extra"];
    long totalRefund=refundedAmount(record);
    BOOL canRefund=EQ(record[@"type"],@"支出")&&CENTS(record)>totalRefund;
    double actionW=canRefund?(width-2*RZInset-RZSpaceM)*.5:width-2*RZInset;
    UIButton *again=button(metaPanel,box(RZInset,y,actionW,46),@"再记一笔",ORANGE,16,self,@selector(repeatEntry),0);
    again.backgroundColor=selectionTint();roundView(again,RZRadiusItem);
    if(canRefund){
        UIButton *refund=button(metaPanel,box(width-RZInset-actionW,y,actionW,46),@"记录退款",ORANGE,16,self,@selector(refund),0);
        refund.backgroundColor=selectionTint();roundView(refund,RZRadiusItem);
    }
    y+=58;
    NSMutableArray *values=[NSMutableArray array];
    if(EQ(record[@"type"],@"支出")){
        BOOL pending=pendingReimbursement(record);
        NSString *title=pending?@"已标记待报销 · 取消标记":@"标记为待报销";
        UIButton *control=button(metaPanel,box(RZInset,y,width-2*RZInset,46),title,pending?ORANGE:INK,15,self,@selector(toggleClaim),0);
        selectionStyle(control,pending,PAPER,RZRadiusItem);y+=58;
    }
    [values addObject:@[@"时间",record[@"date"]]];
    [values addObject:@[@"类型",record[@"type"]]];
    if(record[@"fxRate"]){
        [values addObject:@[@"原币实付",F(@"%@ %@",record[@"currency"],cardDigits(N(record[@"originalAmount"])))]];
        [values addObject:@[@"锁定汇率",F(@"1 %@ = %@ CNY",record[@"currency"],fxText(record[@"fxRate"]))]];
    }
    if(reserveChange(record))[values addObject:@[@"存款方式",reserveChange(record)>0?@"原账户留存":@"释放留存"]];
    if(text(record[@"category"]).length)[values addObject:@[@"一级分类",rowCategoryTitle(record,NO)]];
    if(text(record[@"sub"]).length)[values addObject:@[@"二级分类",rowCategoryTitle(record,YES)]];
    BOOL repay=EQ(record[@"type"],@"还款");
    [values addObject:@[repay?@"付款账户":moveRow(record)?@"转出账户":@"账户",text(record[@"from"]).length?accountDisplay(record[@"from"]):@"未指定账户"]];
    if(text(record[@"to"]).length)[values addObject:@[repay?@"还款至":@"转入账户",accountDisplay(record[@"to"])]];
    if(N(record[@"coupon"])){
        [values addObject:@[@"优惠前",money(CENTS(record)+N(record[@"coupon"]))]];
        [values addObject:@[@"优惠券",money(N(record[@"coupon"]))]];
        [values addObject:@[@"实付",money(CENTS(record))]];
    }
    if(N(record[@"fee"]))[values addObject:@[@"手续费",money(N(record[@"fee"]))]];
    if(totalRefund){
        [values addObject:@[totalRefund==CENTS(record)?@"已全额退回":@"已部分退回",money(totalRefund)]];
        [values addObject:@[@"净支出",money(CENTS(record)-totalRefund)]];
    }
    if(text(record[@"note"]).length)[values addObject:@[@"备注",record[@"note"]]];
    if(text(record[@"flag"]).length)[values addObject:@[@"账单标记",record[@"flag"]]];
    if(text(record[@"tags"]).length)[values addObject:@[@"标签",record[@"tags"]]];
    for(NSString *k in @[@"账本",@"币种",@"记账者",@"已报销"])if(text(meta[k]).length)[values addObject:@[k,meta[k]]];
    if(EQ(record[@"origin"],@"qianji")){
        [values addObject:@[@"来源",record[@"edited"]?@"钱迹 · 本机已编辑":@"钱迹导入"]];
    }else [values addObject:@[@"来源",record[@"sent"]?F(@"%@ · 已回导",appDisplayName()):appDisplayName()]];
    UIView *card=block(metaPanel,box(RZInset,y,width-2*RZInset,1),PAPER,RZRadiusCard);
    double yy=0;
    for(NSArray *pair in values){
        if(yy)separator(card,15,yy);
        NSString *v=pair[1];
        double valueW=W(card)-101-RZSpaceL;
        UILabel *detail=label(card,box(101,yy+5,valueW,38),v,15,.19,INK,2);
        detail.numberOfLines=0;detail.adjustsFontSizeToFitWidth=NO;detail.lineBreakMode=0;
        double h=hi(48,20+[detail sizeThatFits:(CGSize){valueW,1.e7}].height);
        label(card,box(16,yy,84,h),pair[0],15,.1,MUTED,0);
        detail.frame=box(101,yy+5,valueW,h-10);yy+=h;
    }
    card.frame=box(RZInset,y,width-2*RZInset,yy);y+=yy+15;
    NSArray *photos=arrayOrEmpty(record[@"receiptPhotos"]);
    if(photos.count){
        double side=(width-2*RZInset-2*RZSpaceM)/3;
        for(long i=0;i<photos.count;i++){
            photoThumb(metaPanel,box(RZInset+i%3*(side+RZSpaceM),y+i/3*(side+RZSpaceM),side,side),photos[i],self,@selector(inspectPhoto:),i);
        }
        y+=((photos.count+2)/3)*(side+RZSpaceM)+5;
    }
    NSDictionary *original=catalog()[@"byId"][record[@"ref"]];
    NSArray *links=original?@[original]:catalog()[@"refunded"][record[@"id"]];
    for(NSDictionary *r in links){
        NSString *caption=F(@"%@   %@   %@",original?@"查看原支出":@"关联退款",prefix(r[@"date"],10),money(CENTS(r)));
        UIButton *link=chevronButton(metaPanel,box(RZInset,y,width-2*RZInset,51),caption,@"chevron.right",INK,15,self,@selector(linked:),0);
        link.accessibilityLabel=r[@"id"];surfaceStyle(link,RZRadiusItem);y+=61;
    }
    UIButton *b=button(metaPanel,box(RZInset,y,width-2*RZInset,52),@"删除账单",semantic(RZNegative),17,self,@selector(askDelete),0);surfaceStyle(b,RZRadiusItem);
    metaPanel.frame=box(0,fieldY,width,y+60);
    [self finish:fieldY+y+60];
}
- (void)inspectPhoto:(UIButton *)b{
    NSArray *photos=arrayOrEmpty(record[@"receiptPhotos"]);
    if(b.tag>=0&&b.tag<photos.count)showLedgerPhoto(self,photos[b.tag]);
}
- (void)toggleClaim{
    if(!setReimbursement(record,!pendingReimbursement(record))){notice(self,@"未能保存标记",ReadError?:@"请核对原账单。");return;}
    claimChanged=YES;
    [self reload];feedback();
}
- (void)viewDidDisappear:(BOOL)animated{
    [super viewDidDisappear:animated];
    if(!claimChanged)return;
    // Preserve the source row until the return transition has finished.
    claimChanged=NO;
    if(self.originPage)[self.originPage claimsChanged];else refreshPage();
}
- (void)linked:(UIButton *)sender{
    NSDictionary *r=catalog()[@"byId"][sender.accessibilityLabel];if(r)openDetail(self,r);
}
- (void)refund{
    Entry *e=[Entry new];NSMutableDictionary *r=newRow();
    r[@"type"]=@"退款";r[@"ref"]=record[@"id"];r[@"amount"]=@(CENTS(record)-refundedAmount(record));
    if(record[@"fxRate"]&&!refundedAmount(record)){
        for(NSString *key in @[@"currency",@"originalAmount",@"fxRate"])r[key]=record[key];
    }
    for(NSString *k in @[@"category",@"sub",@"from",@"flag"])r[k]=record[k];
    if(accountRemoved(r[@"from"]))r[@"from"]=@"";
    e->item=r;showSheet(self,e);
}
- (void)repeatEntry{
    if(deleting||self.presentedViewController)return;
    [saveConfirmation expire];
    Entry *entry=[Entry new];entry->item=repeatEntryDraft(record);entry->repeating=YES;
    showSheet(self,entry);
}
- (void)edit{openEntry(self,record);}
- (void)askDelete{
    if(deleting)return;
    NSString *error=trashProblem(record);
    if(error){notice(self,@"暂时不能删除",error);return;}
    [HapticsManager send:RZWarning];
    UIAlertController *ask=[UIAlertController alertControllerWithTitle:@"移入回收站？" message:@"本笔账单将从余额与统计中移除，可在设置的账单回收站中恢复，保留 30 天。" preferredStyle:0];
    [ask addAction:[UIAlertAction actionWithTitle:@"移入回收站" style:2 handler:^(UIAlertAction *a){
        if(self->deleting)return;
        NSString *problem=trashProblem(self->record);
        if(problem){notice(self,@"未能移入回收站",problem);return;}
        NSDictionary *err=shortfall(self->record,nil);
        if(err){warnBalance(self,err,nil,Hidden,nil,nil);return;}
        NSDictionary *prior=Book;NSString *day=Day;
        UIViewController *host=self.navigationController?:self;
        BOOL locked=host.modalInPresentation;
        self->deleting=YES;host.modalInPresentation=YES;host.view.userInteractionEnabled=NO;
        self.title=@"正在移入回收站…";
        stageTrashRecord(prior,self->record,^(BOOL ok){
            self->deleting=NO;host.modalInPresentation=locked;host.view.userInteractionEnabled=YES;
            if(!ok){
                self.title=@"账单详情";
                notice(self,@"未能移入回收站",ReadError?:(Book!=prior?@"账本已变化，请重新打开账单。":@"原账单仍在，请检查本机空间。"));
                return;
            }
            NSDictionary *saved=Book;
            self->claimChanged=NO;impact();
            LedgerScreen *list=presentedLedgerList();
            finishEntry(list,nil,^{
                if(saved==Book)showSaveConfirmation(@"账单已移入回收站",prior,saved,day,list,@"撤销删除");
                else showResult(@"账单已移入回收站");
            });
        });
    }]];
    [ask addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];[self presentViewController:ask animated:easeOn() completion:nil];
}
@end
static void openDetail(UIViewController *vc,NSDictionary *record){
    Detail *d=[Detail new];d->record=record;
    if([vc isKindOfClass:[LedgerScreen class]])d.originPage=(LedgerScreen *)vc;
    showSheet(vc,d);
}
#import "RecordFlight.h"
