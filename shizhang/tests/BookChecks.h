#pragma once
#import "../native-ios/BookCaches.h"
static BOOL denyBookChange(void){return NO;}
static int testBookDirectory(NSURL *root){
    NSFileManager *fs=[NSFileManager defaultManager];
    LedgerDirectory=root;Demo=NO;ledgerDidSwitch=clearLedgerCaches;
    NSURL *legacy=[root URLByAppendingPathComponent:@"ledger-1.json"];
    NSURL *other=[root URLByAppendingPathComponent:@"ledger-0.json"];
    NSData *bad=[@"bad" dataUsingEncoding:4];
    TEST([bad writeToURL:other atomically:YES]);
    TEST(!openBookDirectory()&&![fs fileExistsAtPath:directoryForBook(@"default").path]);
    NSMutableDictionary *old=[blankBook() mutableCopy],*row=newRow();
    row[@"amount"]=@800;row[@"from"]=@"旧账户";old[@"rows"]=@[[row copy]];old[@"revision"]=@7;old[@"maskAmounts"]=@1;
    NSMutableDictionary *original=[old mutableCopy];[original removeObjectForKey:@"baseCurrency"];[original removeObjectForKey:@"fxRates"];
    TEST(writeBookJSON(original,legacy));
    NSData *before=[NSData dataWithContentsOfURL:legacy];
    NSString *key=[[NSUUID UUID] UUIDString];
    NSURL *photo=[root URLByAppendingPathComponent:F(@"pass-%@.jpg",key)];
    NSURL *archives=[root URLByAppendingPathComponent:@"LocalArchives"];
    TEST([fs createDirectoryAtURL:archives withIntermediateDirectories:NO attributes:nil error:0]);
    TEST([bad writeToURL:[archives URLByAppendingPathComponent:@"sample.rzb"] atomically:YES]);
    TEST([bad writeToURL:photo atomically:YES]);
    TEST(migrateDefaultLedger()&&migrateDefaultLedger()); // interrupted before index
    TEST(openBookDirectory()&&EQ(ActiveBookID,@"default")&&[Book isEqual:old]);
    TEST([readCardImage(key) isEqualToData:bad]);
    TEST([[NSData dataWithContentsOfURL:[archiveFolder(activeLedgerDirectory()) URLByAppendingPathComponent:@"sample.rzb"]] isEqualToData:bad]);
    TEST([bookPreference(@"test") isEqual:@"test"]&&[accounts() containsObject:@"旧账户"]);
    TEST(catalog()&&accountIndex()&&savingsIndex()&&entryHistory()&&goalIndex());
    TEST(commit(@{@"budget":@1234})&&N(Book[@"revision"])==8);
    long generation=Generation;
    TEST(createLedgerBook(@"  旅行  ")&&!EQ(ActiveBookID,@"default")&&Generation==generation+1);
    TEST(!cachedAccounts&&!cachedCatalog&&!cachedSavings&&!cachedHistory&&!goalCache&&!windowData);
    TEST(!Hidden&&!ROWS.count&&!N(Book[@"budget"])&&!readCardImage(key)&&!EQ(bookPreference(@"test"),@"test"));
    TEST(![accounts() containsObject:@"旧账户"]&&EQ(bookTitle(),@"旅行"));
    NSString *uid=ActiveBookID;
    TEST(!createLedgerBook(@"旅行")&&!createLedgerBook(@"  ")&&!renameLedgerBook(uid,@"默认账本"));
    TEST(!switchLedgerBook(@"../")&&!directoryForBook(@"../")&&!switchLedgerBook([[NSUUID UUID] UUIDString]));
    TEST(renameLedgerBook(uid,@"出差")&&EQ(bookTitle(),@"出差"));
    row=newRow();row[@"amount"]=@55;row[@"from"]=@"旅途账户";
    TEST(saveRow(row,NO)&&N(Book[@"revision"])==1);
    TEST(commit(@{@"budget":@975})&&N(Book[@"revision"])==2);
    TEST(openBookDirectory()&&EQ(ActiveBookID,uid)&&EQ(bookTitle(),@"出差")&&N(Book[@"budget"])==975);
    ledgerCanSwitch=denyBookChange;
    TEST(!switchLedgerBook(@"default")&&EQ(ActiveBookID,uid));ledgerCanSwitch=0;
    TEST(switchLedgerBook(@"default")&&N(Book[@"budget"])==1234&&Hidden&&CENTS(ROWS[0])==800);
    TEST(commit(@{@"budget":@98})&&N(Book[@"revision"])==9);
    TEST([before isEqualToData:[NSData dataWithContentsOfURL:legacy]]&&[bad isEqualToData:[NSData dataWithContentsOfURL:other]]);
    TEST([bad writeToURL:slotIn(directoryForBook(uid),0) atomically:YES]);
    TEST(switchLedgerBook(uid)&&N(Book[@"revision"])==1&&CENTS(ROWS[0])==55);
    TEST(switchLedgerBook(@"default"));
    NSDictionary *unchanged=Book;generation=Generation;
    TEST([bad writeToURL:slotIn(directoryForBook(uid),1) atomically:YES]);
    TEST(!switchLedgerBook(uid)&&Book==unchanged&&EQ(ActiveBookID,@"default")&&Generation==generation);
    TEST(publishBookIndex((@{@"activeBookId":uid,@"books":BookIndex[@"books"]})));
    Book=blankBook();TEST(!openBookDirectory()&&EQ(ActiveBookID,uid));
    ReadError=@"synthetic read failure";
    TEST(!commit(@{@"budget":@122})&&switchLedgerBook(@"default")&&!ReadError&&N(Book[@"budget"])==98);
    TEST([bad writeToURL:[root URLByAppendingPathComponent:@"books.json"] atomically:YES]);
    TEST(openBookDirectory()&&EQ(ActiveBookID,@"default")&&N(Book[@"budget"])==98);
    TEST([bad writeToURL:[root URLByAppendingPathComponent:@"books.json"] atomically:YES]);
    TEST([bad writeToURL:[root URLByAppendingPathComponent:@"books.recovery.json"] atomically:YES]);
    TEST(!openBookDirectory()&&[before isEqualToData:[NSData dataWithContentsOfURL:legacy]]);
    return 0;
}
static int checkBooks(void){
    NSURL *root=[[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES] URLByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
    NSFileManager *fs=[NSFileManager defaultManager];
    TEST([fs createDirectoryAtURL:root withIntermediateDirectories:NO attributes:nil error:0]);
    int result=testBookDirectory(root);
    TEST([fs removeItemAtURL:root error:0]);
    ledgerDidSwitch=0;ledgerCanSwitch=0;Demo=YES;Hidden=NO;ActiveBookID=nil;BookIndex=nil;LedgerDirectory=nil;
    Book=blankBook();clearLedgerCaches();TEST(!result);
    puts("Books PASS: interrupted migration, original bytes, photos, archives, index recovery, isolation, invalid switches, caches and restart");
    return 0;
}
