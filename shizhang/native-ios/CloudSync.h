#pragma once
// Foundation-only merge layer shared by the private CloudKit zone and
// document picker. No I/O, credentials, timers or mutable globals here.
static NSString *cloudScope(NSDictionary *snapshot,NSString *localID){
    return validLedgerID(snapshot[@"cloudBookId"])?snapshot[@"cloudBookId"]:localID;
}
static NSDictionary *cloudRecord(NSString *uid,NSDictionary *row,NSDictionary *version){
    NSMutableDictionary *v=[(version?:legacyVersion(row)) mutableCopy];
    [v removeObjectForKey:@"changedIn"]; // local cursor never crosses devices
    NSMutableDictionary *record=[@{@"id":uid,@"version":[v copy]} mutableCopy];
    if(!v[@"deletedAt"]&&row){
        NSMutableDictionary *payload=[row mutableCopy];
        // File UUIDs and the entire imported source spreadsheet stay local.
        for(NSString *field in @[@"receiptPhotos",@"source",@"trashPosition"])[payload removeObjectForKey:field];
        record[@"row"]=[payload copy];
    }
    return [record copy];
}
static NSArray *cloudRecords(NSDictionary *snapshot,NSInteger after){
    NSMutableArray *result=[NSMutableArray new];
    NSDictionary *versions=snapshot[@"syncVersions"];
    NSMutableSet *seen=[NSMutableSet new];
    for(NSString *field in @[@"rows",@"trash"])for(NSDictionary *r in snapshot[field]){
        NSString *uid=r[@"id"];NSDictionary *version=versions[uid];
        [seen addObject:uid];
        if(after>=0&&N(version[@"changedIn"])<=after)continue;
        [result addObject:cloudRecord(uid,r,version)];
    }
    for(NSString *uid in versions){
        NSDictionary *version=versions[uid];
        if([seen containsObject:uid]||!version[@"deletedAt"]||(after>=0&&N(version[@"changedIn"])<=after))continue;
        [result addObject:cloudRecord(uid,nil,version)];
    }
    return [result copy];
}
static BOOL validCloudRecords(NSArray *records){
    if(![records isKindOfClass:[NSArray class]]||records.count>250000)return NO;
    NSMutableSet *seen=[NSMutableSet new];
    NSMutableArray *rows=[NSMutableArray new];
    for(NSDictionary *change in records){
        if(![change isKindOfClass:[NSDictionary class]])return NO;
        NSString *uid=text(change[@"id"]);
        NSDictionary *version=change[@"version"],*row=change[@"row"];
        if(!uid.length||[seen containsObject:uid]||!validSyncVersion(version)||version[@"changedIn"])return NO;
        [seen addObject:uid];
        if(version[@"deletedAt"]){if(row)return NO;continue;}
        if(![row isKindOfClass:[NSDictionary class]]||!EQ(text(row[@"id"]),uid)||row[@"source"]||row[@"receiptPhotos"]||
           row[@"trashPosition"]||row[@"deletedAt"])return NO;
        [rows addObject:row];
    }
    NSMutableDictionary *book=[blankBook() mutableCopy];book[@"rows"]=rows;
    return validBackupBook(book);
}
// Order changes consistently even if both devices edited in the same
// millisecond. Purge dominates a retained copy of the same deletion.
static NSInteger compareCloudRecord(NSDictionary *left,NSDictionary *right){
    if(!right)return 1;
    NSDictionary *a=left[@"version"],*b=right[@"version"];
    for(NSString *key in @[@"cycle",@"purged",@"updatedAt",@"revision"]){
        NSInteger x=N(a[key]),y=N(b[key]);
        if(x!=y)return x>y?1:-1;
    }
    NSInteger order=[text(a[@"event"]) compare:text(b[@"event"])];
    if(order||[left isEqual:right])return order;
    // Legacy rows predate event IDs. Pick the same winner in either order.
    return [backupCheck(left) compare:backupCheck(right)];
}
static NSDictionary *cloudMergePlan(NSDictionary *snapshot,NSArray *changes){
    if(!validBook(snapshot)||!validCloudRecords(changes))return nil;
    NSMutableDictionary *versions=[dictOrEmpty(snapshot[@"syncVersions"]) mutableCopy];
    NSDictionary *local=cloudRowsByID(snapshot);
    NSMutableDictionary *updates=[NSMutableDictionary new];
    NSInteger additions=0,edits=0,deletions=0,retained=0;
    for(NSDictionary *incoming in changes)@autoreleasepool{
        NSString *uid=incoming[@"id"];
        NSDictionary *old=local[uid],*prior=versions[uid],*remote=incoming[@"version"];
        NSDictionary *current=(old||prior)?cloudRecord(uid,old,prior):nil;
        NSInteger order=compareCloudRecord(incoming,current);
        if(order<=0){if(order<0)retained++;continue;}
        NSMutableDictionary *v=[remote mutableCopy];
        v[@"changedIn"]=@(N(snapshot[@"revision"])+1);
        versions[uid]=[v copy];updates[uid]=incoming;
        if(remote[@"deletedAt"])deletions++;
        else if(old&&!old[@"deletedAt"])edits++;
        else additions++;
    }
    if(!updates.count)return @{@"patch":[NSDictionary new],@"changed":@0,@"added":@0,@"edited":@0,@"deleted":@0,@"kept":@(retained)};
    NSMutableArray *live=[NSMutableArray new],*trash=[NSMutableArray new];
    // Preserve local equal-time order and local-only attachments. A deletion
    // of an unknown row still reserves its ID without downloading its data.
    for(NSString *field in @[@"rows",@"trash"])for(NSDictionary *old in snapshot[field]){
        NSString *uid=old[@"id"];NSDictionary *change=updates[uid];
        if(!change){[(old[@"deletedAt"]?trash:live) addObject:old];continue;}
        NSDictionary *v=change[@"version"];
        if(v[@"purged"])continue;
        NSMutableDictionary *copy=[(change[@"row"]?:old) mutableCopy];
        if(v[@"deletedAt"]){
            copy[@"deletedAt"]=v[@"deletedAt"];[trash addObject:[copy copy]];
        }else{
            for(NSString *k in @[@"receiptPhotos",@"source"])if(old[k])copy[k]=old[k];
            [live addObject:[copy copy]];
        }
    }
    for(NSDictionary *change in changes)if(updates[change[@"id"]]&&!local[change[@"id"]]&&change[@"row"])
        [live addObject:change[@"row"]];
    // Never publish a partial import that strands an existing refund.
    NSMutableDictionary *parents=[NSMutableDictionary new];
    for(NSDictionary *row in live)parents[row[@"id"]]=row;
    for(NSDictionary *row in live){
        NSString *ref=text(row[@"ref"]);
        if(!ref.length)continue;
        if(versions[ref][@"deletedAt"]||(!parents[ref]&&updates[row[@"id"]])||
           (EQ(row[@"type"],@"退款")&&parents[ref]&&!EQ(parents[ref][@"type"],@"支出")))return nil;
    }
    NSMutableDictionary *patch=[@{@"rows":sortedRows(live),@"trash":[trash copy],@"syncVersions":[versions copy]} mutableCopy];
    if([snapshot[@"pendingExpenses"] count]){
        NSMutableDictionary *remaining=[snapshot[@"pendingExpenses"] mutableCopy];
        for(NSString *uid in updates)if(versions[uid][@"purged"]){
            [remaining removeObjectForKey:uid];
            NSString *alias=text(local[uid][@"localID"]);
            if(alias.length)[remaining removeObjectForKey:alias];
        }
        if(remaining.count!=[snapshot[@"pendingExpenses"] count])patch[@"pendingExpenses"]=[remaining copy];
    }
    NSMutableDictionary *check=[snapshot mutableCopy];[check addEntriesFromDictionary:patch];
    if(!validBook(check))return nil;
    return @{@"patch":patch,@"changed":@(updates.count),@"added":@(additions),@"edited":@(edits),
             @"deleted":@(deletions),@"kept":@(retained)};
}
// A changed server record can lose to a newer local edit even if that
// edit predates the last successful cursor. Re-send that winner as well.
static NSArray *cloudOutgoing(NSDictionary *merged,NSArray *received,NSInteger cursor){
    NSMutableDictionary *pending=[NSMutableDictionary new],*incoming=[NSMutableDictionary new];
    for(NSDictionary *record in received)incoming[record[@"id"]]=record;
    for(NSDictionary *record in cloudRecords(merged,cursor)){
        NSString *uid=record[@"id"];
        if(compareCloudRecord(record,incoming[uid])>0)pending[uid]=record;
    }
    if(received.count){
        NSDictionary *rows=cloudRowsByID(merged);
        for(NSDictionary *change in received){
            NSString *uid=change[@"id"];
            NSDictionary *local=cloudRecord(uid,rows[uid],merged[@"syncVersions"][uid]);
            if(compareCloudRecord(local,change)>0)pending[uid]=local;
        }
    }
    NSMutableArray *out=[NSMutableArray new];
    for(NSString *uid in pending)[out addObject:pending[uid]];
    return [out copy];
}
static BOOL cloudRecordName(NSString *uid){
    if(!text(uid).length||uid.length>255||[uid hasPrefix:@"_"])return NO;
    for(NSUInteger i=0;i<uid.length;i++){
        unichar c=[uid characterAtIndex:i];if(c<32||c>126)return NO;
    }
    return YES;
}
static NSData *cloudDocument(NSDictionary *snapshot,NSString *scope,NSString *sender,NSInteger after){
    if(!validLedgerID(sender)||EQ(sender,@"default"))return nil;
    if(!validLedgerID(scope)||!validBook(snapshot)||after>N(snapshot[@"revision"])||after< -1)return nil;
    NSArray *changes=cloudRecords(snapshot,after);
    if(!validCloudRecords(changes))return nil;
    NSMutableDictionary *payload=[@{@"format":@"rizhang-sync-v1",@"bookId":scope,@"sender":sender,@"baseCurrency":@"CNY",
        @"from":@(after),@"through":snapshot[@"revision"],@"changes":changes} mutableCopy];
    NSString *check=backupCheck(payload);if(!check)return nil;
    payload[@"check"]=check;
    NSData *data=[NSJSONSerialization dataWithJSONObject:payload options:0 error:0];
    return data.length&&data.length<=RZMaxBackup?data:nil;
}
static NSDictionary *checkedCloudDocument(NSData *data){
    if(!data.length||data.length>RZMaxBackup)return nil;
    NSDictionary *payload=[NSJSONSerialization JSONObjectWithData:data options:0 error:0];
    if(![payload isKindOfClass:[NSDictionary class]]||!EQ(text(payload[@"format"]),@"rizhang-sync-v1")||
       !validLedgerID(payload[@"sender"])||EQ(payload[@"sender"],@"default")||
       !validLedgerID(payload[@"bookId"])||!EQ(text(payload[@"baseCurrency"]),@"CNY")||
       !backupInteger(payload[@"from"])||!syncCounter(payload[@"through"])||N(payload[@"from"])< -1||
       N(payload[@"from"])>N(payload[@"through"])||!validCloudRecords(payload[@"changes"]))return nil;
    NSMutableDictionary *copy=[payload mutableCopy];[copy removeObjectForKey:@"check"];
    if(!text(payload[@"check"]).length||!EQ(backupCheck(copy),payload[@"check"]))return nil;
    return payload;
}
static NSDictionary *cloudFilePlan(NSDictionary *snapshot,NSString *localID,NSDictionary *document){
    if(!document||!validLedgerID(localID)||!validLedgerID(document[@"sender"])||!validLedgerID(document[@"bookId"]))return nil;
    NSString *scope=document[@"bookId"],*sender=document[@"sender"];
    NSNumber *last=snapshot[@"driveReceipts"][sender];
    // Do not acknowledge a later delta across a missing file. A new full
    // export is always a safe way to catch a receiver up.
    if(N(document[@"from"])>=0&&(!last||N(last)<N(document[@"from"])))return nil;
    BOOL pairing=!EQ(scope,cloudScope(snapshot,localID));
    if(pairing&&(EQ(localID,@"default")||EQ(scope,@"default")||N(document[@"from"])!=-1||[snapshot[@"rows"] count]||[snapshot[@"trash"] count]||
                 [snapshot[@"syncVersions"] count]||snapshot[@"cloudBookId"]))return nil;
    NSDictionary *plan=cloudMergePlan(snapshot,document[@"changes"]);
    BOOL advance=!last||N(last)<N(document[@"through"]);
    if(!plan||(!pairing&&!advance))return plan;
    NSMutableDictionary *patch=[plan[@"patch"] mutableCopy],*paired=[plan mutableCopy];
    if(pairing){patch[@"cloudBookId"]=scope;paired[@"pairing"]=@YES;}
    if(advance){
        NSMutableDictionary *receipts=[dictOrEmpty(snapshot[@"driveReceipts"]) mutableCopy];
        receipts[sender]=document[@"through"];
        patch[@"driveReceipts"]=[receipts copy];paired[@"advance"]=@YES;
    }
    paired[@"patch"]=[patch copy];
    return [paired copy];
}
