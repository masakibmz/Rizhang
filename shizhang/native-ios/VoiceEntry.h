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
    for(NSString *sep in @[@"块钱",@"块",@"元"])value=[value stringByReplacingOccurrencesOfString:sep withString:@"."];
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
static NSMutableDictionary *parseVoiceText(NSString *raw,NSString *now){
    if(!raw.length||raw.length>512)return nil;
    NSString *s=[captureNormalize(raw) stringByReplacingOccurrencesOfString:@" " withString:@""];
    NSString *digit=@"[0-9零〇一二两三四五六七八九]",*integer=@"[0-9零〇一二两三四五六七八九十百千万亿]+";
    NSString *amount=F(@"%@(?:[.点]%@{1,2})?",integer,digit);
    NSString *unit=F(@"(?:元|块钱?)(?:%@角%@分?|%@毛%@分?|%@[角毛]|%@{1,2}分?)?",digit,digit,digit,digit,digit,digit);
    NSString *full=F(@"(?<![0-9.点])(%@%@)(?![0-9.])",amount,unit);
    NSArray *total=captureMatch(s,F(@"(?:总共|合计|实付|一共)(%@%@)(?![0-9.])",amount,unit));
    NSArray *hit=total?:captureMatch(s,full);
    if(hit&&!total){
        NSRange first=[s rangeOfString:hit[0]];
        if(captureMatch([s substringFromIndex:first.location+first.length],full))return nil;
    }
    if(!hit)hit=captureMatch(s,F(@"(%@[毛角]%@?分?|%@分)(?!钟)",digit,digit,digit));
    if(!hit)hit=captureMatch(s,F(@"(?:花了?|用了?|支付了?|付了?|支出|收入|收到|到账|退款|消费了?|一共|合计|记一笔|¥)(%@)(?![0-9.点年月日号笔个])",amount));
    if(!hit&&!mentions(s,@[@"尾号",@"卡号",@"订单",@"编号",@"时间",@"电话"]))
        hit=captureMatch(s,F(@"(%@)[。!！]?$",amount));
    if(!hit||mentions(s,@[@"美元",@"美金",@"港币",@"日元",@"欧元",@"英镑",@"$",@"€",@"没花钱",@"支付失败"]))return nil;
    NSInteger cents=voiceCents(hit[1]);
    if(cents<=0)return nil;
    NSString *type=mentions(s,@[@"退款",@"退回",@"退了",@"退钱"])?@"退款":
        mentions(s,@[@"收入",@"收到",@"到账",@"收款",@"工资",@"赚了",@"入账",@"奖金"])?@"收入":@"支出";
    NSString *note=[s stringByReplacingOccurrencesOfString:hit[1] withString:@""];
    for(NSString *method in @[@"微信支付",@"支付宝",@"微信",@"现金"]){
        note=[note stringByReplacingOccurrencesOfString:F(@"用%@",method) withString:@""];
        note=[note stringByReplacingOccurrencesOfString:method withString:@""];
    }
    for(NSString *name in @[@"昨晚",@"昨天",@"前天",@"今天",@"花了",@"支付了",@"消费了",@"用了",@"使用",@"付款",@"通过",@"，",@",",@"。"])
        note=[note stringByReplacingOccurrencesOfString:name withString:@""];
    if(!note.length)note=s;
    NSString *date=captureTime(s,now);
    NSString *withoutMoney=[s stringByReplacingOccurrencesOfString:hit[1] withString:@""];
    NSArray *clock=captureMatch(withoutMoney,@"([0-9零一二两三四五六七八九十]{1,3})点(半|[0-9零一二三四五六七八九十]{1,3}分)?");
    if(clock){
        NSInteger h=voiceInteger(clock[1]),m=0;
        if(EQ(clock[2],@"半"))m=30;
        else if([clock[2] length])m=voiceInteger(prefix(clock[2],[clock[2] length]-1));
        if(h<12&&mentions(s,@[@"下午",@"晚上",@"昨晚",@"今晚",@"前晚",@"傍晚"]))h+=12;
        if(h==12&&mentions(s,@[@"凌晨",@"午夜"]))h=0;
        if(h>=0&&h<24&&m>=0&&m<60)date=F(@"%@ %02ld:%02ld:00",prefix(date,10),(long)h,(long)m);
    }
    return captureDraft(type,cents,date,note,s);
}
