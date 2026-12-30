#pragma once
#import "Entry.h"
#import "Report.h"
#import "Wallet.h"
#import "SearchIndex.h"

// The full ledger may contain thousands of records. Keep only the visible
// table cells in memory instead of constructing progressively larger view trees.
@interface RZRecordCell:UITableViewCell
@property(strong) RowButton *recordButton;
@end
@implementation RZRecordCell @end
@interface LedgerList:LedgerScreen <UISearchBarDelegate,UITableViewDataSource>{
@public NSArray *records;
    BOOL searchOnOpen;
    NSString *trendParent,*trendChild,*trendPeriod;
    BOOL trendIncome,fromTrend;
    NSArray *sourceRows;
    NSMutableSet *scopeIDs;
    BOOL (^includeRow)(NSDictionary *);
    NSString *focusID;
    NSArray *filtered;
    NSOperationQueue *searchQueue;
    RZSearchIndex *index;
    NSInteger queryID;
    RZSearchSummary summary;
    BOOL searching;
    UIView *placeholder;
    UISearchBar *searchBox;
    UITableView *table;
    NSLayoutConstraint *keyboardLimit;
    UILabel *countLabel,*totalTitle,*totalValue;
}
- (void)search:(NSString *)query offset:(double)offset;
@end
@implementation LedgerList
- (void)viewDidLoad{
    [super viewDidLoad];
    sourceRows=ROWS;
    if(!trendParent&&!includeRow&&records!=sourceRows){
        // Other drill-downs retain their original membership across an
        // edit, a move to Trash and the five-second undo.
        scopeIDs=[NSMutableSet new];
        for(NSDictionary *r in records)[scopeIDs addObject:r[@"id"]];
    }
    if(trendParent.length&&!fromTrend){
        self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"趋势" style:0 target:self action:@selector(trends)];
        self.navigationItem.rightBarButtonItem.accessibilityLabel=@"分类收支趋势";
    }
    searchBox=[UISearchBar new];searchBox.delegate=self;searchBox.placeholder=@"分类、备注、账户、日期、金额或 ID";searchBox.searchBarStyle=2;
    [self.view addSubview:searchBox];
    countLabel=label(self.view,box(0,0,0,0),@"",14,.12,MUTED,0);
    totalTitle=label(self.view,box(0,0,0,0),@"",RZTypeNote,RZRegular,MUTED,2);
    totalValue=amountLabel(self.view,box(0,0,0,0),@"",RZTypeLead,RZSemibold,INK,2);
    table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];
    table.rowHeight=table.estimatedRowHeight=RZRecordRow;table.separatorStyle=0;
    table.keyboardDismissMode=1;boundScroll(table);
    surfaceStyle(table,RZRadiusCard);table.clipsToBounds=YES;
    table.dataSource=self;[self.view addSubview:table];scroll.hidden=YES;
    keyboardLimit=anchorSearchTable(table,self.view,RZInset,94,10);
    if(returnHandler)[table.panGestureRecognizer requireGestureRecognizerToFail:returnHandler->pan];
    filtered=records;
    searchQueue=[NSOperationQueue new];searchQueue.maxConcurrentOperationCount=1;
}
- (void)dealloc{[searchQueue cancelAllOperations];}
- (void)trends{
    [searchBox resignFirstResponder];
    openCategoryTrend(self,trendParent,trendChild,trendIncome,trendPeriod,searchBox.text);
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(searchOnOpen){searchOnOpen=NO;[searchBox becomeFirstResponder];}
}
- (void)showSearchSummary{
    BOOL claims=EQ(searchBox.text,@"待报销");
    BOOL show=!searching&&searchBox.text.length&&filtered.count;
    countLabel.text=searching?@"正在搜索…":F(@"%@ %lu 笔",claims?@"待报销":@"共",(unsigned long)filtered.count);
    totalTitle.hidden=totalValue.hidden=!show;
    if(!show){
        totalTitle.text=totalValue.text=nil;
        countLabel.frame=box(RZInset,top+59,width-2*RZInset,26);return;
    }
    BOOL income=!claims&&!summary.hasExpense&&summary.flow.in>0;
    totalTitle.text=claims?@"合计":income?@"总收入":@"总支出";
    totalValue.text=money(claims?summary.pending:income?summary.flow.in:summary.flow.out);
    totalValue.textColor=claims||Hidden?INK:receiptTint(income);
    RZSearchColumns c=searchColumns(width,[totalValue sizeThatFits:(CGSize){1200,26}].width);
    countLabel.frame=box(RZInset,top+59,c.count,26);
    totalTitle.frame=box(c.captionX,top+59,44,26);
    totalValue.frame=box(c.valueX,top+59,c.valueWidth,26);
}
- (void)refreshPlaceholder{
    [placeholder removeFromSuperview];placeholder=nil;
    if(!searching&&!filtered.count){
        BOOL query=searchBox.text.length>0;
        placeholder=block(self.view,box(RZInset,top+94,width-2*RZInset,searchEmptyHeight(table)),CLEAR,0);
        emptyState(placeholder,placeholder.bounds,query?@"magnifyingglass":@"doc.text",query?@"没有找到匹配的账单":@"这里还没有账单",
            query?@"试试更短的关键词，或改用日期、账户搜索":@"记账时可以选择日期与账户",query?@"清除搜索":@"记一笔",
            self,query?@selector(clearSearch):@selector(startEntry));
    }
}
- (void)draw{
    searchBox.frame=box(10,top+4,width-20,53);
    if(sourceRows!=ROWS||(index&&![index matches:Book])){
        [self search:searchBox.text offset:table.contentOffset.y];return;
    }
    [self showSearchSummary];[self refreshPlaceholder];
    [table reloadData];
}
- (void)layoutPageForWidthChange:(BOOL)newWidth{
    if(newWidth){[UIView performWithoutAnimation:^{[self reload];}];return;}
    if(searchBox.frame.origin.y!=top+4){
        searchBox.frame=box(10,top+4,width-20,53);
        [self showSearchSummary];
    }
}
- (void)viewDidLayoutSubviews{
    [super viewDidLayoutSubviews];
    if(placeholder&&(H(placeholder)!=searchEmptyHeight(table)||placeholder.frame.origin.y!=table.frame.origin.y))
        [self refreshPlaceholder];
}
- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section{
    return filtered.count;
}
- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path{
    RZRecordCell *cell=(RZRecordCell *)[view dequeueReusableCellWithIdentifier:@"record"];
    if(!cell){
        cell=[[RZRecordCell alloc]initWithStyle:0 reuseIdentifier:@"record"];
        cell.selectionStyle=0;cell.backgroundColor=PAPER;
    }
    if(!cell.recordButton||W(cell.recordButton)!=W(view)){
        [UIView performWithoutAnimation:^{
            [cell.recordButton.superview removeFromSuperview];
            UIView *row=block(cell.contentView,box(0,0,W(view),RZRecordRow),CLEAR,0);
            cell.recordButton=[self newRecordButton:row offset:0];
        }];
    }
    if((NSUInteger)path.row<filtered.count)[self bindRecord:filtered[path.row] button:cell.recordButton split:path.row>0];
    return cell;
}
- (void)openRow:(RowButton *)sender{
    // The old cells remain scrollable during a query. Do not launch a
    // transition from one the new result may recycle beneath the sheet.
    if(!searching){
        [searchBox resignFirstResponder];
        [super openRow:sender];
    }
}
- (void)positionResults:(double)offset{
    [table layoutIfNeeded];
    if(focusID){
        NSUInteger row=0;
        for(NSDictionary *record in filtered){
            if(EQ(record[@"id"],focusID)){offset=row*RZRecordRow;break;}
            row++;
        }
        focusID=nil;
    }
    placeScroll(table,offset);
}
- (void)search:(NSString *)query offset:(double)offset{
    NSInteger request=++queryID;
    [searchQueue cancelAllOperations];
    [placeholder removeFromSuperview];placeholder=nil;
    if(sourceRows!=ROWS){
        sourceRows=ROWS;
        if(trendParent)records=categoryListRows(sourceRows,trendParent,trendChild,trendIncome,trendPeriod);
        else if(includeRow)records=filteredListRows(sourceRows,includeRow);
        else if(scopeIDs){
            NSMutableArray *latest=[NSMutableArray new];
            for(NSDictionary *r in sourceRows)if([scopeIDs containsObject:r[@"id"]])[latest addObject:r];
            records=latest;
        }else records=sourceRows;
    }
    if(index&&![index matches:Book])index=nil;
    if(!query.length){
        searching=NO;summary=(RZSearchSummary){0};filtered=records;[self draw];[self positionResults:offset];return;
    }
    if(!index)index=[[RZSearchIndex alloc]initWithRows:records book:Book];
    searching=YES;[self showSearchSummary];
    __weak LedgerList *owner=self;
    RZSearchIndex *snapshot=index;
    [searchQueue addOperationWithBlock:^{
        RZSearchSummary totals;
        NSArray *results=[snapshot results:query summary:&totals];
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            LedgerList *page=owner;
            if(!page||request!=page->queryID)return;
            if(![snapshot matches:Book]){[page search:query offset:offset];return;}
            page->filtered=results;page->summary=totals;page->searching=NO;
            [page draw];[page positionResults:offset];
        }];
    }];
}
- (void)searchBarTextDidBeginEditing:(UISearchBar *)bar{keyboardLimit.active=YES;}
- (void)searchBarTextDidEndEditing:(UISearchBar *)bar{keyboardLimit.active=NO;}
- (void)searchBar:(UISearchBar *)bar textDidChange:(NSString *)s{[self search:[s copy] offset:0];}
- (void)clearSearch{searchBox.text=@"";[self search:@"" offset:0];}
- (void)claimsChanged{[self search:searchBox.text offset:table.contentOffset.y];}
- (void)searchBarSearchButtonClicked:(UISearchBar *)s{[s resignFirstResponder];}
@end
static LedgerScreen *presentedLedgerList(void){
    return (LedgerScreen *)activeRecordList([LedgerList class],[RZAppliedList class]);
}
static BOOL revealRepeatedRow(LedgerScreen *list,NSDictionary *record){
    if(![list isKindOfClass:[LedgerList class]])return NO;
    LedgerList *page=(LedgerList *)list;
    if(page->scopeIDs||(page->includeRow&&!page->includeRow(record)))return NO;
    if(page->trendParent&&!categoryListRows(@[record],page->trendParent,page->trendChild,page->trendIncome,page->trendPeriod).count)return NO;
    NSString *query=page->searchBox.text;
    if(query.length){
        RZSearchSummary summary;
        RZSearchIndex *single=[[RZSearchIndex alloc]initWithRows:@[record] book:Book];
        if(![single results:query summary:&summary].count)return NO;
    }
    page->focusID=record[@"id"];return YES;
}
static void openFilteredList(UIViewController *vc,NSArray *list,NSString *title,BOOL (^include)(NSDictionary *)){
    LedgerList *l=[LedgerList new];l->records=list;l->includeRow=[include copy];l.title=title;pushPage(vc,l);
}
static void openList(UIViewController *vc,NSArray *list,NSString *title){
    openFilteredList(vc,list,title,nil);
}
static void openCategoryList(UIViewController *vc,NSArray *rows,NSString *title,NSString *parent,
                             NSString *sub,BOOL income,NSString *period){
    LedgerList *page=[LedgerList new];page->records=rows;page.title=title;
    page->fromTrend=[vc isKindOfClass:[RZCategoryTrend class]];
    page->trendParent=parent;page->trendChild=sub;page->trendIncome=income;page->trendPeriod=period;
    pushPage(vc,page);
}
static void searchLedger(UIViewController *vc){
    LedgerList *l=[LedgerList new];l->records=ROWS;l.title=@"搜索账单";l->searchOnOpen=YES;pushPage(vc,l);
}
@interface DayPicker:LedgerScreen{UIDatePicker *picker;}
@property(weak) LedgerScreen *source;
@end
@implementation DayPicker
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"选择日期";self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"完成" style:2 target:self action:@selector(done)];
    picker=[UIDatePicker new];picker.datePickerMode=1;picker.preferredDatePickerStyle=3;picker.locale=[NSLocale localeWithLocaleIdentifier:@"zh_CN"];picker.date=toDate([self.source pickerDate])?:[NSDate date];
}
- (void)draw{picker.frame=box(12,top+RZSpaceM,width-24,396);[scroll addSubview:picker];button(scroll,box(RZInset,top+415,width-2*RZInset,52),@"回到今天",ORANGE,RZTypeBody,self,@selector(todayAction),0);[self finish:top+467];}
- (void)done{[self.source applyPickedDate:dateOf(picker.date)];dismissToRoot();}
- (void)todayAction{[self.source applyPickedDate:today()];dismissToRoot();}
@end
static void selectDay(LedgerScreen *vc){
    DayPicker *sheet=[DayPicker new];sheet.source=vc;presentSheet(vc,sheet,RZCalendarSheet);
}
static void budgetPrompt(UIViewController *vc){
    inputText(vc,@"月度预算（元）",N(Book[@"budget"])?decimal(N(Book[@"budget"])):@"",YES,^(NSString *s){
        long n=s.length?parseAmount(s):0;
        if(n<0||!commit(@{@"budget":@(n)})){notice(vc,@"没有保存预算",ReadError?:@"请输入有效金额。");return;}
        refreshPage();if([vc isKindOfClass:[LedgerScreen class]])[(LedgerScreen *)vc reload];
        showResult(n?@"月度预算已保存":@"月度预算已清除");
    });
}
#import "TrashSheet.h"
#import "BookSwitcher.h"
static void openCloudPanel(UIViewController *owner);
static char volumeObservation;
@interface RZWidgetStatus:LedgerScreen @end
@implementation RZWidgetStatus
- (void)viewDidLoad{[super viewDidLoad];self.title=@"小组件";}
- (void)draw{
    double w=width-2*RZInset,y=top+RZSpaceL;
    UIView *card=block(scroll,box(RZInset,y,w,RZFormRow),PAPER,RZRadiusCard);
    glyph(card,box(RZSpaceM,0,36,RZFormRow),@"square.grid.2x2",RZTypeAmount,ORANGE);
    label(card,box(56,0,w-56-RZSpaceL,RZFormRow),widgetInstallStatus(),RZTypeLead,RZSemibold,INK,0);
    y+=RZFormRow+RZSpaceL;
    UILabel *help=label(scroll,box(RZInset,y,w,1),widgetInstructions(),RZTypeValue,RZRegular,MUTED,0);
    help.numberOfLines=0;help.adjustsFontSizeToFitWidth=NO;
    double h=[help sizeThatFits:(CGSize){w,4096}].height;
    help.frame=box(RZInset,y,w,h);[self finish:y+h];
}
@end

