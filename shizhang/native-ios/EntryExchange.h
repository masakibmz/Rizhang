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
- (void)drawCurrencyBar{
    [self drawCurrencyBarFrom:!EQ(unit,@"CNY")];
}
- (void)drawCurrencyBarFrom:(BOOL)wasForeign{
    empty(currencyBar);rateValue=nil;rateDetail=nil;
    BOOL foreign=!EQ(unit,@"CNY"),animate=wasForeign!=foreign&&easeOn();
    BOOL capture=!captureSource&&!editing&&!repaySuggestion&&!text(item[@"ref"]).length;
    double w=W(currencyBar),left=74;
    UIButton *selector=tap(currencyBar,box(0,0,left,44),F(@"记账币种，%@",unit),self,@selector(changeUnit),0);
    label(selector,box(0,0,54,44),unit,15,RZSemibold,ORANGE,1);
    glyph(selector,box(53,0,18,44),@"chevron.down",11,ORANGE);
    if(capture){
        // Keep both actions in the same row. Their hit areas never shrink
        // below 44 points, even while the quote is moving into place.
        double full=(w-left)*.5,prior=wasForeign?44:full,span=foreign?44:full;
        for(int i=0;i<2;i++){
            NSString *title=i?@"语音记账":readingScreenshot?@"识别中…":@"识别截图";
            UIButton *tool=tap(currencyBar,box(left+i*prior,0,prior,44),title,self,
                i?@selector(voice):@selector(readScreenshot),0);
            tool.clipsToBounds=YES;
            double inset=hi(9,(full-90)*.5);
            UIImageView *icon=glyph(tool,box(wasForeign?7:inset,0,30,44),
                i?@"mic.fill":@"text.viewfinder",17,ORANGE);
            UILabel *toolTitle=label(tool,box(inset+30,0,full-inset-32,44),title,14,RZMedium,INK,0);
            toolTitle.alpha=wasForeign?0:1;
            rzAnimate(animate?MotionSpec.settle:0,0,^{
                tool.frame=box(left+i*span,0,span,44);
                icon.frame=box(foreign?7:inset,0,30,44);
                toolTitle.alpha=foreign?0:1;
            },nil);
        }
    }
    if(!foreign){
        if(!capture){
            NSString *title=captureSource?F(@"%@ · 请核对后点完成",captureSource):@"人民币 · 点左侧切换币种";
            label(currencyBar,box(left,0,w-left,44),title,RZTypeCaption,RZMedium,captureSource?ORANGE:MUTED,2);
        }
        return;
    }
    if(capture)left+=88;
    UIButton *rate=tap(currencyBar,box(left,0,w-left,44),@"修改或刷新汇率",self,@selector(rateOptions),0);
    rateValue=label(rate,box(0,0,w-left-22,23),@"",15,RZSemibold,INK,2);
    rateDetail=label(rate,box(0,21,w-left-22,21),@"",12,RZRegular,MUTED,2);
    rateValue.minimumScaleFactor=.62;rateDetail.minimumScaleFactor=.68;
    glyph(rate,box(w-left-20,0,20,44),@"pencil",14,ORANGE);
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
