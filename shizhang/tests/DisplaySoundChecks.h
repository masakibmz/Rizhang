#pragma once
// Exercise the real directory and double-slot writer with synthetic data.
static int checkDisplaySoundDefaults(void){
    TEST(Demo);
    NSFileManager *fs=[NSFileManager defaultManager];
    NSURL *root=[[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES]
                 URLByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
    TEST([fs createDirectoryAtURL:root withIntermediateDirectories:NO attributes:nil error:0]);
    LedgerDirectory=root;Demo=NO;Hidden=YES;
    TEST(openBookDirectory()&&!Hidden&&!effectsEnabled()&&!N(Book[@"revision"]));
    NSMutableDictionary *legacy=[blankBook() mutableCopy],*row=newRow();
    [legacy removeObjectForKey:@"displaySoundVersion"];
    legacy[@"maskAmounts"]=@YES;legacy[@"muteEffects"]=@NO;legacy[@"effectVolume"]=@41;
    legacy[@"muteKeys"]=@YES;legacy[@"revision"]=@5;legacy[@"budget"]=@50000;
    row[@"amount"]=@123;legacy[@"rows"]=@[[row copy]];
    TEST(writeBookJSON(legacy,slot(1)));
    NSData *before=[NSData dataWithContentsOfURL:slot(1)];
    Hidden=YES;
    TEST(openBookDirectory()&&!Hidden&&!effectsEnabled()&&soundPercent()==41);
    TEST(N(Book[@"muteKeys"])&&N(Book[@"revision"])==5&&N(Book[@"budget"])==50000&&CENTS(ROWS[0])==123);
    TEST([before isEqualToData:[NSData dataWithContentsOfURL:slot(1)]]);
    TEST(setAmountsHidden(YES)&&Hidden&&openBookDirectory()&&Hidden);
    TEST([before isEqualToData:[NSData dataWithContentsOfURL:slot(1)]]);
    TEST(commit(@{@"muteEffects":@NO})&&effectsEnabled());
    TEST(openBookDirectory()&&Hidden&&effectsEnabled());
    TEST(createLedgerBook(@"验证默认值")&&!Hidden&&!effectsEnabled());
    TEST(switchLedgerBook(@"default")&&Hidden&&effectsEnabled());
    NSDictionary *withChoices=Book;
    ReadError=@"只读测试";
    TEST(!setAmountsHidden(NO)&&Book==withChoices&&Hidden);
    ReadError=nil;
    TEST(setAmountsHidden(NO)&&!Hidden&&openBookDirectory()&&!Hidden&&effectsEnabled());
    TEST(commit(@{@"muteEffects":@YES})&&openBookDirectory()&&!effectsEnabled()&&!Hidden);
    TEST([legacy[@"rows"] isEqual:ROWS]&&N(Book[@"budget"])==50000&&N(Book[@"muteKeys"]));
    TEST([fs removeItemAtURL:root error:0]);
    LedgerDirectory=nil;BookIndex=nil;ActiveBookID=nil;Demo=YES;
    Book=blankBook();Hidden=YES;
    TEST(restorePortableBackup(legacy)&&!Hidden&&!effectsEnabled()&&soundPercent()==41);
    TEST([legacy[@"rows"] isEqual:ROWS]);
    Book=blankBook();
    TEST(restorePortableBackup(withChoices)&&Hidden&&effectsEnabled());
    Book=blankBook();Hidden=NO;clearLedgerCaches();
    puts("Display and sound PASS: visible/silent defaults, old slots, backup, per-book opt-in, eye persistence and write rollback");
    return 0;
}
