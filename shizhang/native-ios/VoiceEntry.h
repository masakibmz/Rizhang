#pragma once
#import "CaptureRules.h"
static NSInteger voiceDigit(unichar c){
    if(c>='0'&&c<='9')return c-'0';
    if(c==u'两')return 2;
    if(c==u'〇')return 0;
    for(int j=0;j<10;j++)if([@"零一二三四五六七八九" characterAtIndex:j]==c)return j;
    return -1;
}
static NSInteger voiceInteger(NSString *s){
    if(!s.length||s.length>24)return -1;
    long long total=0,part=0,num=0,last=10000,large=1000000000;
    BOOL digits=NO;
    for(NSUInteger i=0;i<s.length;i++){
        unichar c=[s characterAtIndex:i];NSInteger v=voiceDigit(c);
        if(v>=0){
            num=num*10+v;if(num>9999999999LL)return -1;
            digits=YES;continue;
        }
        NSInteger unit=c==u'十'?10:c==u'百'?100:c==u'千'?1000:c==u'万'?10000:c==u'亿'?100000000:0;
        if(!unit)return -1;
        if(unit<10000){
            if(unit>=last||(!digits&&(unit!=10||part))||num>9)return -1;
            part+=(digits?num:1)*unit;last=unit;
        }else{
            if(unit>=large||!(part+num)||part+num>9999999999LL/unit)return -1;
            total+=(part+num)*unit;large=unit;part=0;last=10000;
        }
        num=0;digits=NO;
    }
    long long result=total+part+num;
    return result>9999999999LL?-1:(NSInteger)result;
}
static NSInteger voiceCents(NSString *expression){
    NSString *value=[expression stringByReplacingOccurrencesOfString:@"点" withString:@"."];
    for(NSString *sep in @[@"块钱",@"块",@"元钱",@"元"])value=[value stringByReplacingOccurrencesOfString:sep withString:@"."];
    value=[value stringByReplacingOccurrencesOfString:@"毛" withString:@"角"];
    NSArray *parts=[value componentsSeparatedByString:@"."];
    if(parts.count>3||(parts.count==3&&[parts[2] length]))return -1;
    NSString *integer=parts[0],*fraction=parts.count>1?parts[1]:@"";
    if(parts.count==1&&mentions(integer,@[@"角",@"分"])){fraction=integer;integer=@"零";}
    NSInteger whole=voiceInteger(integer);
    if(whole<0)return -1;
    NSInteger frac=0;
    if(fraction.length){
        NSArray *tail=captureMatch(fraction,@"^([0-9一二两三四五六七八九零〇])角(?:([0-9一二两三四五六七八九零〇])分?)?$");
        if(tail){
            frac=voiceDigit([tail[1] characterAtIndex:0])*10;
            if([tail[2] length])frac+=voiceDigit([tail[2] characterAtIndex:0]);
        }else{
            BOOL fen=[fraction hasSuffix:@"分"];
            NSString *digits=fen?prefix(fraction,fraction.length-1):fraction;
            if(digits.length<1||digits.length>2)return -1;
            for(NSUInteger i=0;i<digits.length;i++){
                NSInteger v=voiceDigit([digits characterAtIndex:i]);if(v<0)return -1;
                frac=frac*10+v;
            }
            if(!fen&&digits.length==1)frac*=10;
        }
    }
    return whole*100+frac;
}
// Voice parsing is deliberately independent of screenshot OCR. Use ranges so
// the same number in a timestamp or in a product name survives price removal.
static NSRegularExpression *voicePattern(NSString *pattern){
    return [NSRegularExpression regularExpressionWithPattern:pattern options:0 error:0];
}
static NSString *voiceReplace(NSString *s,NSString *pattern,NSString *replacement){
    return [voicePattern(pattern) stringByReplacingMatchesInString:s options:0
        range:(NSRange){0,s.length} withTemplate:replacement];
}
static NSString *voiceWithout(NSString *s,NSRange r){
    return F(@"%@,%@",prefix(s,r.location),[s substringFromIndex:r.location+r.length]);
}

