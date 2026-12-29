#pragma once
// Only the index selects a directory. Backup contents, display names and
// deep links must never become path components.
static NSString *ActiveBookID;
static NSDictionary *BookIndex;
static long BookEpoch;
static void (*ledgerDidSwitch)(void);
static BOOL (*ledgerCanSwitch)(void);
static BOOL validLedgerID(NSString *uid){
    return EQ(text(uid),@"default")||(text(uid).length==36&&EQ([[[NSUUID alloc]initWithUUIDString:uid] UUIDString],uid));
}
static NSURL *directoryForBook(NSString *uid){
    return validLedgerID(uid)?[LedgerDirectory URLByAppendingPathComponent:uid]:nil;
}
static NSURL *activeLedgerDirectory(void){
    return ActiveBookID?directoryForBook(ActiveBookID):LedgerDirectory;
}
static NSString *bookPreference(NSString *key){
    return !ActiveBookID||EQ(ActiveBookID,@"default")?key:F(@"%@.%@",key,ActiveBookID);
}
static NSURL *slotIn(NSURL *folder,long revision){
    return [folder URLByAppendingPathComponent:F(@"slot%ld.json",revision%2)];
}
static NSURL *slot(long revision){return slotIn(activeLedgerDirectory(),revision);}
static NSDictionary *bookMetadata(NSDictionary *index,NSString *uid){
    for(NSDictionary *item in index[@"books"])if(EQ(item[@"id"],uid))return item;
    return nil;
}
static NSString *ledgerName(NSString *s){
    return [text(s) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
}
static BOOL validBookIndex(id index){
    if(![index isKindOfClass:[NSDictionary class]]||![index[@"books"] isKindOfClass:[NSArray class]]||
       !validLedgerID(index[@"activeBookId"]))return NO;
    NSMutableSet *ids=[NSMutableSet new],*names=[NSMutableSet new];
    for(NSDictionary *item in index[@"books"]){
        if(![item isKindOfClass:[NSDictionary class]])return NO;
        NSString *uid=item[@"id"],*name=ledgerName(item[@"name"]);
        if(!validLedgerID(uid)||[ids containsObject:uid]||!name.length||name.length>32||
           !EQ(name,item[@"name"])||[names containsObject:name]||!EQ(text(item[@"baseCurrency"]),@"CNY")||
           !validLedgerStamp(item[@"createdAt"]))return NO;
        [ids addObject:uid];[names addObject:name];
    }
    return [ids containsObject:@"default"]&&[ids containsObject:index[@"activeBookId"]];
}
static NSDictionary *readBookJSON(NSURL *url){
    NSData *bytes=[NSData dataWithContentsOfURL:url];
    return bytes.length?[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0]:nil;
}
static BOOL writeBookJSON(NSDictionary *object,NSURL *url){
    NSData *bytes=[NSJSONSerialization dataWithJSONObject:object options:0 error:0];
    return bytes&&[bytes writeToURL:url atomically:YES]&&[bytes isEqualToData:[NSData dataWithContentsOfURL:url]];
}
static BOOL publishBookIndex(NSDictionary *index){
    if(!validBookIndex(index))return NO;
    NSURL *url=[LedgerDirectory URLByAppendingPathComponent:@"books.json"];
    if(!writeBookJSON(index,url))return NO;
    // A second copy can recover the list if the primary becomes unreadable.
    writeBookJSON(index,[LedgerDirectory URLByAppendingPathComponent:@"books.recovery.json"]);
    BookIndex=index;
    return YES;
}
static NSDictionary *readLedgerSlots(NSURL *directory){
    NSDictionary *best=nil;
    for(int i=0;i<2;i++)@autoreleasepool{
        NSDictionary *candidate=readBookJSON(slotIn(directory,i));
        if(validBook(candidate)&&N(candidate[@"revision"])>=0&&
           (!best||N(candidate[@"revision"])>N(best[@"revision"])))best=candidate;
    }
    if(best&&(!best[@"baseCurrency"]||!best[@"fxRates"]||![best[@"displaySoundVersion"] isEqual:@1])){
        NSMutableDictionary *defaults=[best mutableCopy];
        applyDisplaySoundDefaults(defaults);
        if(!best[@"baseCurrency"])defaults[@"baseCurrency"]=@"CNY";
        if(!best[@"fxRates"])defaults[@"fxRates"]=[NSDictionary new];
        return [defaults copy];
    }
    return best;
}
static NSDictionary *newBookMetadata(NSString *uid,NSString *name){
    return @{@"id":uid,@"name":name,@"baseCurrency":@"CNY",@"icon":@"book.closed",
             @"createdAt":stamp([NSDate date])};
}
static BOOL copyLegacyFile(NSURL *original,NSURL *copy){
    NSData *bytes=[NSData dataWithContentsOfURL:original];
    return bytes&&[bytes writeToURL:copy atomically:YES]&&[bytes isEqualToData:[NSData dataWithContentsOfURL:copy]];
}
// Stage everything in a fresh directory. A failed launch never modifies
// the old slots, archives or photos, even if only one old slot was valid.
static BOOL migrateDefaultLedger(void){
    NSFileManager *fs=[NSFileManager defaultManager];
    NSURL *folder=directoryForBook(@"default");
    if([fs fileExistsAtPath:folder.path])return readLedgerSlots(folder)!=nil;
    NSArray *files=[fs contentsOfDirectoryAtPath:LedgerDirectory.path error:0];
    if(!files)return NO;
    NSURL *stage=[LedgerDirectory URLByAppendingPathComponent:F(@".migrate-%@",[[NSUUID UUID] UUIDString])];
    if(![fs createDirectoryAtURL:stage withIntermediateDirectories:NO attributes:nil error:0])return NO;
    BOOL ok=YES,found=NO;
    for(int k=0;k<2&&ok;k++){
        NSString *name=F(@"ledger-%d.json",k);
        if(![files containsObject:name])continue;
        found=YES;
        ok=copyLegacyFile([LedgerDirectory URLByAppendingPathComponent:name],slotIn(stage,k));
    }
    if(ok&&!found)ok=writeBookJSON(blankBook(),slotIn(stage,0));
    if(ok)ok=readLedgerSlots(stage)!=nil;
    for(NSString *name in files)@autoreleasepool{
        if(!ok)break;
        NSURL *old=[LedgerDirectory URLByAppendingPathComponent:name],*target=[stage URLByAppendingPathComponent:name];
        if([name hasPrefix:@"pass-"]&&[name hasSuffix:@".jpg"]&&name.length==45){
            NSString *photo=piece(name,5,36);
            if(EQ([[[NSUUID alloc]initWithUUIDString:photo] UUIDString],photo))ok=copyLegacyFile(old,target);
        }
        if(EQ(name,@"LocalArchives")){
            NSArray *archives=[fs contentsOfDirectoryAtPath:old.path error:0];
            ok=archives&&[fs createDirectoryAtURL:target withIntermediateDirectories:NO attributes:nil error:0];
            for(NSString *file in archives)@autoreleasepool{
                if(!ok)break;
                if([file hasSuffix:@".rzb"])ok=copyLegacyFile([old URLByAppendingPathComponent:file],[target URLByAppendingPathComponent:file]);
            }
        }
    }
    if(ok&&[fs moveItemAtURL:stage toURL:folder error:0])return YES;
    [fs removeItemAtURL:stage error:0];return NO;
}
// The primary index is the commit point. A directory renamed just before
// an interruption can either be restored or safely unlinked on next launch.
static NSString *const deletionPrefix=@".deleting-";
static NSURL *bookDeletionStage(NSString *uid){
    if(!validLedgerID(uid)||EQ(uid,@"default"))return nil;
    return [LedgerDirectory URLByAppendingPathComponent:F(@"%@%@",deletionPrefix,uid)];
}
static void finishBookRemoval(NSString *uid){
    NSURL *stage=bookDeletionStage(uid);
    if(!stage||!BookIndex||bookMetadata(BookIndex,uid))return;
    NSUserDefaults *prefs=[NSUserDefaults standardUserDefaults];
    NSString *suffix=F(@".%@",uid);
    for(NSString *key in [prefs dictionaryRepresentation])
        if([key hasSuffix:suffix])[prefs removeObjectForKey:key];
    // A failed unlink leaves only the private staging name for a retry.
    [[NSFileManager defaultManager] removeItemAtURL:stage error:0];
}
static void recoverBookRemovals(void){
    NSFileManager *fs=[NSFileManager defaultManager];
    for(NSString *name in [fs contentsOfDirectoryAtPath:LedgerDirectory.path error:0]){
        if(![name hasPrefix:deletionPrefix])continue;
        NSString *uid=[name substringFromIndex:deletionPrefix.length];
        NSURL *stage=bookDeletionStage(uid);
        if(!stage)continue;
        if(!bookMetadata(BookIndex,uid)){finishBookRemoval(uid);continue;}
        NSURL *folder=directoryForBook(uid);
        if(![fs fileExistsAtPath:folder.path]&&[fs moveItemAtURL:stage toURL:folder error:0])
            writeBookJSON(BookIndex,[LedgerDirectory URLByAppendingPathComponent:@"books.recovery.json"]);
    }
}
static BOOL openBookDirectory(void){
    NSURL *primary=[LedgerDirectory URLByAppendingPathComponent:@"books.json"];
    NSURL *recovery=[LedgerDirectory URLByAppendingPathComponent:@"books.recovery.json"];
    NSFileManager *fs=[NSFileManager defaultManager];
    NSDictionary *index=readBookJSON(primary);
    if(!validBookIndex(index)){
        if([fs fileExistsAtPath:primary.path]||[fs fileExistsAtPath:recovery.path]){
            index=readBookJSON(recovery);
            if(!validBookIndex(index)||!writeBookJSON(index,primary))return NO;
        }else{
            if(!migrateDefaultLedger())return NO;
            index=@{@"activeBookId":@"default",@"books":@[newBookMetadata(@"default",@"默认账本")]};
            if(!publishBookIndex(index))return NO;
        }
    }
    // Preserve the directory list in read-only mode if one particular
    // book is damaged. A verified sibling can still be opened.
    BookIndex=index;ActiveBookID=index[@"activeBookId"];
    recoverBookRemovals();
    NSDictionary *loaded=readLedgerSlots(directoryForBook(ActiveBookID));
    if(!loaded)return NO;
    Book=loaded;ReadError=nil;BookEpoch++;Hidden=amountsHidden(Book);
    return YES;
}
static void useLoadedBook(NSString *uid,NSDictionary *loaded){
    ActiveBookID=uid;Book=loaded;ReadError=nil;Generation++;BookEpoch++;Day=today();Hidden=amountsHidden(Book);
    if(ledgerDidSwitch)ledgerDidSwitch();
}
static BOOL activateBook(NSString *uid,NSArray *books){
    if(Demo||!BookIndex||!validLedgerID(uid)||(ledgerCanSwitch&&!ledgerCanSwitch()))return NO;
    NSDictionary *index=@{@"activeBookId":uid,@"books":books};
    if(!validBookIndex(index))return NO;
    NSDictionary *loaded=readLedgerSlots(directoryForBook(uid));
    if(!loaded||!publishBookIndex(index))return NO;
    useLoadedBook(uid,loaded);
    return YES;
}
static BOOL switchLedgerBook(NSString *uid){
    if(!bookMetadata(BookIndex,uid))return NO;
    return (!ReadError&&EQ(uid,ActiveBookID))||activateBook(uid,BookIndex[@"books"]);
}
static BOOL createLedgerBook(NSString *name){
    if(Demo||ReadError||!BookIndex||(ledgerCanSwitch&&!ledgerCanSwitch()))return NO;
    NSString *uid=[[NSUUID UUID] UUIDString];
    NSArray *books=[BookIndex[@"books"] arrayByAddingObject:newBookMetadata(uid,ledgerName(name))];
    if(!validBookIndex(@{@"activeBookId":uid,@"books":books}))return NO;
    NSURL *dir=directoryForBook(uid);
    if(![[NSFileManager defaultManager] createDirectoryAtURL:dir withIntermediateDirectories:NO attributes:nil error:0]||
       !writeBookJSON(blankBook(),slotIn(dir,0)))return NO;
    return activateBook(uid,books);
}
static BOOL renameLedgerBook(NSString *uid,NSString *name){
    if(Demo||ReadError||!bookMetadata(BookIndex,uid))return NO;
    NSMutableArray *books=[NSMutableArray new];
    for(NSDictionary *item in BookIndex[@"books"]){
        NSMutableDictionary *copy=[item mutableCopy];
        if(EQ(item[@"id"],uid))copy[@"name"]=ledgerName(name);
        [books addObject:[copy copy]];
    }
    if(!publishBookIndex(@{@"activeBookId":ActiveBookID,@"books":[books copy]}))return NO;
    Generation++;return YES;
}
static BOOL canDeleteLedgerBook(NSString *uid){
    return !Demo&&!ReadError&&LedgerDirectory&&[BookIndex[@"books"] count]>1&&
        validLedgerID(uid)&&!EQ(uid,@"default")&&bookMetadata(BookIndex,uid);
}
static BOOL deleteLedgerBook(NSDictionary *expected,NSString *uid){
    if(expected!=BookIndex||!canDeleteLedgerBook(uid)||(ledgerCanSwitch&&!ledgerCanSwitch()))return NO;
    NSURL *primary=[LedgerDirectory URLByAppendingPathComponent:@"books.json"];
    NSURL *recovery=[LedgerDirectory URLByAppendingPathComponent:@"books.recovery.json"];
    if(![readBookJSON(primary) isEqual:expected]||!EQ(ActiveBookID,expected[@"activeBookId"]))return NO;
    BOOL current=EQ(uid,ActiveBookID);
    NSString *nextID=current?nil:ActiveBookID;
    NSDictionary *loaded=nil;
    NSMutableArray *remaining=[NSMutableArray new];
    for(NSDictionary *item in expected[@"books"]){
        NSString *key=item[@"id"];if(EQ(key,uid))continue;
        [remaining addObject:item];
        if(!nextID){
            loaded=readLedgerSlots(directoryForBook(key));
            if(loaded)nextID=key;
        }
    }
    if(!nextID)return NO;
    NSDictionary *next=@{@"activeBookId":nextID,@"books":[remaining copy]};
    if(!validBookIndex(next))return NO;
    NSFileManager *fs=[NSFileManager defaultManager];
    NSURL *dir=directoryForBook(uid),*stage=bookDeletionStage(uid);
    if(![fs moveItemAtURL:dir toURL:stage error:0])return NO;
    // Both copies must exclude the removed book before its bytes are erased.
    if(!writeBookJSON(next,recovery)||!writeBookJSON(next,primary)){
        BOOL restored=[fs moveItemAtURL:stage toURL:dir error:0];
        writeBookJSON(expected,recovery);
        if(!restored||(![readBookJSON(primary) isEqual:expected]&&!writeBookJSON(expected,primary)))
            ReadError=@"账本索引未恢复，已暂停写入。请重启日账检查。";
        return NO;
    }
    BookIndex=next;
    finishBookRemoval(uid);
    if(current)useLoadedBook(nextID,loaded);else Generation++;
    return YES;
}
