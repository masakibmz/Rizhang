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
