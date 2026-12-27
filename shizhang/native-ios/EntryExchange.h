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
        NSDictionary *prior=page->quote?:Book[@"fxRates"][code];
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
        page->fxRequest++;[page clearRepaymentSuggestion];
        page->unit=selected;page->quote=fxFallback(Book[@"fxRates"],selected,nil);
        page->fxStatus=nil;
        [page drawCurrencyBar];[page updateAmount];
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
    empty(currencyBar);rateValue=nil;rateDetail=nil;
    double w=W(currencyBar),left=85;
    UIButton *selector=tap(currencyBar,box(0,0,left,44),F(@"记账币种，%@",unit),self,@selector(changeUnit),0);
    label(selector,box(0,0,54,44),unit,15,RZSemibold,ORANGE,1);
    glyph(selector,box(53,0,18,44),@"chevron.down",11,ORANGE);
    if(EQ(unit,@"CNY")){
        if(captureSource||editing||repaySuggestion||text(item[@"ref"]).length){
            NSString *title=captureSource?F(@"%@ · 请核对后点完成",captureSource):@"人民币 · 点左侧切换币种";
            label(currencyBar,box(left,0,w-left,44),title,RZTypeCaption,RZMedium,captureSource?ORANGE:MUTED,2);
            return;
        }
        double span=(w-left)*.5;
        UIButton *photo=tap(currencyBar,box(left,0,span,44),@"截图识别记账",self,@selector(readScreenshot),0);
        glyph(photo,box(0,0,30,44),@"text.viewfinder",17,ORANGE);
        label(photo,box(30,0,span-32,44),readingScreenshot?@"识别中…":@"识别截图",14,RZMedium,INK,0);
        UIButton *voice=tap(currencyBar,box(left+span,0,span,44),@"语音记账",self,@selector(voice),0);
        glyph(voice,box(4,0,30,44),@"mic.fill",17,ORANGE);
        label(voice,box(34,0,span-34,44),@"语音记账",14,RZMedium,INK,0);
        return;
    }
    UIButton *rate=tap(currencyBar,box(left,0,w-left,44),@"修改或刷新汇率",self,@selector(rateOptions),0);
    rateValue=label(rate,box(0,0,w-left-22,23),@"",15,RZSemibold,INK,2);
    rateDetail=label(rate,box(0,21,w-left-22,21),@"",12,RZRegular,MUTED,2);
    glyph(rate,box(w-left-20,0,20,44),@"pencil",14,ORANGE);
}
- (void)showConversion{
    if(!rateValue)return;
    NSInteger value=fxConvert([self result],quote);
    rateValue.text=value>=0?F(@"折合 %@",money(value)):quote?@"折算金额超限":@"点此设置汇率";
    rateDetail.text=quote?F(@"× %@ · %@",fxText(quote),fxStatus?:@"锁定"):fxStatus;
    rateValue.superview.accessibilityLabel=F(@"%@，%@，修改或刷新汇率",rateValue.text,rateDetail.text);
}
- (void)showPaymentAmount{
    if(!EQ(item[@"type"],@"还款")||![body isKindOfClass:[RZTransferAccounts class]])return;
    NSDictionary *bill=fxPreparedRow(item,[self result],unit,quote);
    [(RZTransferAccounts *)body updatePayment:CENTS(bill) draft:bill prefilled:repaySuggestion!=nil];
}