@interface RZRemovedAccounts:RZChooser @end
@implementation RZRemovedAccounts
- (void)viewDidLoad{
    account=YES;names=removedAccounts();chosen=@"";
    [super viewDidLoad];self.title=@"已删除账户";
}
- (void)refreshAccounts{
    names=removedAccounts();refreshPage();
    if(!names.count){[self close];return;}
    [self searchBar:search textDidChange:search.text];
}
- (void)use:(UIButton *)sender{
    NSString *key=sender.accessibilityLabel;
    if(![removedAccounts() containsObject:key]){[self refreshAccounts];return;}
    [search resignFirstResponder];
    NSString *name=accountDisplay(key),*next=restoredTitle(key);
    NSString *note=EQ(name,next)?F(@"历史账单 %lu 笔",rowsForAccount(key).count):
        F(@"已有同名账户，恢复后将命名为「%@」。",next);
    UIAlertController *menu=[UIAlertController alertControllerWithTitle:name message:note preferredStyle:0];
    NSDictionary *selected=Book;
    [menu addAction:[UIAlertAction actionWithTitle:@"恢复账户" style:0 handler:^(UIAlertAction *action){
        if(selected==Book&&setAccountRemoved(key,NO)){[self refreshAccounts];feedback();showResult(@"账户已恢复");}
        else notice(self,@"未能恢复",ReadError?:@"账户已变化，请重新选择。");
    }]];
    [menu addAction:[UIAlertAction actionWithTitle:@"永久删除" style:2 handler:^(UIAlertAction *action){
        UIAlertController *ask=[UIAlertController alertControllerWithTitle:F(@"永久删除「%@」？",name)
            message:@"该账户、余额、卡面和关联的自动存钱计划将无法恢复。历史账单会保留，同名账户不受影响。" preferredStyle:1];
        [ask addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
        [ask addAction:[UIAlertAction actionWithTitle:@"永久删除" style:2 handler:^(UIAlertAction *yes){
            if(selected==Book&&purgeRemovedAccount(key)){
                [self refreshAccounts];feedback();showResult(@"账户已永久删除");
            }else notice(self,@"未能永久删除",ReadError?:@"请核对账户和留存金额，再重新选择。");
        }]];
        [self presentViewController:ask animated:easeOn() completion:nil];
    }]];
    [menu addAction:[UIAlertAction actionWithTitle:@"取消" style:1 handler:nil]];
    [self presentViewController:menu animated:easeOn() completion:nil];
}
@end

@interface LedgerSettings:LedgerScreen {
    BOOL colorsExpanded,showCues,observingVolume,draggingVolume,hasPreview;
    RZCue selectedCue;
    RZPlayResult previewResult;
    UIButton *samples[RZCueCount];
    UILabel *volumeText,*routeText,*cueStatus;
    UISlider *volumeSlider;
}
@end
@implementation LedgerSettings
- (void)viewDidLoad{[super viewDidLoad];self.title=@"设置";}
- (void)viewWillAppear:(BOOL)animated{
    if(effectsEnabled())prepareCues();
    [super viewWillAppear:animated];
}
- (void)warmSample{preparePreviewCues();}
- (void)refreshAudioInfo{
    routeText.text=soundRoute();
    NSString *message=@"音效跟随手机静音模式。";
    if(Demo)message=@"演示账本不播放音效。";
    else if(!soundPercent())message=cueMessage(RZVolumeZero,selectedCue);
    else if(hasPreview)message=cueMessage(previewResult,selectedCue);
    else if([AVAudioSession sharedInstance].outputVolume<=0)message=@"媒体音量为 0，请用手机音量键调高。";
    else if(!effectsEnabled())message=@"自动音效已关闭，仍可手动试听。";
    cueStatus.text=message;
}
- (void)audioChanged:(id)notification{
    [[NSOperationQueue mainQueue] addOperationWithBlock:^{
        if(self->observingVolume)[self refreshAudioInfo];
    }];
}
- (void)observeValueForKeyPath:(NSString *)key ofObject:(id)object change:(NSDictionary *)change context:(void *)context{
    if(context==&volumeObservation)[self audioChanged:nil];
    else [super observeValueForKeyPath:key ofObject:object change:change context:context];
}
- (void)viewDidAppear:(BOOL)animated{
    [super viewDidAppear:animated];
    if(observingVolume)return;
    observingVolume=YES;
    [[AVAudioSession sharedInstance] addObserver:self forKeyPath:@"outputVolume" options:0 context:&volumeObservation];
    for(NSString *event in @[AVAudioSessionRouteChangeNotification,UIApplicationDidBecomeActiveNotification])
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(audioChanged:) name:event object:nil];
    [self refreshAudioInfo];
}
- (void)viewDidDisappear:(BOOL)animated{
    [super viewDidDisappear:animated];
    if(!observingVolume)return;
    observingVolume=NO;
    [[AVAudioSession sharedInstance] removeObserver:self forKeyPath:@"outputVolume" context:&volumeObservation];
    for(NSString *event in @[AVAudioSessionRouteChangeNotification,UIApplicationDidBecomeActiveNotification])
        [[NSNotificationCenter defaultCenter] removeObserver:self name:event object:nil];
    if(!effectsEnabled())stopCues();
}
- (void)markSample{
    for(int i=0;i<RZCueCount;i++){
        BOOL active=i==selectedCue;
        UIButton *b=samples[i];
        selectionStyle(b,active,alpha(MUTED,.075),RZRadiusControl);
        b.tintColor=active?ORANGE:MUTED;
        b.accessibilityLabel=F(@"试听%@%@",cueTitle(i),active?@"，已选择":@"");
    }
}
- (void)previewSound{
    hasPreview=NO;
    __weak LedgerSettings *owner=self;
    requestCue(selectedCue,^(RZPlayResult result){
        LedgerSettings *page=owner;if(!page)return;
        page->hasPreview=YES;page->previewResult=result;[page refreshAudioInfo];
    });
    [self refreshAudioInfo];
}
- (void)sample:(UIButton *)b{
    selectedCue=(RZCue)b.tag;[self previewSound];[self markSample];
}
- (void)toggleSamples{
    showCues=!showCues;hasPreview=NO;
    if(showCues){preparePreviewCues();[self previewSound];}
    [self reload];
    if(!showCues)return;
    double end=cueStatus.superview.frame.origin.y+H(cueStatus.superview)+bottom+14;
    double y=lo(scrollLimit(scroll),hi(scroll.contentOffset.y,end-height));
    [scroll setContentOffset:(CGPoint){0,y} animated:easeOn()];
}
- (void)beginVolume{draggingVolume=YES;if(showCues||effectsEnabled())preparePreviewCues();}
- (void)resetVolume{
    draggingVolume=NO;
    volumeSlider.value=soundPercent()/100.f;
    volumeText.text=F(@"%ld%%",(long)soundPercent());
}
- (void)saveVolume:(UISlider *)slider{
    draggingVolume=NO;
    NSInteger value=(NSInteger)round(slider.value*100);
    if(!saveSoundPercent(value)){
        [self resetVolume];notice(self,@"音量没有保存",ReadError?:@"请稍后重试。");return;
    }
    generation=Generation;[self resetVolume];
    if(!value)stopCues();
    if(showCues||effectsEnabled())[self previewSound];
    else{hasPreview=NO;[self refreshAudioInfo];}
}
- (void)readVolume:(UISlider *)slider{
    long value=(long)round(slider.value*100);
    volumeText.text=F(@"%ld%%",value);
    // VoiceOver increments have no touch-up event.
    if(!draggingVolume&&!slider.tracking&&value!=soundPercent())[self saveVolume:slider];
}
- (double)soundPanel:(double)y{
    double w=width-2*RZInset,h=showCues?296:181;
    UIView *card=block(scroll,box(RZInset,y,w,h),PAPER,RZRadiusCard);
    label(card,box(16,0,w-182,56),@"操作音效",16,.19,INK,0);
    UIButton *listen=button(card,box(w-158,6,80,44),showCues?@"收起试听":@"试听",ORANGE,15,self,@selector(toggleSamples),0);
    if(!showCues)[listen addTarget:self action:@selector(warmSample) forControlEvents:1<<0];
    listen.backgroundColor=selectionTint();roundView(listen,RZRadiusControl);
    UISwitch *sw=[UISwitch new];sw.frame=box(w-66,13,51,31);sw.tag=4;
    sw.accessibilityLabel=@"操作音效";sw.on=effectsEnabled();sw.onTintColor=ORANGE;
    [sw addTarget:self action:@selector(toggle:) forControlEvents:changedEvent];[card addSubview:sw];
    separator(card,16,56);
    label(card,box(16,60,66,48),@"音量",15,.18,INK,0);
    volumeText=label(card,box(w-67,60,51,48),@"",15,.32,ORANGE,2);
    volumeSlider=[UISlider new];volumeSlider.frame=box(62,62,w-137,44);
    volumeSlider.accessibilityLabel=@"操作音效音量";volumeSlider.continuous=YES;
    volumeSlider.minimumTrackTintColor=ORANGE;volumeSlider.maximumTrackTintColor=alpha(MUTED,.2);
    [self resetVolume];
    [volumeSlider addTarget:self action:@selector(beginVolume) forControlEvents:1];
    [volumeSlider addTarget:self action:@selector(readVolume:) forControlEvents:changedEvent];
    [volumeSlider addTarget:self action:@selector(saveVolume:) forControlEvents:tapEvent|128];
    [volumeSlider addTarget:self action:@selector(resetVolume) forControlEvents:256];
    [card addSubview:volumeSlider];
    double cell=(w-40)*.5;
    for(int i=0;i<RZCueCount;i++){
        samples[i]=nil;if(!showCues)continue;
        UIButton *b=tap(card,box(16+(i%2)*(cell+8),111+(i/2)*55,cell,47),cueTitle(i),self,@selector(sample:),i);
        [b addTarget:self action:@selector(warmSample) forControlEvents:1<<0];
        samples[i]=b;roundView(b,RZRadiusControl);
        glyph(b,box(9,0,25,47),@"play.fill",14,nil);
        label(b,box(36,0,cell-42,47),cueTitle(i),15,.23,INK,0);
    }
    if(showCues)[self markSample];
    routeText=label(card,box(16,h-69,w-32,25),@"",14,.23,INK,0);
    cueStatus=label(card,box(16,h-45,w-32,36),@"",13,.09,MUTED,0);cueStatus.numberOfLines=2;
    [self refreshAudioInfo];
    return y+h+19;
}
- (void)draw{
    double y=top+RZSpaceL,w=width-2*RZInset;
    UIImageView *logo=[[UIImageView alloc]initWithFrame:box(RZInset,y,54,54)];
    logo.image=[UIImage imageNamed:@"AppIcon60x60"];
    logo.layer.cornerCurve=@"continuous";
    roundView(logo,12.5);logo.layer.masksToBounds=YES;
    [scroll addSubview:logo];
    label(scroll,box(RZInset+66,y+1,w-66,28),appDisplayName(),22,.52,INK,0);
    label(scroll,box(RZInset+66,y+28,w-66,22),F(@"%@  ·  %lu 笔记录",Demo?@"演示账本":bookTitle(),ROWS.count),14,.08,MUTED,0);
    y+=77;
    if(!Demo){
        UIButton *books=valueRow(scroll,box(RZInset,y,w,RZFormRow),@"切换账本",bookTitle(),59,self,@selector(books),0);
        surfaceStyle(books,RZRadiusCard);
        glyph(books,box(14,0,34,RZFormRow),@"books.vertical.fill",RZTypeAmount,ORANGE);
        y+=RZFormRow+RZSpaceS;
        UIButton *cloud=valueRow(scroll,box(RZInset,y,w,RZFormRow),@"多设备同步",@"iCloud · 文件",59,self,@selector(showCloud),0);
        surfaceStyle(cloud,RZRadiusCard);
        glyph(cloud,box(14,0,34,RZFormRow),@"icloud",RZTypeAmount,ORANGE);
        y+=RZFormRow+RZSpaceS;
        UIButton *widgets=valueRow(scroll,box(RZInset,y,w,RZFormRow),@"小组件",widgetInstallStatus(),59,self,@selector(showWidgets),0);
        surfaceStyle(widgets,RZRadiusCard);
        glyph(widgets,box(14,0,34,RZFormRow),@"square.grid.2x2",RZTypeAmount,ORANGE);
        y+=RZFormRow+RZSpaceM;
    }
    if(ROWS.count){
        UIView *summary=block(scroll,box(RZInset,y,w,82),PAPER,RZRadiusCard);
        label(summary,box(16,11,w-50,25),F(@"账本概览 · %ld 天有记录",N(catalog()[@"days"])),17,.42,INK,0);
        label(summary,box(16,41,w-45,23),F(@"%lu 个分类   %lu 个二级分类   %lu 个账户",[(NSDictionary *)catalog()[@"categories"] count],[(NSDictionary *)catalog()[@"children"] count],[(NSDictionary *)catalog()[@"names"] count]),14,.06,MUTED,0);
        disclosure(summary,box(w-36,23,24,32));
        tap(summary,summary.bounds,@"查看账本概览",self,@selector(profile),0);
        y+=97;
    }
    NSArray *names=@[@"导入与导出",@"月度预算",@"默认账户",@"账单回收站"];
    NSArray *values=@[@"备份 · 恢复",N(Book[@"budget"])?money(N(Book[@"budget"])):@"未设置",text(Book[@"account"]).length?accountDisplay(Book[@"account"]):@"最近使用",trashRows().count?F(@"%lu 笔",trashRows().count):@"保留 30 天"];
    UIView *card=block(scroll,box(RZInset,y,w,names.count*RZFormRow),PAPER,RZRadiusCard);
    for(int i=0;i<names.count;i++){
        if(i)separator(card,59,i*RZFormRow);
        UIButton *row=valueRow(card,box(0,i*RZFormRow,w,RZFormRow),names[i],values[i],59,self,@selector(setting:),i);
        UIView *ico=block(row,box(15,13,32,32),selectionTint(),RZRadiusIcon);
        ico.userInteractionEnabled=NO;
        glyph(ico,ico.bounds,(@[@"arrow.up.arrow.down",@"chart.pie.fill",@"creditcard.fill",@"trash"])[i],RZTypeBody,ORANGE);
    }
    y+=H(card)+RZSpaceM;
    if(removedAccounts().count){
        UIButton *removed=valueRow(scroll,box(RZInset,y,w,RZFormRow),@"已删除账户",F(@"%lu 个",removedAccounts().count),59,self,@selector(recoverAccounts),0);
        surfaceStyle(removed,RZRadiusCard);
        glyph(removed,box(14,0,34,RZFormRow),@"arrow.uturn.backward.circle",RZTypeAmount,ORANGE);
        y+=H(removed)+RZSpaceM;
    }
    BOOL reduced=UIAccessibilityIsReduceMotionEnabled();
    UIView *style=block(scroll,box(RZInset,y,w,2*RZFormRow+(reduced?29:0)),PAPER,RZRadiusCard);
    separator(style,RZSpaceL,RZFormRow);
    for(NSInteger i=0;i<2;i++){
        NSString *caption=i?@"动效":@"外观";
        label(style,box(RZSpaceL,i*RZFormRow,56,RZFormRow),caption,RZTypeBody,RZMedium,INK,0);
        UISegmentedControl *m=segments(i?@[@"标准",@"精简",@"关闭"]:@[@"自动",@"浅色",@"深色"],caption);
        m.frame=box(77,i*RZFormRow+11,w-77-RZSpaceL,36);
        m.selectedSegmentIndex=i?(NSInteger)preferredMotion:(NSInteger)[@[@"auto",@"light",@"dark"] indexOfObject:Book[@"theme"]];
        [m addTarget:self action:i?@selector(motionChanged:):@selector(appearance:) forControlEvents:changedEvent];
        [style addSubview:m];
    }
    if(reduced)label(style,box(RZSpaceL,2*RZFormRow-4,w-2*RZSpaceL,23),@"系统已开启减弱动态效果，标准将按精简显示。",RZTypeCaption,RZRegular,MUTED,0);
    y+=H(style)+RZSpaceM;
    UIButton *colors=tap(scroll,box(RZInset,y,w,54),@"主题色与收支配色",self,@selector(toggleColors),0);
    surfaceStyle(colors,RZRadiusItem);
    label(colors,box(16,0,w-90,54),@"主题色与收支配色",16,.2,INK,0);
    block(colors,box(w-65,18,18,18),ORANGE,9).userInteractionEnabled=NO;
    glyph(colors,box(w-40,5,30,44),colorsExpanded?@"chevron.up":@"chevron.down",14,MUTED);
    y+=68;
    if(colorsExpanded){
        label(scroll,box(23,y,w,25),@"主题色",16,.39,INK,0);y+=31;
        UIView *swatches=block(scroll,box(RZInset,y,w,59),PAPER,RZRadiusCard);
        double size=lo(30,(w-16)/10);
        for(long i=0;i<=8;i++){
           UIButton *b=button(swatches,box(8+(i+.5)*(w-16)/9-size/2,(59-size)/2,size,size),N(Book[@"tint"])==i?@"✓":i==8?@"+":@"",WHITE,16,self,@selector(tint:),i);
           b.backgroundColor=i==8?[UIColor colorWithHue:N(Book[@"hue"])/360. saturation:.65 brightness:.8 alpha:1]:rgb(accents[i]);
           roundView(b,size/2);b.accessibilityLabel=(@[@"海蓝",@"紫罗兰",@"玫瑰",@"朱红",@"琥珀",@"松绿",@"湖青",@"石墨",@"自定义"])[i];
        }
        y+=70;
        if(N(Book[@"tint"])==8){
           UISlider *hue=[UISlider new];hue.frame=box(30,y,w-24,34);hue.value=N(Book[@"hue"])/360.;hue.continuous=NO;hue.tintColor=ORANGE;
           [hue addTarget:self action:@selector(hue:) forControlEvents:changedEvent];[scroll addSubview:hue];y+=45;
        }
        label(scroll,box(23,y,w,26),@"收支颜色",16,.39,INK,0);y+=33;
        for(long i=0;i<2;i++){
           BOOL selected=i==N(Book[@"greenOut"]);double cw=(w-9)/2;
           UIButton *b=tap(scroll,box(RZInset+i*(cw+9),y,cw,72),i?@"支出绿，收入红":@"支出红，收入绿",self,@selector(swap:),i);
           selectionStyle(b,selected,PAPER,RZRadiusItem);
           if(selected)selectionMark(b,box(cw-38,21,26,30));
           label(b,box(13,9,cw-54,25),@"支出  −100",14,.35,receiptTint(selected?NO:YES),0);
           label(b,box(13,37,cw-54,25),@"收入  +100",14,.35,receiptTint(selected?YES:NO),0);
        }
        y+=87;
    }
    NSArray *options=@[@"常用分类优先",@"隐藏金额",@"记账成功反馈",@"金额按键轻振",@"启动时打开记一笔"];
    BOOL switchValues[]={!N(Book[@"fixedOrder"]),Hidden,saveFeedbackEnabled(),!N(Book[@"muteKeys"]),entryOnLaunch()};
    UIView *toggles=block(scroll,box(RZInset,y,w,54*options.count+14),PAPER,RZRadiusCard);
    for(int i=0;i<options.count;i++){
       double ty=54*i+(i>=3?14:0);
       if(i)separator(toggles,16,ty);
       NSString *name=options[i];
       label(toggles,box(16,ty+6,w-104,i==2?29:42),name,16,.19,INK,0);
       if(i==2)label(toggles,box(16,141,w-98,25),@"账单摘要、存钱进度和触感",13,.06,MUTED,0);
       UISwitch *sw=[UISwitch new];sw.frame=box(w-66,ty+(i==2?18:12),51,31);sw.tag=i;sw.accessibilityLabel=name;
       sw.on=switchValues[i];sw.onTintColor=ORANGE;
       [sw addTarget:self action:i==4?@selector(launchChanged:):@selector(toggle:) forControlEvents:changedEvent];[toggles addSubview:sw];
    }
    y=[self soundPanel:y+H(toggles)+14];
    label(scroll,box(RZInset,y,w,26),@"默认保存在本机。换机或卸载前请先完整备份。",13,.09,MUTED,0);
    NSString *version=[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    label(scroll,box(RZInset,y+53,width-2*RZInset,24),F(@"%@  ·  %@",appDisplayName(),version),13,.14,MUTED,1);[self finish:y+95];
}
- (void)update:(NSDictionary *)patch{
    if(!commit(patch)){notice(self,@"没有保存",ReadError);return;}
    applyMode();self.navigationController.view.tintColor=ORANGE;
    [self reload];refreshPage();feedback();showResult(@"设置已保存");
}
- (void)toggleColors{
    colorsExpanded=!colorsExpanded;[self reload];appear(scroll,colorsExpanded?RZSpaceXS:-RZSpaceXS);feedback();
}
- (void)tint:(UIButton *)b{[self update:@{@"tint":@(b.tag)}];}
- (void)swap:(UIButton *)b{[self update:@{@"greenOut":@(b.tag)}];}
- (void)hue:(UISlider *)b{[self update:@{@"hue":@((long)round(b.value*360))}];}
- (void)launchChanged:(UISwitch *)b{
    if(!Demo)[[NSUserDefaults standardUserDefaults] setInteger:!b.on forKey:skipLaunchEntryKey];
    showResult(b.on?@"下次启动将直接记一笔":@"下次启动将显示账单");
}
- (void)toggle:(UISwitch *)b{
    if(b.tag==2||b.tag==3||b.tag==4){
        NSString *key=b.tag==4?@"muteEffects":b.tag==3?@"muteKeys":@"muteSaveFeedback";
        if(!commit(@{key:@(!b.on)})){b.on=!b.on;notice(self,@"没有保存",ReadError);return;}
        generation=Generation;
        if(b.tag==4){
            hasPreview=NO;
            if(b.on)prepareCues();else stopCues();
            [self refreshAudioInfo];
        }
    }
    else if(b.tag==1){
        if(!setAmountsHidden(b.on)){
            b.on=Hidden;notice(self,@"金额显示设置未保存",ReadError?:@"请检查本机剩余空间。");return;
        }
        [self reload];refreshPage();feedback();
    }
    else [self update:@{@"fixedOrder":@(!b.on)}];
}
- (void)showWidgets{
    refreshWidgetSnapshot();
    pushPage(self,[RZWidgetStatus new]);
}
- (void)showCloud{openCloudPanel(self);}
- (void)books{
    if(!BookIndex){notice(self,@"账本暂不可用",ReadError);return;}
    pushPage(self,[RZBookSwitcher new]);
}
- (void)profile{openProfile(self);}
- (void)recoverAccounts{
    pushPage(self,[RZRemovedAccounts new]);
}
- (void)motionChanged:(UISegmentedControl *)s{
    saveMotion(s.selectedSegmentIndex);
    refreshPage();feedback();showResult(@"动效已更新");
}
- (void)appearance:(UISegmentedControl *)s{
    [self update:@{@"theme":(@[@"auto",@"light",@"dark"])[s.selectedSegmentIndex]}];
}
- (void)setting:(UIButton *)b{
    if(!b.tag){openTransfer(self);return;}
    if(b.tag==3){openTrash(self);return;}
    if(b.tag==1){budgetPrompt(self);return;}
    NSMutableArray *opts=[accounts() mutableCopy];[opts insertObject:@"最近使用" atIndex:0];
    choices(self,@"默认账户",opts,text(Book[@"account"]).length?Book[@"account"]:@"最近使用",YES,^(NSString *a){
        if(setDefaultEntryAccount(EQ(a,@"最近使用")?@"":a)){[self reload];refreshPage();feedback();showResult(@"默认账户已更新");}
        else notice(self,@"未保存账户",ReadError?:@"账户已变化，请重新选择。");
    });
}
@end
