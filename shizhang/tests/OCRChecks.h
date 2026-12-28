#pragma once
#import "../native-ios/OCRParser.h"
static int checkOCR(void){
    Book=blankBook();
    NSDictionary *unchanged=Book;
    NSString *now=@"2026-03-01 10:03:59";
    NSString *wx=@"19:22\n微信支付\n支付成功\n海底捞火锅\n-￥150.00\n实付金额：￥128.50\n优惠券 ¥21.50\n商户全称\n海底捞火锅\n交易时间\n2026年2月28日 19:18:02\n支付方式：微信支付\n余额 ¥1,270.21\n商户单号：202602284567890";
    NSDictionary *r=parseOCRText(wx,now);
    TEST(r&&CENTS(r)==12850&&EQ(r[@"type"],@"支出")&&EQ(r[@"from"],@"微信支付")&&EQ(r[@"category"],@"餐饮"));
    TEST(EQ(r[@"note"],@"海底捞火锅")&&EQ(r[@"date"],@"2026-02-28 19:18:02")&&!r[@"receiptPhotos"]);
    r=parseOCRText(@"支付宝\n收款成功\n+1,288.06\n付款方:样例公司\n到账时间:2026/2/27 12:30\n余额:8888.25",now);
    TEST(CENTS(r)==128806&&EQ(r[@"type"],@"收入")&&EQ(r[@"from"],@"支付宝")&&EQ(r[@"date"],@"2026-02-27 12:30:00"));
    r=parseOCRText(@"银行卡账单\n退款成功\n原价 ¥155.00\n退款金额\n３８．０９元\n入账账户 招商银行(1234)\n交易日期 2024-02-29",now);
    TEST(EQ(r[@"type"],@"退款")&&CENTS(r)==3809&&EQ(r[@"from"],@"招商银行")&&[r[@"date"] hasPrefix:@"2024-02-29"]);
    r=parseOCRText(@"星巴克\n-¥ 28.00\n付款方式 支付宝\n商品说明：星巴克咖啡",now);
    TEST(CENTS(r)==2800&&EQ(r[@"category"],@"饮品")&&EQ(r[@"from"],@"支付宝"));
    TEST(CENTS(parseOCRText(@"收银台\n总计 8元\n订单编号 87128827777",now))==800);
    TEST(!parseOCRText(@"交易单号：123456789123\n余额：¥800.00\n卡号 4321",now));
    TEST(!parseOCRText(@"实付 ¥4.55\n实付 ¥40.55",now)&&!parseOCRText(@"支付失败\n￥88",now));
    TEST(!parseOCRText(@"收款金额 $11.50",now)&&!parseOCRText(@"实付 0.001元",now)&&!parseOCRText(@"",now));
    TEST(!parseOCRText(@"余额\n¥1980.50\n卡号 4377",now));
    NSDictionary *rate=fxParse(@"7.25",now);
    NSMutableDictionary *usd=ocrDraftInUnit(@"实付金额：$12.38",now,@"USD",rate);
    TEST(entryOriginalAmount(usd)==1238&&EQ(usd[@"currency"],@"USD")&&usd[@"fxRate"]==rate);
    TEST(!ocrDraftInUnit(@"实付金额：￥12.38",now,@"USD",rate));
    TEST(Book==unchanged&&!ROWS.count);
    puts("OCR PASS: payment priority, merchant, banks, date, income, refund, rejection and no write before confirmation");
    return 0;
}