// Resolve only accounts in this book. Prefer a matching bank AND card type
// over a generic issuer match, even if a credit card is first in the list.
static NSString *voiceAccount(NSString *phrase,NSString **spoken){
    NSString *best=nil,*matched=@"";
    long high=0;
    for(NSString *key in accounts()){
        NSString *issuer=text(accountInfo(key)[@"issuer"]);
        NSMutableArray *names=[NSMutableArray new];
        mergeNames(names,@[key,accountDisplay(key),issuer,standardLabel(key)]);
        if(EQ(key,@"微信支付"))mergeNames(names,@[@"微信",@"零钱",@"零钱通"]);
        if(EQ(key,@"支付宝"))mergeNames(names,@[@"余额宝"]);
        long kind=accountKind(key);
        if([issuer hasSuffix:@"银行"]&&issuer.length>2){
            NSString *stem=prefix(issuer,issuer.length-2);
            NSString *shortName=(@{@"招商":@"招行",@"建设":@"建行",@"工商":@"工行",
                @"中国":@"中行",@"农业":@"农行",@"交通":@"交行"})[stem];
            if(shortName)[names addObject:shortName];
            for(NSString *base in @[stem,issuer,shortName?:@""]){
                if(!base.length)continue;
                NSArray *types=kind==2?@[@"信用卡",@"贷记卡"]:@[@"储蓄卡",@"借记卡",@"储存卡"];
                for(NSString *type in types)[names addObject:F(@"%@%@",base,type)];
                [names addObject:F(@"%@卡",base)];
            }
        }
        for(NSString *name in names){
            if(name.length<2||![phrase containsString:name])continue;
            long score=name.length;
            if([name hasSuffix:@"卡"]&&![name hasSuffix:@"银行卡"])score+=4;
            if(score>high){high=score;best=key;matched=name;}
        }
    }
    *spoken=matched;
    return best;
}

static NSString *voiceNote(NSString *s){
    s=voiceReplace(s,@"(?:前天|昨天|昨日|今天|今早|昨早|昨晚|前晚|今晚|早上|上午|中午|下午|傍晚|晚上|凌晨|午夜|早晨|清晨|不对|说错了)",@"");
    s=voiceReplace(s,@"(?:通过|使用|用)?(?:微信支付|支付宝|微信|现金|零钱通|余额宝)",@"");
    s=voiceReplace(s,@"(?:通过|使用|用了?|刷|由|从|转入|转到)?[,，。！？、!?:；;¥ ]+",@"");
    s=voiceReplace(s,@"^(?:帮我记一笔|记一笔|我用|我刚才|买了?的?|购买了?|付款|付了|支付了?|花了|用了|消费了|刷了|实付|一共|合计|总共|收入|支出)+",@"");
    return captureTrim(voiceReplace(s,@"(?:支付了?|付款|付了|花了|用了|消费了|实付|一共|合计|总共|通过|使用)$",@""));
}

// Protect the complete title before scanning money (三角洲, 绝区零, 崩坏3).
// Matching happens on the purchase text, never on an explicit dictated note.
static NSString *maskVoiceGames(NSString *s,NSMutableArray *words){
    NSString *pattern=RZLibrary[@"voiceGames"][@"pattern"];
    if(!pattern.length||[s containsString:@"\uFFFC"])return s;
    NSRegularExpression *regex=voicePattern(pattern);
    NSRange all={0,s.length};
    for(NSTextCheckingResult *match in [regex matchesInString:s options:0 range:all])
        [words addObject:[s substringWithRange:[match rangeAtIndex:0]]];
    return words.count?[regex stringByReplacingMatchesInString:s options:0 range:all withTemplate:@"\uFFFC"]:s;
}
static NSString *voiceGameNote(NSString *item,NSArray *words,NSString **game){
    if(!words.count)return item;
    NSDictionary *rules=RZLibrary[@"voiceGames"];
    BOOL context=mentions(item,rules[@"cues"])||[item hasSuffix:@"充"]||[item hasSuffix:@"冲"];
    NSArray *parts=[item componentsSeparatedByString:@"\uFFFC"];
    NSMutableString *note=[NSMutableString new];
    [note appendString:parts[0]];
    for(NSUInteger i=1;i<parts.count;i++){
        NSString *spoken=words[i-1],*key=spoken.lowercaseString,*title=rules[@"titles"][key];
        BOOL guarded=[rules[@"guarded"] containsObject:key]||
            ([rules[@"standalone"] containsObject:key]&&!EQ(item,@"\uFFFC"));
        if(title.length&&(context||!guarded)){
            // Distinct titles in one payment allow only the parent category.
            *game=(!*game||EQ(*game,title))?title:@"游戏";
            if([rules[@"corrections"] containsObject:key])spoken=title;
        }
        [note appendString:spoken];[note appendString:parts[i]];
    }
    return note;
}

