#pragma once
#import "CaptureRules.h"

// Parse only a single payment. A receipt, account balance or order number
// can appear in much larger type than the actual debit.
static NSString *ocrField(NSArray *lines,NSArray *names){
    for(NSInteger i=0;i<lines.count;i++){
        NSString *line=lines[i];
        for(NSString *key in names)if([line hasPrefix:key]){
            if(EQ(key,@"付款方")&&[line hasPrefix:@"付款方式"])continue;
            NSString *tail=captureTrim([line substringFromIndex:key.length]);
            if([tail hasPrefix:@":"])tail=captureTrim([tail substringFromIndex:1]);
            if(!tail.length&&i+1<lines.count)tail=lines[i+1];
            if(tail.length&&tail.length<=96)return tail;
        }
    }
    return @"";
}
static NSString *ocrType(NSString *all,NSString *best){
    if(mentions(all,@[@"退款成功",@"已退款",@"退款到账",@"退款金额",@"退回金额",@"退款入账",@"商户退款"]))return @"退款";
    if(mentions(all,@[@"收款成功",@"已到账",@"收入金额",@"转入金额",@"到账金额",@"入账金额",@"转账收入",@"收入到账",@"收款金额"])||
       [best hasPrefix:@"+"]||[best containsString:@"+¥"]||[best containsString:@"¥+"])return @"收入";
    return @"支出";
}
static NSMutableDictionary *ocrDraftInUnit(NSString *raw,NSString *now,NSString *unit,NSDictionary *quote){
    if(!raw.length||raw.length>20000)return nil;
    NSString *all=captureUnitText(raw,unit);
    if(!all)return nil;
    if(mentions(all,@[@"支付失败",@"交易失败",@"已取消支付",@"交易关闭",@"待付款",@"等待付款"]))return nil;
    NSMutableArray *lines=[NSMutableArray new];
    for(NSString *part in [all componentsSeparatedByString:@"\n"]){
        NSString *s=captureTrim(part);
        if(s.length&&s.length<=320)[lines addObject:s];
        if(lines.count>300)return nil;
    }
    NSString *winner=nil;
    NSInteger high=0,cents=0,index=0;
    BOOL ambiguous=NO;
    NSString *number=@"([0-9]{1,3}(?:,[0-9]{3})+(?:\\.[0-9]{1,2})?|[0-9]{1,10}(?:\\.[0-9]{1,2})?)(?![0-9.,])";
    NSString *label=@"(退款金额|退回金额|实付金额|实际支付|实付款|实付|到账金额|入账金额|支付金额|收款金额|收入金额|交易金额|消费金额|总计|合计|金额)";
    for(NSInteger i=0;i<lines.count;i++)@autoreleasepool{
        NSString *s=[lines[i] stringByReplacingOccurrencesOfString:@" " withString:@""];
        NSString *prior=i?[lines[i-1] stringByReplacingOccurrencesOfString:@" " withString:@""]:@"";
        if(mentions(s,@[@"余额",@"剩余",@"手续费",@"原价",@"优惠",@"券抵扣",@"积分",@"订单号",@"单号",@"流水号",@"尾号",@"可用额度",@"折扣",@"汇率"])&&
            !mentions(s,@[@"实付",@"到账金额",@"退款金额"]))continue;
        if(captureMatch(prior,@"^(?:可用余额|账户余额|余额|手续费|折扣|优惠券?|原价|订单号|交易单号|尾号|剩余):?$")&&
           captureMatch(s,@"^[+-]?¥?[0-9]"))continue;
        if(captureMatch(prior,F(@"^%@:?(?:¥)?$",label)))s=F(@"%@%@",prior,s);
        if(mentions(s,@[@"USD",@"HKD",@"JPY",@"美元",@"日元",@"港币",@"$",@"€"]))continue;
        NSArray *match=captureMatch(s,F(@"%@:?[+-]?¥?[+-]?%@",label,number));
        NSInteger score=0;
        NSString *amount=nil;
        if(match){
            NSString *key=match[1];
            score=mentions(key,@[@"退款",@"退回"])?120:mentions(key,@[@"实付",@"实际",@"到账",@"入账"])?110:
                  mentions(key,@[@"支付",@"消费",@"交易",@"收款",@"收入"])?96:EQ(key,@"金额")?74:85;
            amount=match[2];
        }else{
            match=captureMatch(s,F(@"(?:[+-]?¥[+-]?|^[+-])%@(?:元)?",number));
            if(match){score=mentions(s,@[@"+",@"-"])?92:80;amount=match[1];}
            else if((match=captureMatch(s,F(@"^%@元$",number)))){score=78;amount=match[1];}
            else if((match=captureMatch(s,@"^([0-9]{1,9}\\.[0-9]{2})$"))&&
                    !mentions(prior,@[@"余额",@"优惠",@"手续费",@"原价",@"订单",@"编号"])){
                score=45;amount=match[1];
            }
        }
        if(!score)continue;
        NSInteger value=parseAmount([amount stringByReplacingOccurrencesOfString:@"," withString:@""]);
        if(value<=0)continue;
        if(score>high){high=score;cents=value;winner=s;index=i;ambiguous=NO;}
        else if(score==high&&value!=cents)ambiguous=YES;
    }
    if(!high||ambiguous)return nil;
    NSString *merchant=ocrField(lines,@[@"商户全称",@"商户名称",@"收款商户",@"收款方",@"付款方",@"商家名称",@"商家",@"商品说明",@"交易对方",@"对方户名",@"交易商户",@"商户:",@"备注"]);
    if(!merchant.length&&index){
        NSString *above=lines[index-1];
        if(!mentions(above,@[@"支付",@"交易",@"金额",@"退款",@"收入",@"账单",@"时间",@"总计",@"合计",@"余额",@"¥",@":",@"单号",@"成功"])&&
           !captureMatch(above,@"[0-9]{6}")&&above.length<40)merchant=above;
    }
    NSString *method=ocrField(lines,@[@"支付方式",@"付款方式",@"扣款账户",@"付款账户",@"收款账户",@"入账账户",@"交易账户",@"银行卡:"]);
    NSString *time=ocrField(lines,@[@"交易时间",@"支付时间",@"付款时间",@"转账时间",@"入账时间",@"到账时间",@"退款时间",@"交易日期"]);
    if(!time.length||![time containsString:@":"])time=captureMatch(all,@"[12][0-9]{3}[-/.年][0-9]{1,2}[-/.月][0-9]{1,2}日?(?:\\s+[0-9]{1,2}:[0-9]{2}(?::[0-9]{2})?)?")[0];
    if(!merchant.length)merchant=ocrField(lines,@[@"商户名称:",@"交易说明:",@"商品:",@"消费商户",@"交易摘要",@"商家全称"]);
    NSString *kind=ocrType(all,winner);
    NSMutableDictionary *draft=captureDraft(kind,cents,captureTime(time.length?time:all,now),merchant,method.length?method:all,nil);
    setCaptureUnit(draft,unit,quote);
    return draft;
}
#ifdef GNUSTEP
static NSMutableDictionary *parseOCRText(NSString *raw,NSString *now){
    return ocrDraftInUnit(raw,now,@"CNY",nil);
}
#endif

