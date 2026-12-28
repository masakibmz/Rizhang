#pragma once
// A portable backup remains an ordinary shizhang-v1 JSON object. These two
// fields live only in the export. CRC32 detects accidental damage, not forgery.
extern unsigned long crc32(unsigned long,const unsigned char *,unsigned int);

static BOOL backupInteger(id value){
    if(![value isKindOfClass:[NSNumber class]])return NO;
#ifdef GNUSTEP
    if([value isKindOfClass:[@YES class]])return NO;
#endif
    char type=[value objCType][0];
    double n=[value doubleValue];
    return type!='c'&&type!='C'&&type!='B'&&n>=-9007199254740991.&&n<=9007199254740991.&&n==(double)N(value);
}
static BOOL validBackupBook(NSDictionary *snapshot){
    if(![snapshot isKindOfClass:[NSDictionary class]]||![NSJSONSerialization isValidJSONObject:snapshot]||
        !validBook(snapshot)||!backupInteger(snapshot[@"revision"])||N(snapshot[@"revision"])<0||
        !backupInteger(snapshot[@"budget"])||N(snapshot[@"budget"])<0)return NO;
    for(NSDictionary *item in snapshot[@"history"]){
        for(NSString *key in @[@"count",@"updates",@"paired",@"matched",@"total",@"fields",@"preserved",@"hydrate",@"revision"])
            if(item[key]&&(!backupInteger(item[key])||N(item[key])<0))return NO;
    }
    for(NSString *field in @[@"balances",@"debtBases"]){
        for(NSString *name in snapshot[field])
            if(!text(name).length||!backupInteger(snapshot[field][name]))return NO;
    }
    for(NSString *field in @[@"wallet",@"localPictures",@"categoryPrefs",@"extraCats",@"extraItems"])
        if(snapshot[field]&&![snapshot[field] isKindOfClass:[NSDictionary class]])return NO;
    for(NSString *scope in snapshot[@"categoryPrefs"]){
        NSDictionary *items=snapshot[@"categoryPrefs"][scope];
        if(![items isKindOfClass:[NSDictionary class]])return NO;
        for(NSString *key in items){
            NSDictionary *pref=items[key];
            if(![pref isKindOfClass:[NSDictionary class]]||
               (pref[@"name"]&&![pref[@"name"] isKindOfClass:[NSString class]])||
               (pref[@"removed"]&&![pref[@"removed"] isKindOfClass:[NSNumber class]]))return NO;
        }
    }
    for(NSString *field in @[@"extraCats",@"extraItems"]){
        for(NSString *scope in snapshot[field]){
            NSArray *values=snapshot[field][scope];if(![values isKindOfClass:[NSArray class]])return NO;
            for(id value in values)if(![value isKindOfClass:[NSString class]])return NO;
        }
    }
    for(NSString *field in @[@"cardOrder",@"myGames"]){
        if(snapshot[field]&&![snapshot[field] isKindOfClass:[NSArray class]])return NO;
        for(id value in snapshot[field])if(![value isKindOfClass:[NSString class]])return NO;
    }
    for(NSString *field in @[@"tint",@"hue",@"greenOut",@"fixedOrder",@"displaySoundVersion",@"maskAmounts",@"muteKeys",@"muteSaveFeedback",@"muteEffects",@"effectVolume"])
        if(snapshot[field]&&![snapshot[field] isKindOfClass:[NSNumber class]])return NO;
    for(NSString *name in snapshot[@"wallet"]){
        NSDictionary *spec=snapshot[@"wallet"][name];
        if(!name.length||![spec isKindOfClass:[NSDictionary class]])return NO;
        for(NSString *field in @[@"label",@"issuer",@"displayCurrency",@"cardDesign",@"cardArtwork"])
            if(spec[field]&&![spec[field] isKindOfClass:[NSString class]])return NO;
        for(NSString *field in @[@"type",@"paint",@"creditLimit"])
            if(spec[field]&&!backupInteger(spec[field]))return NO;
        if(spec[@"manual"]&&![spec[@"manual"] isKindOfClass:[NSNumber class]])return NO;
        NSString *key=photoKey(spec);
        if(key.length&&!validPhotoKey(key))return NO;
        NSDictionary *statement=spec[@"statement"];
        if(statement&&![statement isKindOfClass:[NSDictionary class]])return NO;
        for(NSString *field in @[@"id",@"due",@"since"])
            if(statement[field]&&![statement[field] isKindOfClass:[NSString class]])return NO;
        if(statement[@"notify"]&&![statement[@"notify"] isKindOfClass:[NSNumber class]])return NO;
        for(NSString *field in @[@"amount",@"day",@"dueDay"])
            if(statement[field]&&!backupInteger(statement[field]))return NO;
        if(N(statement[@"amount"])<0||N(statement[@"amount"])>999999999999LL)return NO;
        for(NSString *field in @[@"day",@"dueDay"])
            if(N(statement[field])<0||N(statement[field])>31)return NO;
    }
    for(NSString *key in snapshot[@"pendingExpenses"]){
        double flag=[snapshot[@"pendingExpenses"][key] doubleValue];if(flag!=0&&flag!=1)return NO;
    }
    for(NSDictionary *entry in snapshot[@"adjustments"])
        for(NSString *key in @[@"before",@"after",@"delta"])if(!backupInteger(entry[key]))return NO;
    for(NSDictionary *goal in snapshot[@"savingGoals"])if(!backupInteger(goal[@"target"]))return NO;
    for(NSDictionary *plan in snapshot[@"savingPlans"]){
        if(!backupInteger(plan[@"amount"])||!backupInteger(plan[@"cycle"])||!validLedgerStamp(plan[@"first"]))return NO;
        if(plan[@"next"]&&![plan[@"next"] isKindOfClass:[NSString class]])return NO;
        if(text(plan[@"next"]).length&&!validLedgerStamp(plan[@"next"]))return NO;
    }
    for(NSDictionary *event in snapshot[@"savingJournal"])
        if(!backupInteger(event[@"delta"])||!validLedgerStamp(event[@"date"]))return NO;
    for(NSString *field in @[@"rows",@"trash"]){
        for(NSDictionary *row in snapshot[field]){
            if(!validLedgerStamp(row[@"date"]))return NO;
            for(NSString *key in @[@"amount",@"coupon",@"fee"])if(!backupInteger(row[key]))return NO;
            for(NSString *key in @[@"accountUse",@"savingsFlow",@"edited",@"external"])
                if(row[key]&&![row[key] isKindOfClass:[NSNumber class]])return NO;
            for(NSString *key in @[@"localID",@"statementID"])
                if(row[key]&&![row[key] isKindOfClass:[NSString class]])return NO;
            for(id key in row[@"receiptPhotos"])if(!validPhotoKey(text(key)))return NO;
        }
    }
    return YES;
}

