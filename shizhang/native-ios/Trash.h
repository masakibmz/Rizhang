#pragma once
// Only rows are live. Moving the entire transaction in one revision also
// preserves unknown import fields, payment links and immutable photo keys.
enum { RZTrashDays=30 };
static NSArray *trashRows(void){return arrayOrEmpty(Book[@"trash"]);}
static NSString *trashExpiryError;
static BOOL trashFailure(NSString **reason,NSString *message){
    if(reason)*reason=message;
    return NO;
}
// Compare local calendar days and time of day; daylight-saving changes
// never delete a record an hour before its local anniversary.
static BOOL trashDue(NSString *deleted,NSString *now){
    NSInteger days=civilDay(now)-civilDay(deleted);
    return days>RZTrashDays||(days==RZTrashDays&&[piece(now,11,8) compare:piece(deleted,11,8)]>=0);
}
static BOOL trashOwnsID(NSDictionary *entry,NSString *key){
    return key.length&&(EQ(entry[@"id"],key)||EQ(text(entry[@"localID"]),key));
}
static NSString *trashProblem(NSDictionary *row){
    if(!text(row[@"id"]).length||![catalog()[@"byId"][row[@"id"]] isEqual:row])return @"账单已变化，请重新打开。";
    for(NSDictionary *item in ROWS)
        if(trashOwnsID(row,text(item[@"ref"])))return @"请先核对关联退款或报销记录。";
    for(NSDictionary *item in trashRows())
        if(trashOwnsID(row,text(item[@"ref"])))return @"回收站还有关联记录。请先恢复核对，或等关联记录到期。";
    return savingsConflict(row,nil);
}
static BOOL trashRecord(NSDictionary *row,NSString **reason){
    if(reason)*reason=nil;
    NSString *problem=trashProblem(row);
    if(problem)return trashFailure(reason,problem);
    NSDictionary *lack=shortfall(row,nil);
    if(lack)return trashFailure(reason,F(@"请先核对「%@」的可支配余额。",accountDisplay(lack[@"name"])));
    if(!saveRow(row,YES))
        return trashFailure(reason,ReadError?:@"账单仍在原处，请检查本机存储空间。");
    return YES;
}
static BOOL restoreTrashRecord(NSDictionary *deleted,NSString **reason){
    if(reason)*reason=nil;
    NSArray *trash=trashRows();
    NSUInteger index=deleted?[trash indexOfObject:deleted]:trash.count;
    if(index>=trash.count)return trashFailure(reason,@"该账单已恢复或清除。");
    NSString *when=deleted[@"deletedAt"];
    if(!validLedgerStamp(when)||trashDue(when,stamp([NSDate date])))
        return trashFailure(reason,@"已超出恢复期限，请刷新回收站。");
    NSMutableDictionary *row=[deleted mutableCopy];
    [row removeObjectForKey:@"deletedAt"];[row removeObjectForKey:@"trashPosition"];
    for(NSDictionary *item in ROWS){
        if(trashOwnsID(row,text(item[@"id"]))||trashOwnsID(row,text(item[@"localID"])))
            return trashFailure(reason,@"账本已有相同编号的记录，未重复恢复。");
    }
    if(EQ(row[@"type"],@"退款")&&text(row[@"ref"]).length){
        NSDictionary *parent=catalog()[@"byId"][row[@"ref"]];
        if(!EQ(parent[@"type"],@"支出")||CENTS(row)>CENTS(parent)-refundedAmount(parent))
            return trashFailure(reason,@"原支出已变化，请核对关联账单和可退金额。");
    }
    for(NSString *key in @[text(row[@"from"]),text(row[@"to"])]){
        if(!key.length)continue;
        if(purgedAccounts()[key])continue;
        if(accountRemoved(key))return trashFailure(reason,F(@"请先在设置中恢复账户「%@」。",accountDisplay(key)));
        // Legacy imports can have no starting balance. Restore their original
        // unknown state without applying saveRow's first-credit initialization.
        NSInteger change=payableChange(row,key);
        if(change<0&&knownAccount(key)&&!creditType(accountKind(key))&&payableFunds(key)< -change)
            return trashFailure(reason,F(@"「%@」的可支配余额不足，请核对后再恢复。",accountDisplay(key)));
    }
    NSString *problem=savingsConflict(nil,row);
    if(problem)return trashFailure(reason,problem);
    NSMutableArray *remaining=[trash mutableCopy];[remaining removeObjectAtIndex:index];
    // Keep source order for equal timestamps, even if the book gained
    // newer rows during retention. Do not reshuffle a legacy unsorted book.
    NSArray *rows=ROWS;
    NSUInteger first=0,end=rows.count;
    if(descendingDates(rows)){
        first=periodBound(rows,row[@"date"],0,NO);
        end=periodBound(rows,row[@"date"],first,YES);
    }
    NSDictionary *position=deleted[@"trashPosition"];
    NSUInteger at=position?(NSUInteger)N(position[@"index"]):end;
    if(at<first)at=first;
    if(at>end)at=end;
    for(NSUInteger i=first;position&&i<end;i++){
        if(EQ(rows[i][@"id"],position[@"next"])){at=i;break;}
        if(EQ(rows[i][@"id"],position[@"previous"]))at=i+1;
    }
    NSMutableArray *live=[rows mutableCopy];[live insertObject:[row copy] atIndex:at];
    if(!commit(@{@"rows":[live copy],@"trash":[remaining copy]}))
        return trashFailure(reason,ReadError?:@"恢复失败，账单仍保留在回收站。");
    return YES;
}
// Remove only annotations that no retained transaction can still own.
// Physical photo cleanup must account for both journal slots and backups.
static BOOL purgeTrash(NSArray *removed,NSArray *kept,NSString **reason){
    NSMutableDictionary *patch=[@{@"trash":[kept copy]} mutableCopy];
    NSDictionary *pending=dictOrEmpty(Book[@"pendingExpenses"]);
    if(pending.count){
        NSMutableDictionary *drop=[NSMutableDictionary new];
        for(NSDictionary *row in removed){
            if(pending[row[@"id"]])drop[row[@"id"]]=@YES;
            NSString *local=text(row[@"localID"]);
            if(local.length&&pending[local])drop[local]=@YES;
        }
        if(drop.count){
            for(NSArray *rows in @[ROWS,kept])for(NSDictionary *r in rows){
                [drop removeObjectForKey:r[@"id"]];
                if(text(r[@"localID"]).length)[drop removeObjectForKey:r[@"localID"]];
            }
            NSMutableDictionary *marks=[pending mutableCopy];
            for(NSString *key in drop)[marks removeObjectForKey:key];
            patch[@"pendingExpenses"]=[marks copy];
        }
    }
    if(!commit(patch))return trashFailure(reason,ReadError?:@"清除未完成，原记录已保留。");
    return YES;
}
static BOOL emptyTrash(NSString **reason){
    if(reason)*reason=nil;
    return !trashRows().count||purgeTrash(trashRows(),[NSArray array],reason);
}
static __weak NSArray *checkedTrash;
static NSString *oldestTrash;
static BOOL expireTrash(NSString *now){
    trashExpiryError=nil;
    NSArray *trash=trashRows();
    if(!trash.count)return NO;
    if(!validLedgerStamp(now)){trashExpiryError=@"清理时间无效。";return NO;}
    if(checkedTrash==trash&&oldestTrash&&!trashDue(oldestTrash,now))return NO;
    NSMutableArray *expired=[NSMutableArray new],*keep=[NSMutableArray new];
    NSString *first=nil;
    for(NSDictionary *row in trash){
        NSString *when=row[@"deletedAt"];
        if(!validLedgerStamp(when)){trashExpiryError=@"删除时间异常，已暂停自动清理。";return NO;}
        if(trashDue(when,now)){[expired addObject:row];continue;}
        if(!first||[when compare:first]<0)first=when;
        [keep addObject:row];
    }
    if(expired.count){
        NSString *failure=nil;
        if(!purgeTrash(expired,keep,&failure)){trashExpiryError=failure;return NO;}
    }
    checkedTrash=trashRows();oldestTrash=first;
    return expired.count>0;
}
