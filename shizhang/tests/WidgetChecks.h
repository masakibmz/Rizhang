#pragma once
#import "../native-ios/WidgetSnapshot.h"
static int checkWidget(void){
    NSMutableDictionary *snapshot=[blankBook() mutableCopy];
    NSMutableArray *list=[NSMutableArray new];
    for(NSArray *values in @[
        @[@"2026-11-30 10:04:02",@"支出",@1200,@""],
        @[@"2026-12-03 22:10:01",@"转账",@9000,@""],
        @[@"2026-12-03 07:28:10",@"退款",@101,@""],
        @[@"2026-12-02 12:30:20",@"支出",@1255,@"不计预算"],
        @[@"2026-12-03 23:10:20",@"支出",@502,@"不计收支"],
        @[@"2026-12-03 12:20:00",@"收入",@10000,@""]]){
        NSMutableDictionary *r=newRow();r[@"date"]=values[0];r[@"type"]=values[1];r[@"amount"]=values[2];r[@"flag"]=values[3];
        r[@"note"]=@"private";r[@"from"]=@"secret";if(moveRow(r))r[@"fee"]=@4;
        [list addObject:[r copy]];
    }
    snapshot[@"rows"]=list;snapshot[@"budget"]=@700;
    NSDictionary *data=widgetSnapshot(snapshot,@"2026-12-03",NO);
    TEST(N(data[@"todayExpense"])==-97&&N(data[@"monthExpense"])==1158);
    TEST(N(data[@"budgetSpent"])==405&&N(data[@"budgetRemaining"])==295);
    TEST([data[@"recent"] count]==3&&EQ(data[@"recent"][0][@"date"],@"2026-12-03 23:10"));
    for(NSDictionary *r in data[@"recent"])TEST(!r[@"id"]&&!r[@"note"]&&!r[@"from"]&&!r[@"source"]);
    NSDictionary *hidden=widgetSnapshot(snapshot,@"2026-12-03",YES);
    TEST(N(hidden[@"masked"])&&!hidden[@"budget"]&&!hidden[@"todayExpense"]&&![hidden[@"recent"] count]);
    TEST(EQ(ledgerURLAction(@"shizhang://entry"),@"entry")&&EQ(ledgerURLAction(@"SHIZHANG://ocr/"),@"ocr"));
    TEST(EQ(ledgerURLAction(@"shizhang://voice"),@"voice")&&!ledgerURLAction(@"shizhang://entry?amount=10"));
    TEST(!ledgerURLAction(@"https://entry")&&!ledgerURLAction(@"shizhang://delete")&&!ledgerURLAction(nil));
    TEST(EQ(ledgerLaunchAction(nil,YES),@"entry")&&!ledgerLaunchAction(nil,NO));
    TEST(EQ(ledgerLaunchAction(@"shizhang://voice",YES),@"voice"));
    TEST(EQ(ledgerLaunchAction(@"shizhang://ocr",YES),@"ocr"));
    TEST(EQ(ledgerLaunchAction(@"shizhang://entry",NO),@"entry"));
    TEST(!ledgerLaunchAction(@"shizhang://delete",YES));
    puts("Widget PASS: daily/monthly totals, budget, newest three, redaction and exact link allowlist");
    return 0;
}
