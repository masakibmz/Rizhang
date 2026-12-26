// Review scenes are only reachable with an explicit SHIZHANG_REVIEW launch.
// loadLedger() has already selected the in-memory ledger and skipped disk I/O.
#pragma once
static void seedInteractions(void){
    if(!Demo)return;
    NSMutableDictionary *fixture=[Book mutableCopy];
    NSMutableArray *items=[ROWS mutableCopy];
    if([Review hasSuffix:@"-reelinput"]){
        items=[NSMutableArray new];
        for(int i=0;i<6;i++){
            NSMutableDictionary *r=newRow();
            r[@"date"]=F(@"%@ %02d:10:00",Day,19-i);
            r[@"category"]=(@[@"餐饮",@"交通",@"购物",@"咖啡",@"娱乐",@"居家"])[i];
            r[@"from"]=i%2?@"支付宝":@"微信支付";r[@"amount"]=@(342+i*153);
            [items addObject:r];
        }
    }
    if([Review containsString:@"-wallet"]){
        NSMutableDictionary *cards=[NSMutableDictionary new];
        for(NSString *name in @[@"建设银行",@"中国银行",@"工商银行",@"交通银行"])
            cards[name]=@{@"issuer":name,@"type":@1};
        cards[@"招行信用卡"]=@{@"issuer":@"招商银行",@"type":@2};
        cards[@"花呗"]=@{@"issuer":@"花呗",@"type":@4};
        fixture[@"balances"]=@{@"招商银行":@3300000};
        fixture[@"debtBases"]=@{@"招行信用卡":@(-1350025),@"花呗":@(-189900)};
        fixture[@"wallet"]=cards;
    }
    if([Review containsString:@"-report"]){
        for(int m=1;m<6;m++)for(int c=0;c<5;c++){
            NSMutableDictionary *r=newRow();
            r[@"from"]=@"支付宝";r[@"category"]=(@[@"餐饮",@"交通",@"购物",@"咖啡",@"娱乐"])[c];
            r[@"date"]=F(@"%@ 09:35:00",shift(Day,-m,YES));r[@"amount"]=@(4000+((m*17+c*11)%29)*1800);
            [items addObject:r];
        }
    }
    if([Review hasSuffix:@"-reportscroll"]){
        for(int m=0;m<6;m++)for(int i=0;i<4;i++){
            NSMutableDictionary *r=newRow();
            r[@"type"]=@"收入";r[@"category"]=(@[@"兼职",@"奖金",@"红包",@"其他"])[i];
            r[@"date"]=F(@"%@ 10:20:00",shift(Day,-m,YES));r[@"from"]=@"招商银行";
            r[@"amount"]=@((5-i)*12500+(m+i)*700);[items addObject:r];
        }
    }
    if([Review hasSuffix:@"-calendar6"]||[Review hasSuffix:@"-reel"]){
        Day=@"2026-11-28";
        for(int d=1;d<=30;d++)for(int i=0;i<(d%5)+2;i++){
            NSMutableDictionary *r=newRow();
            r[@"date"]=F(@"2026-11-%02d %02d:10:00",d,i+9);r[@"from"]=@"微信支付";
            r[@"category"]=(@[@"餐饮",@"交通",@"购物",@"咖啡",@"娱乐",@"居家"])[(d+i)%6];r[@"amount"]=@(d*137+i);
            [items addObject:r];
        }
    }
    fixture[@"rows"]=sortedRows(items);Book=fixture;
}

@implementation LedgerList (RecordReview)
- (void)reviewRecord{
    if(!Demo)return;
    placeScroll(table,68);
    [table layoutIfNeeded];
    NSArray *visible=table.visibleCells;
    if(visible.count<3)return;
    UITableViewCell *cell=visible[2];
    for(UIView *row in cell.contentView.subviews)for(UIView *v in row.subviews){
        if(![v isKindOfClass:[RowButton class]])continue;
        [(RowButton *)v sendActionsForControlEvents:tapEvent];
        [self performSelector:@selector(reviewBack) withObject:nil afterDelay:1.2];return;
    }
}
- (void)reviewBack{
    UIViewController *shown=self.navigationController.presentedViewController?:self.presentedViewController;
    if(Demo&&[shown isKindOfClass:[RZRecordFlight class]])[(RZRecordFlight *)shown returnFromDetail];
}
@end
@implementation LedgerReport (InteractionReview)
- (void)reviewSwitch{
    chartChoice.selectedSegmentIndex=1-chartChoice.selectedSegmentIndex;
    [chartChoice sendActionsForControlEvents:changedEvent];
}
- (void)reviewScroll{
    if(Demo)[scroll setContentOffset:(CGPoint){0,lo(scrollLimit(scroll),RZReportHeading+4)} animated:YES];
}
- (void)reviewGraph{
    if(!Demo)return;
    if([Review hasSuffix:@"-reportpick"]){[self chooseFocus:ranking.firstObject];return;}
    if([Review hasSuffix:@"-reportbar"]||[Review hasSuffix:@"-reportreverse"]){
        [self reviewSwitch];
        if([Review hasSuffix:@"-reportreverse"]){
            [self performSelector:@selector(reviewSwitch) withObject:nil afterDelay:.30];
            [self performSelector:@selector(reviewSwitch) withObject:nil afterDelay:.45];
        }
    }
    if([Review hasSuffix:@"-reportscroll"]){
        [(UIButton *)((UILabel *)metrics[1]).superview sendActionsForControlEvents:tapEvent];
        [self column:3 key:nil];[self reviewSwitch];
        [self performSelector:@selector(reviewScroll) withObject:nil afterDelay:.65];
    }
    if([Review hasSuffix:@"-reportincome"]){
        [(UIButton *)((UILabel *)metrics[1]).superview sendActionsForControlEvents:tapEvent];
        [self reviewSwitch];
    }
    if([Review hasSuffix:@"-reportmovie"]){
        [self chooseFocus:ranking.firstObject];
        [self performSelector:@selector(reviewSwitch) withObject:nil afterDelay:.9];
        [self performSelector:@selector(reviewSwitch) withObject:nil afterDelay:2.1];
    }
}
@end