// Encode object keys in a fixed order and delimit each value by its type and
// length. Input key order, pretty printing and escaped Unicode do not matter.
static void backupToken(unsigned long *sum,unsigned char type,unsigned long long value){
    unsigned char token[9]={type};
    for(int i=0;i<8;i++)token[i+1]=(unsigned char)(value>>(8*i));
    *sum=crc32(*sum,token,sizeof token);
}
static BOOL foldBackupValue(id value,unsigned long *sum,NSUInteger *size,int depth){
    if(depth>32||*size>=RZMaxBackup)return NO;
    (*size)++;
    if([value isKindOfClass:[NSDictionary class]]){
        NSDictionary *dict=value;
        backupToken(sum,'{',dict.count);
        NSArray *keys=[dict.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
            return [a compare:b];
        }];
        for(NSString *key in keys){
            if(!foldBackupValue(key,sum,size,depth+1)||!foldBackupValue(dict[key],sum,size,depth+1))return NO;
        }
    }else if([value isKindOfClass:[NSArray class]]){
        backupToken(sum,'[',[(NSArray *)value count]);
        for(id element in value)@autoreleasepool{
            if(!foldBackupValue(element,sum,size,depth+1))return NO;
        }
    }else if([value isKindOfClass:[NSString class]]){
        @autoreleasepool{
            NSData *raw=[value dataUsingEncoding:4];
            if(!raw||raw.length>RZMaxBackup-*size)return NO;
            *size+=raw.length;backupToken(sum,'s',raw.length);
            if(raw.length)*sum=crc32(*sum,raw.bytes,(unsigned int)raw.length);
        }
    }else if([value isKindOfClass:[NSNumber class]]){
        // JSON parsers may use different NSNumber storage for the same value.
        union {double number;unsigned long long bits;} n;
        n.number=[value doubleValue];if(!n.number)n.number=0;
        backupToken(sum,'n',n.bits);
    }else backupToken(sum,'0',0);
    return YES;
}
static NSString *backupCheck(NSDictionary *payload){
    unsigned long sum=0;NSUInteger size=0;
    if(!foldBackupValue(payload,&sum,&size,0))return nil;
    return F(@"crc32-%08lx",sum);
}

