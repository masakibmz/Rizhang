// Entry methods. Never refresh the locked rate when editing an old row.
- (void)refreshQuote{
    if(EQ(unit,@"CNY"))return;
    NSInteger serial=++fxRequest;
    NSString *code=unit;
    fxStatus=@"获取中";[self updateAmount];
    __weak Entry *weak=self;
    fetchFXRate(code,^(NSDictionary *online){
        Entry *page=weak;
        if(!page||page->committed||page->fxRequest!=serial||!EQ(page->unit,code))return;
        NSDictionary *prior=page->quote?:fxFallback(Book[@"fxRates"],code,nil);
        page->quote=online?:prior;
        if(online){
            BOOL saved=cacheFXRate(code,online);
            page->fxStatus=saved?text(online[@"date"]):@"未缓存";
        }else page->fxStatus=prior?F(@"离线 · %@",prefix(prior[@"updatedAt"],10)):@"暂无汇率";
        [page updateAmount];
    });
}
- (void)changeUnit{
    [self endNote];
    __weak Entry *weak=self;
    chooseCurrency(self,@"记账币种",unit,^(NSString *selected){
        Entry *page=weak;
        if(!page||EQ(page->unit,selected))return;
        BOOL wasForeign=!EQ(page->unit,@"CNY");
        page->fxRequest++;[page clearRepaymentSuggestion];
        page->unit=selected;page->quote=fxFallback(Book[@"fxRates"],selected,nil);
        page->fxStatus=nil;
        [page drawCurrencyBarFrom:wasForeign];[page updateAmount];
        if(!EQ(selected,@"CNY"))[page refreshQuote];
    });
}
- (void)editRate{
    [self endNote];
    fxRequest++;
    if(EQ(fxStatus,@"获取中"))fxStatus=quote?@"已缓存":@"暂无汇率";
    [self updateAmount];
    NSString *title=F(@"1 %@ 可换多少人民币？\n最多 8 位小数",unit);
    inputText(self,title,fxText(quote),YES,^(NSString *value){
        NSDictionary *manual=fxParse(value,stamp([NSDate date]));
        if(!manual){notice(self,@"汇率未更改",@"请输入大于零的数字，最多 8 位小数。");return;}
        self->quote=manual;self->fxStatus=@"手动";[self updateAmount];
    });
}
- (void)rateOptions{
    NSString *summary=quote?F(@"1 %@ = %@ CNY\n%@ · %@",unit,fxText(quote),fxStatus,prefix(quote[@"updatedAt"],16)):F(@"%@ → CNY · 无可用汇率",unit);
    choose(self,summary,@[@"手动输入汇率",@"刷新参考汇率 · Frankfurter"],^(NSString *action){
        if([action hasPrefix:@"手动"])[self performSelector:@selector(editRate) withObject:nil afterDelay:.30];
        else [self refreshQuote];
    });
}
// The pill is inset from its full-height button even during the FX transition.
- (UIView *)toolPill:(UIButton *)button leading:(double)left trailing:(double)right{
    UIView *pill=block(button,box(left,4,W(button)-left-right,36),PAPER,18);
    pill.userInteractionEnabled=NO;
    return pill;
}
- (void)drawCurrencyBar{
    [self drawCurrencyBarFrom:!EQ(unit,@"CNY")];
}
- (void)drawCurrencyBarFrom:(BOOL)wasForeign{
    empty(currencyBar);rateValue=nil;rateDetail=nil;
    BOOL foreign=!EQ(unit,@"CNY"),animate=wasForeign!=foreign&&easeOn();
    BOOL capture=entryCanCapture(editing,repaySuggestion,item);
    double w=W(currencyBar);
    RZCaptureBar bar=captureBarLayout(w,foreign,capture);
    double left=bar.selector;
    UIButton *selector=tap(currencyBar,box(0,0,left,44),F(@"记账币种，%@",unit),self,@selector(changeUnit),0);
    [self toolPill:selector leading:0 trailing:3];
    fitChevron(label(selector,selector.bounds,unit,RZTypeNote,RZSemibold,ORANGE,1),
               glyph(selector,selector.bounds,@"chevron.down",11,ORANGE));
    if(capture){
        double prior=captureBarLayout(w,wasForeign,YES).tool,span=bar.tool;
        for(int i=0;i<2;i++){
            NSString *title=i?@"语音记账":readingScreenshot?@"识别中…":@"识别截图";
            UIButton *tool=tap(currencyBar,box(left+i*prior,0,prior,44),title,self,
                i?@selector(voice):@selector(readScreenshot),0);
            tool.clipsToBounds=YES;
            UIView *pill=[self toolPill:tool leading:3 trailing:i&&!wasForeign?0:3];
            NSString *shortTitle=i?@"语音":readingScreenshot?@"识别中":@"识图";
            double textW=shortTitle.length*RZTypeNote+2,groupW=24+textW;
            double before=(prior-(wasForeign?20:groupW))*.5,after=(span-(foreign?20:groupW))*.5;
            UIImageView *icon=glyph(tool,box(before,0,20,44),i?@"mic.fill":@"text.viewfinder",16,ORANGE);
            UILabel *toolTitle=label(tool,box(before+24,0,textW,44),shortTitle,RZTypeNote,RZSemibold,INK,0);
            toolTitle.alpha=wasForeign?0:1;
            rzAnimate(animate?MotionSpec.settle:0,0,^{
                tool.frame=box(left+i*span,0,span,44);
                pill.frame=box(3,4,span-(i&&!foreign?3:6),36);
                icon.frame=box(after,0,20,44);
                toolTitle.frame=box(after+24,0,textW,44);
                toolTitle.alpha=foreign?0:1;
            },nil);
        }
    }
    if(!foreign){
        if(!capture)label(currencyBar,box(left,0,w-left,44),@"人民币 · 点左侧切换币种",RZTypeCaption,RZMedium,MUTED,2);
        return;
    }
    left=bar.rateX;
    UIButton *rate=tap(currencyBar,box(left,0,bar.rateWidth,44),@"修改或刷新汇率",self,@selector(rateOptions),0);
    [self toolPill:rate leading:3 trailing:0];
    rateValue=label(rate,box(12,4,W(rate)-38,19),@"",RZTypeCaption,RZSemibold,INK,2);
    rateDetail=label(rate,box(12,23,W(rate)-38,16),@"",RZTypeMicro,RZRegular,MUTED,2);
    rateValue.minimumScaleFactor=.48;rateDetail.minimumScaleFactor=.55;
    glyph(rate,box(W(rate)-24,0,18,44),@"pencil",13,ORANGE);
    if(animate){rate.alpha=0;rzAnimate(MotionSpec.fade,.10,^{rate.alpha=1;},nil);}
}
- (void)showConversion{
    if(!rateValue)return;
    NSInteger value=fxConvert([self result],quote);
    rateValue.text=value>=0?F(@"折合 %@",money(value)):quote?@"折算金额超限":
        EQ(fxStatus,@"获取中")?@"正在获取参考汇率":@"点此设置汇率";
    rateDetail.text=quote?F(@"× %@ · %@",fxText(quote),fxStatus?:@"锁定"):fxStatus;
    rateValue.superview.accessibilityLabel=F(@"%@，%@，修改或刷新汇率",rateValue.text,rateDetail.text);
}
- (void)showPaymentAmount{
    if(!EQ(item[@"type"],@"还款")||![body isKindOfClass:[RZTransferAccounts class]])return;
    NSDictionary *bill=fxPreparedRow(item,[self result],unit,quote);
    [(RZTransferAccounts *)body updatePayment:CENTS(bill) draft:bill prefilled:repaySuggestion!=nil];
}