@implementation LedgerWallet (InteractionReview)
- (void)reviewDrop{if(Demo)[self releaseCard:YES];}
- (void)reviewReverse{
    if(!Demo||!self.view.window||held||opened||expanded)return;
    grabbed=front;
    [self focusAccount:2 velocity:-610];
}
- (void)reviewDraw{
    if(!Demo||!self.view.window||held||opened||expanded)return;
    grabbed=front;
    [self focusAccount:3 velocity:715];
    [self performSelector:@selector(reviewReverse) withObject:nil afterDelay:1.05];
}
- (void)reviewFoldedHold{
    if(!Demo||!self.view.window||held||opened||expanded||passes.count<4)return;
    RZPass *b=passes[front];
    [self liftCard:b at:b.center];
    if(held!=b)return;
    finger=[Review hasSuffix:@"-walletremove"]?trashCenter:
        (CGPoint){b.center.x+stack.band,b.center.y};
    [self moveHeld];
    [self performSelector:@selector(reviewDrop) withObject:nil afterDelay:.27];
}
- (void)reviewDrag{
    RZPass *b=passes[0];
    [self liftCard:b at:walletSlot(grid,0)];finger=walletSlot(grid,3);[self moveHeld];
    if([Review hasSuffix:@"-walletmove"])[self performSelector:@selector(reviewDrop) withObject:nil afterDelay:.25];
}
- (void)reviewOpen{[self tapped:passes[0]];}
- (void)reviewDeck{
    if(!Demo||passes.count<3||[Review hasSuffix:@"-wallet"])return;
    if(passes.count>3){
        if([Review hasSuffix:@"-walletthird"]||[Review hasSuffix:@"-wallethalf"]||[Review hasSuffix:@"-walletpull"]){
            [self resetDeck:2];
            if([Review hasSuffix:@"-wallethalf"]){
                grabbed=front;[self focusAccount:3 velocity:0];
                if(deckClock){[self showLanding:.5];[self stopDeck];}
            }
            if([Review hasSuffix:@"-walletpull"])[self performSelector:@selector(reviewDraw) withObject:nil afterDelay:.65];
            return;
        }
        if([Review hasSuffix:@"-walletreorder"]||[Review hasSuffix:@"-walletremove"]){
            [self resetDeck:1];
            [self performSelector:@selector(reviewFoldedHold) withObject:nil afterDelay:.55];
            return;
        }
    }
    [fold sendActionsForControlEvents:tapEvent];
    if([Review hasSuffix:@"-walletcard"])[self performSelector:@selector(reviewOpen) withObject:nil afterDelay:.56];
    if([Review hasSuffix:@"-walletlift"]||[Review hasSuffix:@"-walletmove"])
        [self performSelector:@selector(reviewDrag) withObject:nil afterDelay:.56];
}
@end

// Exercise the real receipt layout at display cadence. This measures
// callback intervals while scrolling the fixture, not GPU presentation times.
@interface RZReelProbe:NSObject{
 @public LedgerHome *reel;
 UIView *host;
 double stride;
 @private double began,last,worst;
 long frames,slow;
}
@end
@implementation RZReelProbe
- (void)tick:(CADisplayLink *)link{
    double now=link.timestamp;
    if(!began){began=last=now;return;}
    double dt=now-last;last=now;frames++;if(dt>.025)slow++;worst=hi(worst,dt);
    double t=lo(1,(now-began)/2.5);
    [reel placeReel:stride*55*phaseRZ(t,0,1)];
    if(t>=1||!host.window){
        [link invalidate];
        UILabel *l=label(host,box(18,host.safeAreaInsets.top+53,W(host)-36,32),
            F(@"%ld ticks · %ld >25ms · max %.1f ms",frames,slow,worst*1000),14,.38,WHITE,1);
        l.backgroundColor=rgb(0x3553a0);
    }
}
@end
@implementation LedgerHome (InteractionReview)
- (void)reviewMonth{
    if(!Demo)return;
    ledgerTabWillChange(1);Tabs.selectedIndex=1;
}
- (void)reviewReturn{
    if(!Demo)return;
    LedgerHome *m=screens[1];
    [(UIButton *)m->cells[Day] sendActionsForControlEvents:tapEvent];
}
- (void)reviewDays{
    if(!Demo)return;
    [self performSelector:@selector(reviewMonth) withObject:nil afterDelay:.9];
    [self performSelector:@selector(reviewReturn) withObject:nil afterDelay:2.1];
}
- (void)reviewEnd{
    if(!Demo)return;
    if(displayed.count){[self placeReel:(displayed.count-1)*step];[self revealSelection];}
}
- (void)reviewReel{
    if(!Demo||!wheel)return;
    RZReelProbe *probe=[RZReelProbe new];probe->reel=self;probe->host=self.view;probe->stride=step;
    motionClock(probe,@selector(tick:));
}
@end