static BOOL validBackupJPEG(NSData *data){
    if(!validPhotoBytes(data))return NO;
#if !defined(GNUSTEP)
    UIImage *image=[UIImage imageWithData:data];
    if(!image||image.size.width<1||image.size.height<1||image.size.width>1800||image.size.height>1800)return NO;
    if(![image imageByPreparingThumbnailOfSize:(CGSize){32,32}])return NO;
#endif
    return YES;
}
static NSData *decodeBackupPhoto(NSString *encoded){
    if(!text(encoded).length||encoded.length%4||encoded.length>((RZMaxCardImage+2)/3)*4)return nil;
    NSData *data=[[NSData alloc]initWithBase64EncodedString:encoded options:0];
    return validBackupJPEG(data)&&EQ([data base64EncodedStringWithOptions:0],encoded)?data:nil;
}
static BOOL validPortableBackup(NSDictionary *backup){
    if(!validBackupBook(backup))return NO;
    if(backup[@"backupVersion"]||backup[@"backupCheck"]){
        if(!backupInteger(backup[@"backupVersion"])||N(backup[@"backupVersion"])!=1||!text(backup[@"backupCheck"]).length)return NO;
        NSMutableDictionary *payload=[backup mutableCopy];
        [payload removeObjectForKey:@"backupCheck"];
        if(!EQ(backupCheck(payload),backup[@"backupCheck"]))return NO;
    }
    NSDictionary *pictures=backup[@"localPictures"];
    NSMutableDictionary *seen=[NSMutableDictionary new];
    NSUInteger bytes=0;
    for(NSString *key in photoReferences(backup))@autoreleasepool{
        if(seen[key])continue;
        NSString *encoded=text(pictures[key]);
        if(encoded.length>RZMaxBackup-bytes||!decodeBackupPhoto(encoded))return NO;
        bytes+=encoded.length;seen[key]=@YES;
    }
    return pictures.count==seen.count;
}

// Both export deduplication and restore remapping update every reference,
// including receipts kept solely by a soft-deleted transaction.
static void remapBackupPictures(NSMutableDictionary *draft,NSDictionary *mapping){
    if(!mapping.count)return;
    NSMutableDictionary *wallet=[draft[@"wallet"] mutableCopy];
    for(NSString *name in wallet.allKeys){
        NSString *key=photoKey(wallet[name]);if(!mapping[key])continue;
        NSMutableDictionary *spec=[wallet[name] mutableCopy];
        spec[@"cardArtwork"]=mapping[key];wallet[name]=spec;
    }
    if(wallet.count)draft[@"wallet"]=wallet;
    for(NSString *field in @[@"rows",@"trash"]){
        NSMutableArray *rows=[draft[field] mutableCopy];
        for(NSUInteger i=0;i<rows.count;i++){
            NSArray *old=rows[i][@"receiptPhotos"];if(!old.count)continue;
            NSMutableArray *updated=[NSMutableArray new];
            for(NSString *key in old)[updated addObject:mapping[key]?:key];
            NSMutableDictionary *entry=[rows[i] mutableCopy];
            entry[@"receiptPhotos"]=updated;rows[i]=entry;
        }
        if(rows.count)draft[field]=rows;
    }
}
static NSData *portableBackup(NSDictionary *snapshot){
    if(!validBackupBook(snapshot))return nil;
    NSMutableDictionary *draft=[snapshot mutableCopy],*images=[NSMutableDictionary new];
    [draft removeObjectForKey:@"backupCheck"];[draft removeObjectForKey:@"localPictures"];
    NSMutableDictionary *same=[NSMutableDictionary new],*mapping=[NSMutableDictionary new];
    NSUInteger bytes=0;
    for(NSString *key in photoReferences(snapshot))@autoreleasepool{
        if(images[key]||mapping[key])continue;
        NSData *data=readCardImage(key);if(!validBackupJPEG(data))return nil;
        NSString *encoded=[data base64EncodedStringWithOptions:0];if(!encoded.length)return nil;
        // Size and CRC only narrow candidates. Compare actual bytes before
        // sharing a reference, so a collision cannot replace a receipt.
        if(data.length>=128){
            NSString *fingerprint=F(@"%lu/%lu",(unsigned long)data.length,crc32(0,data.bytes,(unsigned int)data.length));
            NSString *prior=same[fingerprint];
            if(prior&&EQ(images[prior],encoded)){mapping[key]=prior;continue;}
            same[fingerprint]=key;
        }
        if(encoded.length>RZMaxBackup-bytes)return nil;
        bytes+=encoded.length;images[key]=encoded;
    }
    remapBackupPictures(draft,mapping);
    if(images.count)draft[@"localPictures"]=images;
    draft[@"backupVersion"]=@1;
    NSString *check=backupCheck(draft);if(!check)return nil;
    draft[@"backupCheck"]=check;
    // JSON permits unescaped slashes. Avoid the extra bytes in Base64 JPEGs.
#ifdef GNUSTEP
    NSUInteger options=0;
#else
    NSUInteger options=1<<3; // NSJSONWritingWithoutEscapingSlashes
#endif
    NSData *output=[NSJSONSerialization dataWithJSONObject:draft options:options error:0];
    return output.length&&output.length<=RZMaxBackup?output:nil;
}

