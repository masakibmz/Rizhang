#pragma once
@protocol RZWalletPreferenceTarget
- (void)walletOptionsChanged:(BOOL)reordered;
@end
@interface RZAccountOptionCell:UITableViewCell{
 @public UIButton *control;
    UILabel *name,*status;
    UIView *rule;
    UIImageView *icon;
}
@end
@implementation RZAccountOptionCell @end

// The management list includes hidden cards, with no amounts or account
// numbers. A direct opening from a single card closes in one gesture.
@interface RZAccountManager:LedgerScreen<UITableViewDataSource>{
 @public NSString *key;
    BOOL direct;
 @private NSArray *all;
    UITableView *table;
    UILabel *hint;
    double listOffset;
}
@property(weak) id<RZWalletPreferenceTarget> owner;
@end
@implementation RZAccountManager
- (void)viewDidLoad{
    [super viewDidLoad];
    hint=label(self.view,box(0,0,0,0),@"",RZTypeCaption,RZRegular,MUTED,0);
    table=[[UITableView alloc]initWithFrame:box(0,0,0,0) style:0];
    boundScroll(table);table.rowHeight=table.estimatedRowHeight=RZRecordRow;
    table.separatorStyle=0;table.clipsToBounds=YES;table.dataSource=self;
    surfaceStyle(table,RZRadiusCard);[self.view addSubview:table];
    if(returnHandler)[table.panGestureRecognizer requireGestureRecognizerToFail:returnHandler->pan];
}
- (BOOL)closesSheetOnBack{return direct||!key;}
- (void)close{
    if(direct||!key){[super close];return;}
    key=nil;[self reload];appear(table,-RZSpaceXS);
}
- (void)select:(UIButton *)sender{
    if(key||sender.tag<0||sender.tag>=all.count)return;
    key=all[sender.tag];listOffset=table.contentOffset.y;
    [self reload];placeScroll(scroll,0);appear(scroll,RZSpaceXS);feedback();
}
- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section{return all.count;}
- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path{
    RZAccountOptionCell *cell=(RZAccountOptionCell *)[view dequeueReusableCellWithIdentifier:@"walletOption"];
    if(!cell){
        cell=[[RZAccountOptionCell alloc]initWithStyle:0 reuseIdentifier:@"walletOption"];
        cell.selectionStyle=0;cell.backgroundColor=PAPER;
    }
    double w=W(view);
    if(!cell->control||W(cell->control)!=w){
        empty(cell.contentView);
        UIButton *row=tap(cell.contentView,box(0,0,w,RZRecordRow),@"",self,@selector(select:),0);
        cell->control=row;
        UIView *base=block(row,box(RZSpaceL,16,37,37),CLEAR,RZRadiusIcon);
        base.userInteractionEnabled=NO;cell->icon=picture(base,base.bounds,nil,0);
        cell->name=label(row,box(65,10,w-104,26),@"",RZTypeBody,RZSemibold,INK,0);
        cell->status=label(row,box(65,36,w-104,22),@"",RZTypeCaption,RZRegular,MUTED,0);
        disclosure(row,box(w-29,0,RZDisclosure,RZRecordRow));
        cell->rule=block(row,box(65,0,w-81,RZStroke),hairlineColor(),0);cell->rule.userInteractionEnabled=NO;
    }
    NSString *account=all[path.row];
    bindTile(cell->icon,badgeName(account),nil);
    BOOL primary=EQ(account,Book[@"account"]),hidden=walletHidden(account);
    NSMutableArray *labels=[NSMutableArray new];
    if(primary)[labels addObject:@"默认记账"];
    if(hidden)[labels addObject:@"已隐藏"];
    [labels addObject:excludedFromWorth(account)?@"不计入净资产":@"计入净资产"];
    cell->name.text=accountDisplay(account);
    cell->status.text=[labels componentsJoinedByString:@" · "];
    cell->status.textColor=primary?ORANGE:MUTED;
    cell->rule.hidden=path.row==0;
    cell->control.tag=path.row;
    cell->control.accessibilityLabel=F(@"第 %ld 位，%@，%@",(long)path.row+1,cell->name.text,cell->status.text);
    return cell;
}
- (void)changed:(BOOL)reordered{
    [self.owner walletOptionsChanged:reordered];
    [self reload];feedback();showResult(reordered?@"排序已保存":@"账户设置已保存");
}
- (void)toggle:(UISwitch *)sender{
    BOOL saved=sender.tag==2?setDefaultEntryAccount(sender.on?key:@""):
        setWalletFlag(key,sender.tag==0?@"hiddenCards":@"worthExcluded",!sender.on);
    if(saved)[self changed:NO];
    else{sender.on=!sender.on;notice(self,@"设置未保存",ReadError?:@"账户已变化，请重新核对。");}
}
- (void)moveAccount:(UIButton *)sender{
    NSInteger at=(NSInteger)[all indexOfObject:key];
    if(![all isEqual:accounts()]||!moveWalletAccount(key,sender.tag==0?0:at+sender.tag)){
        [self reload];notice(self,@"排序未保存",ReadError?:@"账户顺序已变化，请重新核对。");return;
    }
    [self changed:YES];
}
- (void)draw{
    all=accounts();
    if(key&&![all containsObject:key])key=nil;
    self.title=key?@"卡片设置":@"账户管理";
    self.navigationItem.leftBarButtonItem=navButton(key&&!direct?@"chevron.left":@"xmark",self,@selector(close));
    double y=top+RZSpaceS,w=width-2*RZInset;
    table.hidden=hint.hidden=key!=nil||!all.count;
    scroll.hidden=!table.hidden;
    if(!key){
        if(!all.count){
            emptyState(scroll,box(RZInset,y,w,RZEmptyHeight),@"wallet.bifold",@"暂无可管理的账户",
                @"可在钱包中添加账户",@"返回钱包",self,@selector(close));[self finish:y+RZEmptyHeight];return;
        }
        NSUInteger hidden=all.count-visibleWalletAccounts().count;
        hint.text=hidden?F(@"%lu 个账户，其中 %lu 张卡片已隐藏",all.count,hidden):@"点选账户调整显示、统计范围和顺序";
        hint.frame=box(RZPageInset,y,width-2*RZPageInset,30);y+=36;
        table.frame=box(RZInset,y,w,lo(all.count*RZRecordRow,hi(RZRecordRow,height-y-bottom-RZSpaceL)));
        [table reloadData];placeScroll(table,listOffset);return;
    }
    tile(scroll,RZInset,y+4,36,badgeName(key));
    label(scroll,box(RZInset+RZAction,y,w-RZAction,RZAction),accountDisplay(key),RZTypeSection,RZBold,INK,0);
    y+=RZAction+RZSpaceM;
    NSArray *names=@[@"在钱包显示卡片",@"计入净资产",@"默认记账账户"];
    NSArray *notes=@[@"隐藏后仍可记账和接收还款提醒",@"同时影响总资产、总负债和历史曲线",@"关闭后按分类推荐最近使用的账户"];
    UIView *options=block(scroll,box(RZInset,y,w,3*RZRecordRow),PAPER,RZRadiusCard);
    for(int i=0;i<3;i++){
        double row=i*RZRecordRow;
        if(i)separator(options,RZSpaceL,row);
        label(options,box(RZSpaceL,row+10,w-94,26),names[i],RZTypeBody,RZMedium,INK,0);
        label(options,box(RZSpaceL,row+36,w-94,22),notes[i],RZTypeCaption,RZRegular,MUTED,0);
        UISwitch *toggle=[UISwitch new];toggle.frame=box(w-67,row+19,51,31);toggle.onTintColor=ORANGE;
        toggle.accessibilityLabel=F(@"%@，%@",names[i],notes[i]);toggle.tag=i;
        toggle.on=i==0?!walletHidden(key):i==1?!excludedFromWorth(key):EQ(key,defaultEntryAccount());
        [toggle addTarget:self action:@selector(toggle:) forControlEvents:changedEvent];[options addSubview:toggle];
    }
    y+=H(options)+RZSpaceL;
    if(all.count>1){
        NSInteger pos=(NSInteger)[all indexOfObject:key];
        UIView *order=block(scroll,box(RZInset,y,w,RZFormRow+RZAction+RZSpaceM),PAPER,RZRadiusCard);
        label(order,box(RZSpaceL,0,w*.50,RZFormRow),@"卡片顺序",RZTypeBody,RZMedium,INK,0);
        label(order,box(w*.50,0,w*.50-RZSpaceL,RZFormRow),F(@"第 %ld / %lu 位",(long)pos+1,all.count),RZTypeValue,RZMedium,MUTED,2);
        double col=(w-2*RZSpaceM-2*RZSpaceS)/3;
        for(int i=0;i<3;i++){
            BOOL available=i==2?pos+1<all.count:pos>0;
            UIButton *b=button(order,box(RZSpaceM+i*(col+RZSpaceS),RZFormRow,col,RZAction),
                (@[@"置顶",@"上移",@"下移"])[i],available?ORANGE:MUTED,RZTypeValue,self,@selector(moveAccount:),i==1?-1:i==2?1:0);
            b.backgroundColor=available?selectionTint():alpha(MUTED,.08);b.userInteractionEnabled=available;
            roundView(b,RZRadiusControl);
        }
        y+=H(order)+RZSpaceS;
        UILabel *help=label(scroll,box(RZPageInset,y,width-2*RZPageInset,RZAction),
            @"也可在钱包长按拖动卡片排序。这里的顺序包含已隐藏的卡片。",RZTypeCaption,RZRegular,MUTED,0);
        help.numberOfLines=2;y+=RZAction;
    }
    [self finish:y+RZSpaceM];
}
@end
static void showWalletPreferences(LedgerScreen<RZWalletPreferenceTarget> *vc,NSString *key){
    if(vc.presentedViewController)return;
    RZAccountManager *page=[RZAccountManager new];page.owner=vc;page->key=key;page->direct=key!=nil;
    showSheet(vc,page);
}