#ifndef GNUSTEP
static void recognizePaymentImage(id source,void (^done)(NSString *)){
    static NSOperationQueue *queue;
    if(!queue){queue=[NSOperationQueue new];queue.maxConcurrentOperationCount=1;}
    [queue addOperationWithBlock:^{
        @autoreleasepool{
            NSData *jpeg=[source isKindOfClass:[UIImage class]]?boundedPhotoJPEG(source,3000):source;
            UIImage *image=jpeg?[UIImage imageWithData:jpeg]:nil;
            CGImageRef cg=image.CGImage;
            NSMutableArray *lines=[NSMutableArray new];
            if(cg&&CGImageGetWidth(cg)&&CGImageGetHeight(cg)){
                VNRecognizeTextRequest *request=[VNRecognizeTextRequest new];
                request.recognitionLevel=0; // VNRequestTextRecognitionLevelAccurate
                request.recognitionLanguages=@[@"zh-Hans",@"en-US"];
                request.usesLanguageCorrection=YES;
                VNImageRequestHandler *handler=[[VNImageRequestHandler alloc]initWithCGImage:cg options:[NSDictionary new]];
                if([handler performRequests:@[request] error:0]){
                    // Vision coordinates start at the lower left. Keep the
                    // label before its value when they share a visual line.
                    NSArray *ordered=[request.results sortedArrayUsingComparator:^NSComparisonResult(VNRecognizedTextObservation *a,VNRecognizedTextObservation *b){
                        CGRect x=a.boundingBox,y=b.boundingBox;
                        long aLine=(long)floor((x.origin.y+x.size.height*.5)*80);
                        long bLine=(long)floor((y.origin.y+y.size.height*.5)*80);
                        if(aLine!=bLine)return aLine>bLine?-1:1;
                        return x.origin.x<y.origin.x?-1:x.origin.x>y.origin.x?1:0;
                    }];
                    for(VNRecognizedTextObservation *observation in ordered){
                        VNRecognizedText *candidate=[observation topCandidates:1].firstObject;
                        if(candidate.string.length)[lines addObject:candidate.string];
                    }
                }
            }
            NSString *phrase=[lines componentsJoinedByString:@"\n"];
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{done(phrase);}];
        }
    }];
}
#endif