static BOOL (*checkPersonalSeed)(NSDictionary *book);
// Only the untouched personal-install seed may coexist with a restore.
// User-created accounts, photos and reserved funds are data, even with no rows.
static BOOL canRestorePortableBackup(void){
    if(ReadError||!Book||(Book[@"wallet"]&&![Book[@"wallet"] isKindOfClass:[NSDictionary class]]))return NO;
    if(N(Book[@"budget"])||text(Book[@"account"]).length)return NO;
    for(NSString *field in @[@"rows",@"trash",@"adjustments",@"history",@"savingJournal",@"savingGoals",@"savingPlans",
                             @"removedAccounts",@"purgedAccounts",@"pendingExpenses",@"balances",@"extraCats",@"extraItems",@"categoryPrefs",
                             @"myGames",@"cardOrder",@"hiddenCards",@"worthExcluded"]){
        id value=Book[field];
        if(value&&(![value respondsToSelector:@selector(count)]||[value count]))return NO;
    }
    NSDictionary *wallet=dictOrEmpty(Book[@"wallet"]),*debt=dictOrEmpty(Book[@"debtBases"]);
    if(!wallet.count&&!debt.count)return YES;
    if(!arrayOrEmpty(Book[@"debtSeedVersions"]).count||wallet.count!=debt.count)return NO;
    for(NSString *key in wallet){
        NSDictionary *spec=dictOrEmpty(wallet[key]);
        if(!backupInteger(debt[key])||!backupInteger(spec[@"type"])||!backupInteger(spec[@"paint"])||
           !text(spec[@"issuer"]).length||(N(spec[@"type"])!=2&&N(spec[@"type"])!=4))return NO;
        for(NSString *field in spec)if(![@[@"type",@"paint",@"issuer"] containsObject:field])return NO;
    }
    return checkPersonalSeed&&checkPersonalSeed(Book);
}
// Only call this with the immutable result of checkedPortableJSON. Stage
// fresh file names off the main thread, keeping the current ledger untouched.
// On failure the caller owns cleanup of everything appended to created.
static NSDictionary *stageVerifiedRestore(NSDictionary *backup,NSMutableArray *created){
    if(!backup||!created)return nil;
    NSDictionary *photos=backup[@"localPictures"];
    NSMutableDictionary *draft=[backup mutableCopy],*keys=[NSMutableDictionary new];
    for(NSString *field in @[@"localPictures",@"backupCheck",@"backupVersion"])[draft removeObjectForKey:field];
    for(NSString *key in photos)@autoreleasepool{
        NSData *data=[[NSData alloc]initWithBase64EncodedString:photos[key] options:0];
        NSString *fresh=writeCardImage(data);if(!fresh)return nil;
        [created addObject:fresh];keys[key]=fresh;
    }
    remapBackupPictures(draft,keys);
    return [draft copy];
}
// Publish on the main thread only if this is still the ledger the user saw.
static BOOL finishVerifiedRestore(NSDictionary *expected,NSDictionary *draft,NSArray *created){
    if(draft&&expected==Book&&canRestorePortableBackup()){
        // Keep only the fact that the local install has already applied a
        // personal seed. Never copy its accounts or amounts into a restore.
        NSArray *used=arrayOrEmpty(expected[@"debtSeedVersions"]);
        if(used.count){
            NSMutableArray *versions=[NSMutableArray new];
            for(NSArray *source in @[arrayOrEmpty(draft[@"debtSeedVersions"]),used])
                for(NSString *token in source)if(![versions containsObject:token])[versions addObject:token];
            NSMutableDictionary *next=[draft mutableCopy];
            next[@"debtSeedVersions"]=[versions copy];draft=next;
        }
        if(replaceLedger(draft))return YES;
    }
    discardDraftFiles(created);return NO;
}
static BOOL restorePortableBackup(NSDictionary *backup){
    NSDictionary *expected=Book;
    if(!canRestorePortableBackup()||!validPortableBackup(backup))return NO;
    NSMutableArray *created=[NSMutableArray new];
    NSDictionary *draft=stageVerifiedRestore(backup,created);
    return finishVerifiedRestore(expected,draft,created);
}