static NSMutableDictionary *voiceDraftInUnit(NSString *raw,NSString *now,NSString *unit,NSDictionary *quote){
    if(!raw.length||raw.length>512)return nil;
    // Keep explicitly dictated notes verbatim, outside number and account matching.
    NSTextCheckingResult *marker=[voicePattern(@"备\\s*注[\\s:：,，。]*(?:写成|改成|一下|写|是|为)?[\\s:：,，。]*")
        firstMatchInString:raw options:0 range:(NSRange){0,raw.length}];
    NSString *explicitNote=nil;
    if(marker){
        NSRange r=[marker rangeAtIndex:0];
        explicitNote=captureTrim([raw substringFromIndex:r.location+r.length]);
        raw=prefix(raw,r.location);
    }
    NSString *digit=@"[0-9零〇一二两三四五六七八九]",*number=@"[0-9零〇一二两三四五六七八九十百千万亿]+";
    NSString *normalized=captureUnitText(raw,unit);
    if(!normalized)return nil;
    NSString *s=voiceReplace(normalized,F(@"(?<=%@)\\s+(?=%@)",digit,digit),@",");
    s=[voiceReplace(s,@"\\s+",@"") stringByReplacingOccurrencesOfString:@"一共" withString:@"总共"];
    if(!s.length||mentions(s,@[@"美元",@"美金",@"港币",@"日元",@"欧元",@"英镑",@"$",@"€",@"£",@"没花钱",@"失败",@"已取消",@"未支付"])||
       captureMatch(s.lowercaseString,@"usd|eur|gbp|jpy|hkd|(?:实付|改成|不对|改为|说错了)[,。!！?？:]*$"))return nil;
    NSString *spoken=@"",*account=voiceAccount(s,&spoken);
    NSString *working=spoken.length?voiceWithout(s,[s rangeOfString:spoken]):s;
    // Protect dates, identifiers and full timestamps before scanning prices.
    working=voiceReplace(working,F(@"(?:[12][0-9]{3}[-/.年])?[0-9]{1,2}月[0-9]{1,2}[日号]?|[12][0-9]{3}[-/.][0-9]{1,2}[-/.][0-9]{1,2}|%@月%@[日号]|(?:周|星期)[一二三四五六日天]|[0-9]{1,2}:[0-9]{2}:[0-9]{2}",number,number),@",");
    working=voiceReplace(working,@"(?:银行卡尾号|尾号|后四位|卡号|订单号?|单号|编号|电话|手机号?|流水号|验证码|取件码)(?:为|是)?[:#]?[0-9零〇一二两三四五六七八九十百千万亿-]+",@",");
    working=voiceReplace(working,@"(?:请)?(?:帮我)?记一笔",@",");
    NSMutableArray *gameWords=[NSMutableArray new];
    working=maskVoiceGames(working,gameWords);
    NSString *fraction=F(@"%@[角毛](?:%@分?)?|%@{1,2}分?",digit,digit,digit);
    NSString *pattern=F(@"%@(?:[.:点]%@)*(?:点半|点钟?|分|[角毛](?:%@分?)?|(?:元钱?|块钱?)(?:%@)?)?",number,number,digit,fraction);
    NSArray *tokens=[voicePattern(pattern) matchesInString:working options:0 range:(NSRange){0,working.length}];
    NSMutableString *note=[NSMutableString new];
    NSUInteger cursor=0,prices=0,targets=0;
    NSInteger cents=0;
    BOOL colonPrice=NO;
    NSString *timeText=nil;
    for(NSTextCheckingResult *token in tokens){
        NSRange r=[token rangeAtIndex:0];
        NSString *v=[working substringWithRange:r],*before=prefix(working,r.location);
        NSString *after=[working substringFromIndex:r.location+r.length];
        BOOL moneyUnit=mentions(v,@[@"元",@"块",@"毛",@"角"]);
        BOOL decimal=mentions(v,@[@".",@"点",@":"]);
        NSArray *verb=captureMatch(before,@"(?:(实付(?:款|金额)?|实际支付|合计|总共|总计|原价|优惠|改成|改为|不对|说错了|花费|花|消费|支付|付款|付|用了|支出|收入|收款|收到|到账|入账|赚|退款|退回|金额|刷)(?:了|是|为)?[:,]?(?:人民币|¥)?|人民币|¥)$");
        BOOL hinted=verb!=nil;
        BOOL when=captureMatch(before,@"(?:时间|时刻|凌晨|午夜|早上|上午|中午|下午|傍晚|晚上|早晨|清晨|昨天|今天|昨日|前天|昨早|昨晚|前晚|今晚|今早|[日号])(?:是|在)?[:,]?$")!=nil;
        BOOL clock=!moneyUnit&&([v hasSuffix:@"点"]||[v hasSuffix:@"点半"]||[v hasSuffix:@"点钟"]||
            ([v containsString:@"点"]&&[v hasSuffix:@"分"]&&!hinted)||
            (mentions(v,@[@"点",@":"])&&!hinted&&(when||([v containsString:@":"]&&tokens.count>1&&[after hasPrefix:@"买"]))));
        if(clock){
            timeText=v;
        }else{
            if(captureMatch(before,@"(?:时间|日期|时刻)(?:为|是)?[:#]?$")||
               (!moneyUnit&&![v hasSuffix:@"分"]&&captureMatch(after,@"^(?:[年月日号时个杯瓶份人盒件包张次笔天辆斤套碗双台本岁折公里克位页层钟秒米]|分钟|小时|周|晚|共|点|单|串|支|袋|箱|只|顿|根|桌|家|趟|盘|罐)"))||
               ([v hasSuffix:@"分"]&&[after hasPrefix:@"钟"]))continue;
            if([before hasSuffix:@"."]||([after hasPrefix:@"."]&&after.length>1))return nil;
            if(!moneyUnit&&!decimal&&![v hasSuffix:@"分"]&&!hinted&&after.length&&
               !captureMatch(after,@"^(?:[,。!！、；;？?]|买|付|用|花|支付|消费|实付|原价|优惠|总共|总计|合计|改成|改为|不对|说错了|还是|或者|和|又|加)")&&
               v.length==1&&!captureMatch(v,@"[0-9]"))continue;
            NSInteger value=voiceCents([v stringByReplacingOccurrencesOfString:@":" withString:@"."]);
            if(value<=0||value>999999999999LL)return nil;
            prices++;
            BOOL target=verb&&([verb[1] hasPrefix:@"实付"]||EQ(verb[1],@"改成"));
            if(target)targets++;
            if(target||prices==1)cents=value;
            if([v containsString:@":"])colonPrice=YES;
        }
        // Drop all price spans, including a superseded price, from the note.
        NSUInteger start=r.location-(clock?0:[verb[0] length]);
        if(start>cursor)[note appendString:[working substringWithRange:(NSRange){cursor,start-cursor}]];
        [note appendString:@","];
        cursor=r.location+r.length;
    }
    if(!prices||(prices>1&&targets!=1))return nil;
    [note appendString:[working substringFromIndex:cursor]];
    NSString *date=captureTime(s,now);
    if(colonPrice){
        NSString *defaultTime=captureTime(note,now);
        date=F(@"%@ %@",prefix(date,10),piece(defaultTime,11,8));
    }
    if(timeText){
        NSArray *clock=captureMatch(timeText,@"^([0-9零〇一二两三四五六七八九十]+)[点:](半|[0-9零〇一二三四五六七八九十]+)?");
        if(clock){
            NSInteger h=voiceInteger(clock[1]),m=0;
            if(EQ(clock[2],@"半"))m=30;
            else if([clock[2] length])m=voiceInteger(clock[2]);
            if(h<12&&mentions(s,@[@"下午",@"晚上",@"昨晚",@"今晚",@"前晚",@"傍晚"]))h+=12;
            if(h==12&&mentions(s,@[@"凌晨",@"午夜"]))h=0;
            if(h>=0&&h<24&&m>=0&&m<60)date=F(@"%@ %02ld:%02ld:00",prefix(date,10),(long)h,(long)m);
        }
    }
    NSString *type=mentions(s,@[@"退款",@"退回",@"退了",@"退钱"])?@"退款":
        mentions(s,@[@"收入",@"收到",@"到账",@"收款",@"工资",@"赚了",@"入账",@"奖金"])?@"收入":@"支出";
    NSString *content=voiceNote(note),*game=nil;
    NSString *restored=voiceGameNote(content,gameWords,&game);
    NSMutableDictionary *draft=captureDraft(type,cents,date,content,s,game);
    if(account)draft[@"from"]=account;
    draft[@"note"]=prefix(explicitNote.length?explicitNote:restored,160);
    setCaptureUnit(draft,unit,quote);
    return draft;
}
#ifdef GNUSTEP
static NSMutableDictionary *parseVoiceText(NSString *raw,NSString *now){
    return voiceDraftInUnit(raw,now,@"CNY",nil);
}
#endif
