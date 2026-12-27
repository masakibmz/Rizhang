#pragma once
static BOOL testSeedMatch(NSDictionary *book){
    return N(book[@"debtBases"][@"预置卡"])==-100;
}
static int checkBackupFormat(void){
    TEST(Demo&&!ReadError);
    Book=blankBook();demoCardFiles=nil;
    TEST(canRestorePortableBackup()&&validPortableBackup(Book));
    TEST(!validPortableBackup(nil)&&!validPortableBackup((id)@[]));
    // A tiny JPEG, independent of the user's photo library.
    NSString *sample=@"/9j/2wBDAAYEBQYFBAYGBQYHBwYIChAKCgkJChQODwwQFxQYGBcUFhYaHSUfGhsjHBYWICwgIyYnKSopGR8tMC0oMCUoKSj/2wBDAQcHBwoIChMKChMoGhYaKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCgoKCj/wAARCAACAAIDASIAAhEBAxEB/8QAFQABAQAAAAAAAAAAAAAAAAAAAAb/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/8QAFAEBAAAAAAAAAAAAAAAAAAAAAP/EABQRAQAAAAAAAAAAAAAAAAAAAAD/2gAMAwEAAhEDEQA/ALgAH//Z";
    NSData *jpeg=[[NSData alloc]initWithBase64EncodedString:sample options:0];
    TEST(validPhotoBytes(jpeg));
    NSString *art=writeCardImage(jpeg),*receipt=writeCardImage(jpeg),*trashPhoto=writeCardImage(jpeg);
    TEST(art&&receipt&&trashPhoto);
    NSMutableDictionary *live=newRow(),*removed=newRow();
    live[@"receiptPhotos"]=@[receipt];live[@"amount"]=@202;
    live[@"note"]=@"买菜🍎 /\n保留原始备注";
    removed[@"receiptPhotos"]=@[trashPhoto,receipt];removed[@"deletedAt"]=@"2024-02-29 20:18:11";
    NSDictionary *change=@{@"id":[[NSUUID UUID] UUIDString],@"account":@"测试卡",@"date":@"2024-02-01 01:00:00",
                           @"before":@150,@"after":@130,@"delta":@(-20),@"known":@1,@"credit":@0};
    NSMutableDictionary *snapshot=[blankBook() mutableCopy];
    snapshot[@"rows"]=@[[live copy]];snapshot[@"trash"]=@[[removed copy]];
    snapshot[@"wallet"]=@{@"测试卡":@{@"type":@1,@"cardArtwork":art}};
    snapshot[@"adjustments"]=@[change];snapshot[@"balances"]=@{@"测试卡":@130};
    snapshot[@"pendingExpenses"]=@{removed[@"id"]:@YES};
    NSDictionary *source=[snapshot copy];
    NSData *out=portableBackup(source);
    TEST(out&&validBook(source)&&!source[@"backupCheck"]&&EQ(source[@"trash"][0][@"receiptPhotos"][0],trashPhoto));
    NSDictionary *packed=[NSJSONSerialization JSONObjectWithData:out options:0 error:0];
    TEST(validPortableBackup(packed)&&photoReferences(packed).count==4&&[packed[@"localPictures"] count]==1);
    TEST([packed[@"adjustments"] isEqual:source[@"adjustments"]]);
    NSMutableDictionary *unpacked=[source mutableCopy];
    unpacked[@"localPictures"]=@{art:sample,receipt:sample,trashPhoto:sample};
    TEST(out.length<[NSJSONSerialization dataWithJSONObject:unpacked options:0 error:0].length);
    TEST(validPortableBackup(unpacked));
    [demoCardFiles removeObjectForKey:trashPhoto];TEST(!portableBackup(source));
    demoCardFiles=nil;
    for(NSString *key in @[@"backupCheck",@"backupVersion",@"localPictures",@"rows",@"trash",@"adjustments"]){
        NSMutableDictionary *broken=[packed mutableCopy];
        [broken removeObjectForKey:key];
        TEST(!validPortableBackup(broken)&&!restorePortableBackup(broken)&&!demoCardFiles.count&&!ROWS.count);
    }
    for(id invalid in @[@YES,@1.5,@"12",@(-1)]){
        NSMutableDictionary *bad=[live mutableCopy];bad[@"amount"]=invalid;
        NSMutableDictionary *candidate=[unpacked mutableCopy];candidate[@"rows"]=@[bad];
        TEST(!validPortableBackup(candidate));
    }
    for(NSDictionary *patch in @[
        @{@"wallet":@{@"坏数据":@{@"type":@[]}}},
        @{@"wallet":@{@"坏数据":@{@"paint":@"blue"}}},
        @{@"wallet":@{@"坏数据":@{@"statement":@{@"notify":@{}}}}},
        @{@"categoryPrefs":@{@"支出":@{@"餐饮":@{@"removed":@[]}}}},
        @{@"history":@[@{@"count":@1,@"updates":@[],@"date":@"2026-01-01 11:00:00",@"name":@"旧导入"}]},
        @{@"pendingExpenses":@{@"id":@2}},@{@"balances":@{@"现金":@0.5}}
    ]){
        NSMutableDictionary *candidate=[blankBook() mutableCopy];[candidate addEntriesFromDictionary:patch];
        TEST(!validPortableBackup(candidate)&&!portableBackup(candidate));
    }
    NSString *uuid=[packed[@"localPictures"] allKeys].firstObject;
    NSMutableDictionary *tampered=[packed mutableCopy];
    tampered[@"balances"]=@{@"测试卡":@131};TEST(!validPortableBackup(tampered));
    tampered=[packed mutableCopy];tampered[@"backupVersion"]=@2;TEST(!validPortableBackup(tampered));
    tampered=[unpacked mutableCopy];tampered[@"localPictures"]=@{uuid:@"not a picture"};
    TEST(!restorePortableBackup(tampered)&&!demoCardFiles.count);
    for(NSString *field in @[@"wallet",@"rows",@"trash",@"adjustments",@"balances",@"pendingExpenses",@"savingPlans",@"savingJournal",@"savingGoals",@"history"]){
        NSMutableDictionary *occupied=[blankBook() mutableCopy];
        occupied[field]=[source[field] count]?source[field]:@[@{}];Book=occupied;
        TEST(!canRestorePortableBackup()&&!restorePortableBackup(packed)&&Book==occupied);
    }
    for(NSDictionary *patch in @[
        @{@"extraCats":@{@"收入":@[@"工时"]}},@{@"extraItems":@{@"支出/交通":@[@"公交车"]}},
        @{@"categoryPrefs":@{@"支出":@{@"交通":@{@"name":@"通勤"}}}},@{@"myGames":@[@"演示"]},
        @{@"cardOrder":@[@"现金"]},@{@"account":@"现金"},@{@"budget":@100}
    ]){
        NSMutableDictionary *custom=[blankBook() mutableCopy];[custom addEntriesFromDictionary:patch];Book=custom;
        TEST(!canRestorePortableBackup()&&!restorePortableBackup(packed)&&Book==custom);
    }
    Book=blankBook();
    NSDictionary *expected=Book;
    NSMutableArray *staged=[NSMutableArray new];
    NSDictionary *draft=stageVerifiedRestore(packed,staged);
    TEST(draft&&staged.count==1&&demoCardFiles.count==1&&expected==Book);
    Book=[blankBook() mutableCopy];
    TEST(!finishVerifiedRestore(expected,draft,staged)&&!demoCardFiles.count&&!ROWS.count);
    staged=[NSMutableArray new];draft=stageVerifiedRestore(packed,staged);
    TEST(staged.count==1);
    ReadError=@"模拟提交失败";TEST(!finishVerifiedRestore(Book,draft,staged)&&!demoCardFiles.count&&!ROWS.count);ReadError=nil;
    NSMutableDictionary *seed=[blankBook() mutableCopy];
    seed[@"wallet"]=@{@"预置卡":@{@"type":@2,@"issuer":@"测试",@"paint":@2}};
    seed[@"debtBases"]=@{@"预置卡":@(-100)};seed[@"debtSeedVersions"]=@[@"seed"];Book=seed;
    BOOL (*priorSeedCheck)(NSDictionary *)=checkPersonalSeed;
    checkPersonalSeed=0;
    TEST(!canRestorePortableBackup());
    checkPersonalSeed=testSeedMatch;TEST(canRestorePortableBackup());
    seed[@"debtBases"]=@{@"预置卡":@(-101)};TEST(!canRestorePortableBackup());
    seed[@"debtBases"]=@{@"预置卡":@(-100)};
    ReadError=@"测试";TEST(!restorePortableBackup(packed)&&Book==seed&&!demoCardFiles.count);ReadError=nil;
    TEST(restorePortableBackup(packed)&&!Book[@"localPictures"]&&!Book[@"backupCheck"]&&!Book[@"backupVersion"]);
    TEST(!Book[@"debtBases"]&&!Book[@"wallet"][@"预置卡"]&&[Book[@"debtSeedVersions"] isEqual:@[@"seed"]]);
    TEST([Book[@"adjustments"] isEqual:source[@"adjustments"]]);
    TEST([Book[@"pendingExpenses"] isEqual:source[@"pendingExpenses"]]&&EQ(ROWS[0][@"note"],live[@"note"]));
    TEST(demoCardFiles.count==1&&photoReferences(Book).count==4);
    for(NSString *ref in photoReferences(Book))TEST(!EQ(ref,uuid)&&[readCardImage(ref) isEqualToData:jpeg]);
    Book=blankBook();demoCardFiles=nil;
    TEST(restorePortableBackup(unpacked)&&photoReferences(Book).count==4);
    Book=blankBook();demoCardFiles=nil;
    Book=seed;
    NSMutableDictionary *fromPriorInstall=[blankBook() mutableCopy];
    fromPriorInstall[@"debtSeedVersions"]=@[@"older",@"seed",@"seed"];
    TEST(restorePortableBackup(fromPriorInstall));
    TEST(([Book[@"debtSeedVersions"] isEqual:@[@"older",@"seed"]])&&!Book[@"wallet"]&&!Book[@"debtBases"]);
    Book=blankBook();
    checkPersonalSeed=priorSeedCheck;
    puts("PASS: full backup integrity, legacy JSON, deduplicated photos, trash, adjustments, replacement and restore protections");
    return 0;
}
