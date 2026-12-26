#pragma once
// Session-only values. The ledger row keeps the original id, source fields,
// note, tags and timestamps. No draft state is serialized.
static NSString *entryMode(NSDictionary *item){
    return moveRow(item)?@"转账":item[@"type"];
}
static NSString *entryTimestamp(NSString *prior,NSString *picked,BOOL timeOnly){
    // Preserve the imported seconds when the user only changes the day.
    if(!timeOnly)return F(@"%@ %@",prefix(picked,10),piece(prior,11,8));
    if(EQ(piece(prior,11,5),piece(picked,11,5)))return prior;
    return F(@"%@ %@:00",prefix(prior,10),piece(picked,11,5));
}
static void entryChooseAccount(NSMutableDictionary *item,NSString *key,NSString *name){
    NSString *other=EQ(key,@"from")?@"to":@"from";
    if(moveRow(item)&&EQ(item[other],name))item[other]=item[key];
    item[key]=name;
}
// The arrow points to the recipient. Keep the accounts in their original
// screen positions while reversing their roles in the draft.
static NSString *entryTransferKey(NSInteger row,BOOL upward){
    return row==(upward?0:1)?@"to":@"from";
}
static BOOL entryReverseTransfer(NSMutableDictionary *item,BOOL *upward){
    if(!EQ(item[@"type"],@"转账"))return NO;
    NSString *from=text(item[@"from"]),*to=text(item[@"to"]);
    if(!from.length||!to.length||EQ(from,to))return NO;
    item[@"from"]=to;item[@"to"]=from;*upward=!*upward;
    return YES;
}
static BOOL entrySwitch(NSMutableDictionary *item,NSMutableDictionary *drafts,
                        NSString *target,NSString *fallback,BOOL *picked){
    NSString *old=entryMode(item);
    NSArray *kinds=@[@"支出",@"收入",@"转账"];
    if(EQ(old,target)||![kinds containsObject:old]||![kinds containsObject:target])return NO;
    NSArray *keys=@[@"type",@"category",@"sub",@"from",@"to",@"coupon",@"fee"];
    NSMutableDictionary *snapshot=[NSMutableDictionary new];
    for(NSString *k in keys)snapshot[k]=item[k];
    snapshot[@"picked"]=@(*picked);
    drafts[old]=snapshot;
    NSDictionary *prior=drafts[target];
    if(prior){
        for(NSString *k in keys)item[k]=prior[k];
        *picked=[prior[@"picked"] boolValue];
    }else{
        NSString *from=text(item[@"from"]),*to=@"";
        if(EQ(target,@"转账")){
            NSArray *names=accounts();
            if(!from.length)from=names.firstObject?:@"";
            for(NSString *name in names)if(!EQ(name,from)){to=name;break;}
        }
        [item addEntriesFromDictionary:@{@"type":target,@"category":fallback?:@"",@"sub":@"",
            @"from":from,@"to":to,@"coupon":@0,@"fee":@0}];
        *picked=NO;
    }
    return YES;
}
static NSArray *entryQuickNames(NSArray *names,NSString *selected,NSUInteger capacity){
    if(!capacity)return [NSArray array];
    if(names.count<=capacity&&(!selected.length||[names containsObject:selected]))return names;
    NSMutableArray *quick=[NSMutableArray new];
    for(NSString *name in names){
        if(quick.count>=capacity)break;
        [quick addObject:name];
    }
    if(selected.length&&![quick containsObject:selected]){
        if(quick.count==capacity)quick[capacity-1]=selected;
        else [quick addObject:selected];
    }
    return quick;
}
