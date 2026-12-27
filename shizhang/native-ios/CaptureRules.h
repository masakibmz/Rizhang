#pragma once
// Keep the parser deterministic. The caller supplies the reference time
// and invokes category/account suggestions on the main thread.
static NSString *captureTrim(NSString *value){
    return [text(value) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
}
static BOOL mentions(NSString *s,NSArray *words){
    for(NSString *word in words)if(word.length&&[s containsString:word])return YES;
    return NO;
}
static NSArray *captureMatch(NSString *input,NSString *pattern){
    if(!input.length)return nil;
    NSMutableDictionary *thread=[NSThread currentThread].threadDictionary;
    NSMutableDictionary *patterns=thread[@"rz.entryPatterns"];
    if(!patterns){patterns=[NSMutableDictionary new];thread[@"rz.entryPatterns"]=patterns;}
    NSRegularExpression *regex=patterns[pattern];
    if(!regex){
        regex=[NSRegularExpression regularExpressionWithPattern:pattern options:0 error:0];
        if(!regex)return nil;
        patterns[pattern]=regex;
    }
    NSTextCheckingResult *result=[regex firstMatchInString:input options:0 range:(NSRange){0,input.length}];
    if(!result)return nil;
    NSMutableArray *parts=[NSMutableArray new];
    for(NSUInteger i=0;i<result.numberOfRanges;i++){
        NSRange r=[result rangeAtIndex:i];
        [parts addObject:r.length?[input substringWithRange:r]:@""];
    }
    return parts;
}
static NSString *captureNormalize(NSString *raw){
    NSString *s=[text(raw) stringByReplacingOccurrencesOfString:@"\r" withString:@"\n"];
    NSString *wide=@"０１２３４５６７８９．：，－＋￥−",*plain=@"0123456789.:,-+¥-";
    for(NSUInteger i=0;i<wide.length;i++)
        s=[s stringByReplacingOccurrencesOfString:piece(wide,i,1) withString:piece(plain,i,1)];
    return captureTrim(s);
}
static NSString *relativeDay(NSString *day,int previous){
    NSInteger y=N(prefix(day,4)),m=N(piece(day,5,2)),d=N(piece(day,8,2));
    while(previous-->0)if(--d<1){
        if(--m<1){m=12;y--;}
        d=lastDayOfMonth(y,m);
    }
    return F(@"%04ld-%02ld-%02ld",(long)y,(long)m,(long)d);
}
static NSString *captureTime(NSString *s,NSString *now){
    NSString *day=prefix(now,10);NSString *time=piece(now,11,8);
    NSArray *calendar=captureMatch(s,@"(?:^|[^0-9])([12][0-9]{3})[-/.年]([0-9]{1,2})[-/.月]([0-9]{1,2})(?![0-9])");
    if(calendar)day=F(@"%@-%02ld-%02ld",calendar[1],(long)N(calendar[2]),(long)N(calendar[3]));
    else if([s containsString:@"前天"]||[s containsString:@"前晚"])day=relativeDay(day,2);
    else if(mentions(s,@[@"昨天",@"昨晚",@"昨日",@"昨早",@"昨天下午"]))day=relativeDay(day,1);
    else{
        NSArray *md=captureMatch(s,@"([0-9]{1,2})月([0-9]{1,2})[日号]");
        if(md)day=F(@"%@-%02ld-%02ld",prefix(day,4),(long)N(md[1]),(long)N(md[2]));
    }
    NSArray *clock=captureMatch(s,@"(?:^|[^0-9])([01]?[0-9]|2[0-3]):([0-5][0-9])(?::([0-5][0-9]))?(?![0-9])");
    if(clock)time=F(@"%02ld:%@:%02ld",(long)N(clock[1]),clock[2],(long)N(clock[3]));
    else if(mentions(s,@[@"昨晚",@"前晚",@"晚上",@"今晚",@"晚饭",@"晚餐"]))time=@"19:00:00";
    else if(mentions(s,@[@"中午",@"午餐",@"午饭"]))time=@"12:00:00";
    else if([s containsString:@"下午"])time=@"15:00:00";
    else if(mentions(s,@[@"早上",@"早饭",@"早餐",@"今早",@"昨早"]))time=@"08:00:00";
    NSString *stampValue=F(@"%@ %@",day,time);
    return validLedgerStamp(stampValue)?stampValue:now;
}
static NSString *captureAccount(NSString *phrase){
    NSString *best=nil;
    NSInteger high=0;
    for(NSString *key in accounts()){
        NSArray *names=@[key,accountDisplay(key),text(accountInfo(key)[@"issuer"]),standardLabel(key)];
        NSInteger score=0;
        for(NSString *name in names)if(name.length>=2&&[phrase containsString:name]){
            NSInteger value=10+name.length;
            if(value>score)score=value;
        }
        if(mentions(phrase,@[@"微信",@"零钱通",@"零钱"])&&EQ(key,@"微信支付")&&score<13)score=13;
        if([phrase containsString:@"余额宝"]&&EQ(key,@"支付宝")&&score<13)score=13;
        if([phrase containsString:@"支付宝"]&&EQ(key,@"支付宝")&&score<13)score=13;
        if(score>high){high=score;best=key;}
    }
    return best;
}
static NSInteger captureKeywordScore(NSString *s,NSString *key,NSString *display){
    NSInteger score=0;
    for(NSString *name in @[key,display,standardLabel(key)])
        if(name.length>1&&[s containsString:name.lowercaseString]&&name.length+10>score)score=name.length+10;
    for(NSString *word in [text(RZLibrary[@"keywords"][key]).lowercaseString componentsSeparatedByString:@" "]){
        if(word.length>1&&[s containsString:word]&&word.length>score)score=word.length;
    }
    return score;
}
static void suggestCaptureCategory(NSMutableDictionary *draft,NSString *phrase){
    NSString *kind=rowCategoryKind(draft),*s=phrase.lowercaseString;
    NSArray *groups=categoryKeys(kind,nil,NO);
    NSString *category=groups.firstObject?:@"其他",*child=@"";
    NSInteger high=0;
    // The existing list order favours frequent/recent entries on a tie.
    for(NSString *group in groups){
        NSInteger score=captureKeywordScore(s,group,categoryTitle(kind,nil,group))*2;
        if(score>high){high=score;category=group;child=@"";}
        for(NSString *key in itemsInCategory(kind,group)){
            NSInteger sub=captureKeywordScore(s,key,categoryTitle(kind,group,key));
            if(sub&&sub*2+1>high){high=sub*2+1;category=group;child=key;}
        }
    }
    if(!high){
        NSString *fallback=EQ(kind,@"收入")?@"收款":@"其他";
        if(EQ(kind,@"支出")){
            if(mentions(s,@[@"火锅",@"餐厅",@"饭",@"吃",@"烧烤",@"汉堡",@"面馆",@"牛肉面"]))fallback=@"餐饮";
            else if(mentions(s,@[@"骑车",@"出租车",@"滴滴",@"车票"]))fallback=@"交通";
            else if(mentions(s,@[@"买",@"商店",@"商城"]))fallback=@"购物";
        }
        for(NSString *key in groups)if(EQ(standardLabel(key),fallback)){category=key;break;}
    }
    draft[@"category"]=category;draft[@"sub"]=child;
}
static NSMutableDictionary *captureDraft(NSString *type,NSInteger cents,NSString *when,NSString *note,NSString *payment){
    if(cents<=0||cents>999999999999LL||!validLedgerStamp(when))return nil;
    NSMutableDictionary *draft=freshEntry(@"");
    draft[@"amount"]=@(cents);draft[@"type"]=type;draft[@"date"]=when;draft[@"note"]=prefix(captureTrim(note),160);
    suggestCaptureCategory(draft,note);
    draft[@"from"]=captureAccount(payment)?:entryAccount(rowCategoryKind(draft),draft[@"category"],draft[@"sub"]);
    return draft;
}
