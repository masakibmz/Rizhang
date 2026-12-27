#pragma once
// Local bookkeeping is separate from imported row cells. The two partitions
// and this small index are committed in the SAME slot, including after undo.
// A purge leaves just a clock and ID, never the transaction or its photos.
static BOOL syncCounter(id value){
    if(![value isKindOfClass:[NSNumber class]])return NO;
    char type=[value objCType][0];
    return type!='B'&&type!='c'&&type!='C'&&[value doubleValue]>=0&&[value doubleValue]<9007199254740991.&&
           [value doubleValue]==(double)N(value);
}
static BOOL validSyncVersion(NSDictionary *v){
    if(![v isKindOfClass:[NSDictionary class]]||!syncCounter(v[@"updatedAt"])||!syncCounter(v[@"revision"])||
       !syncCounter(v[@"cycle"])||![v[@"event"] isKindOfClass:[NSString class]]||text(v[@"event"]).length>64||
       (v[@"changedIn"]&&!syncCounter(v[@"changedIn"])))return NO;
    if(v[@"deletedAt"]&&!validLedgerStamp(v[@"deletedAt"]))return NO;
    if(v[@"purged"]&&(![v[@"purged"] isKindOfClass:[NSNumber class]]||N(v[@"purged"])!=1||!v[@"deletedAt"]))return NO;
    return (N(v[@"cycle"])%2==1)==(v[@"deletedAt"]!=nil);
}
static BOOL validSyncIndex(NSDictionary *b){
    NSDictionary *receipts=b[@"driveReceipts"];
    if(receipts&&![receipts isKindOfClass:[NSDictionary class]])return NO;
    for(NSString *sender in receipts){
        if(text(sender).length!=36||!EQ([[[NSUUID alloc]initWithUUIDString:sender] UUIDString],sender)||
           !syncCounter(receipts[sender]))return NO;
    }
    NSDictionary *versions=b[@"syncVersions"];
    if(versions&&![versions isKindOfClass:[NSDictionary class]])return NO;
    if(!versions.count)return YES;
    NSUInteger expected=0,found=0;
    for(NSString *key in versions){
        NSDictionary *v=versions[key];
        if(!text(key).length||!validSyncVersion(v))return NO;
        if(!v[@"deletedAt"])expected++;
    }
    for(NSDictionary *row in b[@"rows"]){
        NSDictionary *v=versions[row[@"id"]];
        if(v[@"deletedAt"])return NO;
        if(v)found++;
    }
    for(NSDictionary *row in b[@"trash"]){
        NSDictionary *v=versions[row[@"id"]];
        if(v&&(v[@"purged"]||!EQ(row[@"deletedAt"],v[@"deletedAt"])))return NO;
    }
    return expected==found;
}
static NSDictionary *cloudRowsByID(NSDictionary *b){
    NSMutableDictionary *rows=[NSMutableDictionary new];
    for(NSString *field in @[@"rows",@"trash"])
        for(NSDictionary *r in b[field])rows[r[@"id"]]=r;
    return rows;
}
static NSDictionary *legacyVersion(NSDictionary *row){
    if(row[@"deletedAt"])return @{@"updatedAt":@0,@"revision":@0,@"cycle":@1,@"event":@"",@"deletedAt":row[@"deletedAt"]};
    return @{@"updatedAt":@0,@"revision":@0,@"cycle":@0,@"event":@""};
}
static NSDictionary *nextSyncVersion(NSDictionary *before,NSDictionary *row,NSInteger revision,NSInteger ticks,NSString *when){
    BOOL removed=!row||row[@"deletedAt"];
    NSInteger oldCycle=N(before[@"cycle"]);
    // A delete dominates concurrent edits to its live incarnation. Only an
    // explicit restore observed after that deletion opens the next cycle.
    NSInteger cycle=oldCycle+((oldCycle%2)!=removed);
    NSInteger time=ticks>N(before[@"updatedAt"])?ticks:N(before[@"updatedAt"])+1;
    NSMutableDictionary *v=[@{@"updatedAt":@(time),@"revision":@(revision),@"changedIn":@(revision),
        @"cycle":@(cycle),@"event":[[NSUUID UUID] UUIDString]} mutableCopy];
    if(removed)v[@"deletedAt"]=row[@"deletedAt"]?:before[@"deletedAt"]?:when;
    if(!row)v[@"purged"]=@1;
    return [v copy];
}
static void trackCloudChanges(NSDictionary *old,NSMutableDictionary *next,NSInteger revision){
    NSDictionary *prior=cloudRowsByID(old);
    NSMutableDictionary *versions=[old[@"syncVersions"] mutableCopy]?:[NSMutableDictionary new];
    NSDate *date=[NSDate date];NSInteger ticks=(NSInteger)([date timeIntervalSince1970]*1000);
    NSString *when=stamp(date);
    NSMutableSet *present=[NSMutableSet new];
    for(NSString *field in @[@"rows",@"trash"])for(NSDictionary *r in next[field]){
        NSString *key=r[@"id"];[present addObject:key];
        if(r==prior[key]||[r isEqual:prior[key]])continue;
        versions[key]=nextSyncVersion(versions[key]?:legacyVersion(prior[key]),r,revision,ticks,when);
    }
    for(NSString *key in prior)if(![present containsObject:key])
        versions[key]=nextSyncVersion(versions[key]?:legacyVersion(prior[key]),nil,revision,ticks,when);
    if(versions.count)next[@"syncVersions"]=[versions copy];
}
