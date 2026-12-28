#pragma once
#import "../native-ios/VoiceEntry.h"
static int checkVoice(void){
    Book=blankBook();NSDictionary *unchanged=Book;
    NSString *now=@"2026-01-01 09:30:20";
    NSDictionary *r=parseVoiceText(@"昨晚吃火锅花了128块5用微信",now);
    TEST(CENTS(r)==12850&&EQ(r[@"date"],@"2025-12-31 19:00:00")&&EQ(r[@"category"],@"餐饮"));
    TEST(EQ(r[@"from"],@"微信支付")&&EQ(r[@"note"],@"吃火锅")&&EQ(r[@"type"],@"支出"));
    TEST(voiceCents(@"一百二十八块五")==12850&&voiceCents(@"八块零五")==805&&voiceCents(@"八元五分")==805);
    TEST(voiceCents(@"一千零三元六毛八分")==100368&&voiceCents(@"二十点三五")==2035&&voiceCents(@"3角")==30);
    TEST(voiceCents(@"3.555")==-1&&voiceCents(@"三万万")==-1&&voiceCents(@"99999999999")==-1);
    r=parseVoiceText(@"昨天支付宝买咖啡花了二十二元五角", @"2024-03-01 09:11:51");
    TEST(CENTS(r)==2250&&[r[@"date"] hasPrefix:@"2024-02-29"]&&EQ(r[@"from"],@"支付宝")&&EQ(r[@"category"],@"饮品"));
    r=parseVoiceText(@"前天收到工资一万二千三百四十五元六毛七分转入招商银行",now);
    TEST(CENTS(r)==1234567&&EQ(r[@"date"],@"2025-12-30 09:30:20")&&EQ(r[@"from"],@"招商银行"));
    TEST(EQ(r[@"type"],@"收入")&&EQ(r[@"category"],@"工资"));
    r=parseVoiceText(@"昨天打车退款18.08元",now);
    TEST(CENTS(r)==1808&&EQ(r[@"type"],@"退款")&&EQ(r[@"category"],@"交通"));
    TEST(!parseVoiceText(@"银行卡尾号2345",now)&&!parseVoiceText(@"昨晚吃火锅",now)&&!parseVoiceText(@"纸巾0元",now));
    r=parseVoiceText(@"昨晚八点半买日用品消费了16块",now);
    TEST(CENTS(r)==1600&&EQ(r[@"date"],@"2025-12-31 20:30:00")&&[r[@"note"] containsString:@"日用品"]);
    TEST(!parseVoiceText(@"午饭15元，晚饭30元",now)&&CENTS(parseVoiceText(@"原价十五块实付十块",now))==1000);
    // A spoken amount can stand alone. Keep the reference time when the
    // recognizer uses a colon for the decimal separator after an amount verb.
    r=parseVoiceText(@"花了十三",now);
    TEST(CENTS(r)==1300&&EQ(r[@"note"],@""));
    r=parseVoiceText(@"十二点三八",now);
    TEST(CENTS(r)==1238&&EQ(r[@"date"],now));
    r=parseVoiceText(@"花了12:38",now);
    TEST(CENTS(r)==1238&&EQ(r[@"date"],now));
    r=parseVoiceText(@"昨天中午12:38买咖啡花了13",now);
    TEST(CENTS(r)==1300&&EQ(r[@"date"],@"2025-12-31 12:38:00")&&EQ(r[@"note"],@"咖啡"));
    r=parseVoiceText(@"咖啡十二点三八",now);
    TEST(CENTS(r)==1238&&EQ(r[@"note"],@"咖啡"));
    r=parseVoiceText(@"花了12.38买咖啡",now);
    TEST(CENTS(r)==1238&&EQ(r[@"note"],@"咖啡"));
    r=parseVoiceText(@"招商储存卡￥12.38买的咖啡",now);
    TEST(CENTS(r)==1238&&EQ(r[@"from"],@"招商银行")&&EQ(r[@"note"],@"咖啡"));
    r=parseVoiceText(@"招商储蓄卡￥12.38买的咖啡",now);
    TEST(CENTS(r)==1238&&EQ(r[@"from"],@"招商银行")&&EQ(r[@"note"],@"咖啡"));
    r=parseVoiceText(@"微信花了十三买咖啡",now);
    TEST(CENTS(r)==1300&&EQ(r[@"from"],@"微信支付")&&EQ(r[@"note"],@"咖啡"));
    // Preserve the object, recipient and quantity. An explicit note wins.
    r=parseVoiceText(@"给小李买了两杯冰拿铁花了十三",now);
    TEST(CENTS(r)==1300&&EQ(r[@"note"],@"给小李买了两杯冰拿铁"));
    r=parseVoiceText(@"花了13买两杯咖啡",now);
    TEST(CENTS(r)==1300&&EQ(r[@"note"],@"两杯咖啡"));
    r=parseVoiceText(@"花了13买咖啡，备注：给小李",now);
    TEST(CENTS(r)==1300&&EQ(r[@"note"],@"给小李"));
    for(NSString *phrase in @[@"十三",@"13",@"花了十三"]){
        r=parseVoiceText(phrase,now);
        TEST(CENTS(r)==1300&&EQ(r[@"note"],@"")&&EQ(r[@"date"],now));
    }
    for(NSString *phrase in @[@"12:38",@"花了12：38",@"１２．３８",@"花了十三，不对，改成十二点三八",
                              @"花了13，改成：￥12.38",@"13元，实付12:38"]){
        r=parseVoiceText(phrase,now);
        TEST(CENTS(r)==1238&&EQ(r[@"date"],now)&&EQ(r[@"note"],@""));
    }
    for(NSString *phrase in @[@"咖啡原价十五实付十三",@"咖啡实付13，原价15",@"咖啡15元，改成十三",@"咖啡十三，备注："]){
        r=parseVoiceText(phrase,now);
        TEST(CENTS(r)==1300&&EQ(r[@"note"],@"咖啡"));
    }
    for(NSString *lead in @[@"备注，",@"备注是",@"备注：",@"备注写成",@"备 注 改成 "]){
        r=parseVoiceText(F(@"花了13买咖啡，%@客户招待，A 组 12:38",lead),now);
        TEST(CENTS(r)==1300&&EQ(r[@"date"],now)&&EQ(r[@"note"],@"客户招待，A 组 12:38")&&EQ(r[@"category"],@"饮品"));
    }
    r=parseVoiceText(@"微信买咖啡花了十三，备注给小李，支付宝实付20元",now);
    TEST(CENTS(r)==1300&&EQ(r[@"note"],@"给小李，支付宝实付20元")&&EQ(r[@"from"],@"微信支付"));
    TEST(EQ(parseVoiceText(@"花了13买13杯咖啡",now)[@"note"],@"13杯咖啡"));
    for(NSString *phrase in @[@"咖啡12，面包15，总共27",@"原价十五合计十三",@"花了13一共15",@"十五，实际支付十三",
          @"花了十三，不对，十二点三八",@"花了十三，改为十二点三八",@"十三还是十二点三八",@"花了十三，十二点三八",
          @"花了13 12.38",@"花了13，12:38",@"花了13改成",@"实付12，实付15",@"改成十三，改成十五",
          @"实付十三，改成十五",@"咖啡12，面包15，备注实付27",@"付款失败13元",@"花了13欧元",@"花了20美元",
          @"两份咖啡",@"咖啡2杯",@"十二点三八五",@"12月28日",@"下午三点",@"三万万",@"花了13，128",@"咖啡十二面包十五"]){
        TEST(!parseVoiceText(phrase,now));
    }
    TEST(!parseVoiceText(@"咖啡12，面包15",now));
    TEST(CENTS(parseVoiceText(@"原价十五实付十三",now))==1300);
    TEST(!parseVoiceText(@"2026-01-01",now)&&!parseVoiceText(@"昨天中午12:38",now));
    TEST(!parseVoiceText(@"昨晚八点半",now)&&!parseVoiceText(@"花了12.385",now));
    TEST(!parseVoiceText(@"银行卡尾号1234",now)&&!parseVoiceText(@"订单号987654",now));
    NSDictionary *rate=fxParse(@"7.25",now);
    for(NSString *phrase in @[@"花了十三",@"咖啡13美元",@"咖啡USD 13",@"原价20美元，实付13美元"]){
        NSMutableDictionary *draft=voiceDraftInUnit(phrase,now,@"USD",rate);
        TEST(EQ(draft[@"currency"],@"USD")&&entryOriginalAmount(draft)==1300&&draft[@"fxRate"]==rate);
        TEST(CENTS(fxPreparedRow(draft,entryOriginalAmount(draft),draft[@"currency"],draft[@"fxRate"]))==9425);
    }
    TEST(!voiceDraftInUnit(@"花了十三欧元",now,@"USD",rate));
    // A game title wins over 游戏, 充值, 月卡 or 通行证, even when a
    // different subcategory has been used more often.
    for(NSArray *example in @[
        @[@"明朝花了十三",@"鸣潮"],@[@"游戏明朝充值13",@"鸣潮"],@[@"明潮月卡十三元",@"鸣潮"],@[@"给明朝充13",@"鸣潮"],
        @[@"给鸣潮买通行证13",@"鸣潮"],@[@"WuWa月卡13",@"鸣潮"],@[@"星铁充值13",@"星穹铁道"],
        @[@"崩铁月卡13",@"星穹铁道"],@[@"游戏王者皮肤13",@"王者荣耀"],@[@"王者万象棋13",@"王者万象棋"],
        @[@"瓦皮肤13",@"无畏契约"],@[@"铲铲通行证13",@"金铲铲之战"],@[@"燕云十六声月卡13",@"燕云十六声"],
        @[@"绝区零花了13",@"绝区零"],@[@"三角洲行动充值13",@"三角洲行动"],@[@"崩坏3月卡13",@"崩坏3"],
        @[@"重返未来1999月卡13",@"重返未来1999"],@[@"蛋仔充值13",@"蛋仔派对"]]){
        r=parseVoiceText(example[0],now);
        TEST(CENTS(r)==1300&&EQ(r[@"category"],@"游戏")&&EQ(r[@"sub"],example[1]));
        TEST(![r[@"note"] containsString:@"\uFFFC"]);
    }
    r=parseVoiceText(@"微信游戏明朝月卡花了十三，备注明朝那些事",now);
    TEST(EQ(r[@"sub"],@"鸣潮")&&EQ(r[@"note"],@"明朝那些事")&&EQ(r[@"from"],@"微信支付"));
    r=parseVoiceText(@"明朝月卡30",now);
    TEST(EQ(r[@"note"],@"鸣潮月卡")&&CENTS(r)==3000);
    for(NSString *phrase in @[@"明朝历史书花了13",@"买瓦片花了13",@"吃鸡蛋花了13",@"买农药花了13",@"咖啡13备注鸣潮"]){
        r=parseVoiceText(phrase,now);
        TEST(CENTS(r)==1300&&!EQ(r[@"category"],@"游戏"));
    }
    TEST(!parseVoiceText(@"崩坏3",now)&&!parseVoiceText(@"三角洲行动",now));
    TEST(!parseVoiceText(@"明朝30，星铁18",now));
    r=parseVoiceText(@"鸣潮和星铁充值13",now);
    TEST(EQ(r[@"category"],@"游戏")&&EQ(r[@"sub"],@""));
    TEST(!Book[@"myGames"]);
    NSMutableDictionary *pending=voiceDraftInUnit(@"花了十三",now,@"USD",nil);
    TEST(pending&&!pending[@"fxRate"]&&!fxPreparedRow(pending,entryOriginalAmount(pending),@"USD",nil));
    TEST(Book==unchanged&&!ROWS.count);
    NSMutableDictionary *b=[blankBook() mutableCopy];
    b[@"wallet"]=@{@"卡A":@{@"label":@"旅行卡",@"issuer":@"旅行银行",@"type":@1}};
    b[@"extraCats"]=@{@"支出":@[@"模型搭建"]};b[@"removedAccounts"]=@[@"微信支付"];
    Book=b;r=parseVoiceText(@"使用旅行卡模型搭建花了三十块",now);
    TEST(EQ(r[@"from"],@"卡A")&&EQ(r[@"category"],@"模型搭建")&&CENTS(r)==3000);
    TEST(!EQ(parseVoiceText(@"微信买牛奶花了8元",now)[@"from"],@"微信支付"));
    Book=blankBook();
    puts("Voice PASS: Chinese numerals, cents, midnight/month/year/leap rollover, alias, hidden accounts, expense, refund and income");
    return 0;
}
