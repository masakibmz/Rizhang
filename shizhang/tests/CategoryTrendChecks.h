#pragma once
#import "../native-ios/TrendChoices.h"

static int checkTrendChoices(void){
    TEST(Demo);
    Book=blankBook();
    NSDictionary *prefs=@{@"支出":@{@"餐饮":@{@"name":@"我的三餐"}},
                          @"支出/餐饮":@{@"旧项目":@{@"name":@"历史项目",@"removed":@YES}},
                          @"收入/奖励":@{@"季度":@{@"name":@"季度奖金"}}};
    TEST(commit(@{@"categoryPrefs":prefs}));
    NSDictionary *before=Book;
    RZTrendChoices *primary=[[RZTrendChoices alloc]initWithKeys:@[@"餐饮",@"游戏",@"＋ 旧分类"]
        kind:@"支出" parent:nil selected:@"游戏"];
    TEST(![primary isSecondary]&&primary.count==3&&[primary isSelected:[primary keyAt:1]]);
    TEST(EQ([primary titleForKey:[primary keyAt:0]],@"我的三餐"));
    [primary filter:@" 三餐 "];TEST(primary.count==1&&EQ([primary keyAt:0],@"餐饮"));
    [primary filter:@"餐饮"];TEST(primary.count==1&&EQ([primary keyAt:0],@"餐饮"));
    [primary filter:@""];TEST(primary.count==3&&EQ([primary titleForKey:[primary keyAt:2]],@"＋ 旧分类"));

    NSArray *children=@[@"肯德基",@"旧项目",@"",@"全部细项",@"无二级分类"];
    RZTrendChoices *child=[[RZTrendChoices alloc]initWithKeys:children kind:@"支出" parent:@"餐饮" selected:nil];
    TEST([child isSecondary]&&child.count==children.count+1&&![child keyAt:0]&&[child isSelected:nil]);
    TEST(![child isSelected:@""]&&EQ([child titleForKey:nil],@"全部细项"));
    TEST(EQ([child keyAt:3],@"")&&EQ([child titleForKey:@""],@"无二级分类"));
    [child filter:@" kFc "];TEST(child.count==1&&EQ([child keyAt:0],@"肯德基"));
    [child filter:@"历史"];TEST(child.count==1&&EQ([child keyAt:0],@"旧项目"));
    [child filter:@"全部细项"];TEST(child.count==2&&![child keyAt:0]&&EQ([child keyAt:1],@"全部细项"));
    [child filter:@"不存在的项目"];TEST(!child.count);
    [child filter:@" "];TEST(child.count==children.count+1);
    RZTrendChoices *unassigned=[[RZTrendChoices alloc]initWithKeys:@[@""] kind:@"支出" parent:@"三餐" selected:@""];
    TEST(unassigned.count==2&&![unassigned isSelected:nil]&&[unassigned isSelected:[unassigned keyAt:1]]);
    RZTrendChoices *income=[[RZTrendChoices alloc]initWithKeys:@[@"季度"] kind:@"收入" parent:@"奖励" selected:@"季度"];
    [income filter:@"奖金"];TEST(income.count==1&&[income isSelected:[income keyAt:0]]);
    NSMutableArray *many=[NSMutableArray new];
    for(int i=0;i<400;i++)[many addObject:F(@"合成细项%03d",i)];
    RZTrendChoices *large=[[RZTrendChoices alloc]initWithKeys:many kind:@"支出" parent:@"游戏" selected:many.lastObject];
    TEST(large.count==401&&[large isSelected:[large keyAt:400]]);
    [large filter:@"399"];TEST(large.count==1&&[large isSelected:[large keyAt:0]]);
    TEST(Book==before&&!ROWS.count);
    Book=blankBook(); // another ledger must not relabel an open choice sheet
    [primary filter:@"我的三餐"];TEST(primary.count==1&&EQ([primary keyAt:0],@"餐饮"));
    Book=before;
    puts("PASS: read-only trend picker keys, renamed and historical labels, keywords, income, all vs unassigned and 400 choices.");
    return 0;
}

static int checkCategoryTrends(void){
    TEST(checkTrendChoices()==0);
    TEST(Demo);Book=blankBook();Hidden=NO;
    NSMutableArray *entries=[NSMutableArray new];
    void (^add)(NSString *,NSString *,NSString *,NSString *,NSInteger,NSInteger,NSString *)=
      ^(NSString *day,NSString *type,NSString *category,NSString *child,NSInteger amount,NSInteger fee,NSString *flag){
        NSMutableDictionary *r=newRow();
        r[@"date"]=F(@"%@ 12:00:00",day);r[@"type"]=type;r[@"category"]=category;r[@"sub"]=child;
        r[@"amount"]=@(amount);r[@"fee"]=@(fee);r[@"flag"]=flag;r[@"note"]=@"测试项目";
        [entries addObject:[r copy]];
    };
    add(@"2023-12-31",@"支出",@"游戏",@"项目甲",10000,0,@"");
    add(@"2024-01-01",@"退款",@"游戏",@"项目甲",2700,0,@"");
    add(@"2024-01-01",@"支出",@"游戏",@"项目乙",3200,0,@"");
    add(@"2024-01-03",@"支出",@"游戏",@"",1200,0,@"");
    add(@"2024-01-03",@"收入",@"游戏",@"项目甲",49500,0,@"");
    add(@"2024-01-04",@"收入",@"游戏",@"项目甲",99999,0,@"不计收支");
    add(@"2024-02-29",@"支出",@"游戏",@"项目甲",3250,0,@"不计预算");
    add(@"2024-02-29",@"支出",@"游戏",@"项目甲",99999,0,@"不计收支");
    add(@"2024-02-29",@"支出",@"学习",@"项目甲",1950,0,@"");
    add(@"2024-03-05",@"支出",@"游戏",@"项目乙",555,0,@"");
    add(@"2024-03-10",@"退款",@"游戏",@"项目乙",555,0,@"");
    add(@"2024-04-10",@"支出",@"购物",@"项目甲",5000,0,@"");
    add(@"2024-05-10",@"退款",@"购物",@"项目甲",5000,0,@"");
    add(@"2024-06-01",@"还款",@"",@"",55000,23,@"");
    add(@"2024-06-02",@"转账",@"",@"",100000,0,@"");
    add(@"2025-01-01",@"支出",@"游戏",@"项目甲",15,0,@"");
    NSDictionary *prefs=@{@"支出":@{@"游戏":@{@"name":@"休闲"}},
                          @"支出/游戏":@{@"项目甲":@{@"name":@"测试项目"}}};
    for(int sorted=0;sorted<=1;sorted++){
        TEST(commit(@{@"rows":sorted?sortedRows(entries):[entries copy],@"categoryPrefs":prefs}));
        NSDictionary *snapshot=Book;
        RZTrendIndex *history=[[RZTrendIndex alloc]initWithRows:ROWS income:NO];
        TEST(([history->years isEqual:@[@"2025",@"2024",@"2023"]]));
        TEST(![history->names containsObject:@"转账"]);
        RZTrendSeries *all=[history series:@"游戏" sub:nil],*child=[history series:@"游戏" sub:@"项目甲"];
        RZTrendSeries *none=[history series:@"游戏" sub:@""],*other=[history series:@"游戏" sub:@"项目乙"];
        TEST(all->amount==14965&&all->rows.count==8&&all->children.count==3);
        TEST(child->amount==10565&&child->rows.count==4&&none->amount==1200&&other->amount==3200);
        TEST(![history series:@"学习" sub:@"项目乙"]&&![history series:@"未记账" sub:nil]);
        TEST(EQ(trendTitle(@"游戏",nil,NO),@"休闲")&&EQ(trendTitle(@"游戏",@"项目甲",NO),@"测试项目"));
        NSArray *keys=trendKeys(all->children);
        TEST(EQ(trendMatchedChild(keys,@"游戏",NO,@" 测试项目 "),@"项目甲"));
        TEST(EQ(trendMatchedChild(keys,@"游戏",NO,@"项目甲"),@"项目甲"));
        TEST(!trendMatchedChild(keys,@"游戏",NO,@"项目")&&!trendMatchedChild(keys,@"游戏",NO,@""));
        RZTrendTotal *jan=child->periods[@"2024-01"],*feb=child->periods[@"2024-02"],*year=child->periods[@"2024"];
        TEST(jan->amount==-2700&&feb->amount==3250&&year->amount==550&&year->rows.count==2);
        RZTrendTotal *zero=other->periods[@"2024-03"];
        TEST(zero&&zero->amount==0&&zero->rows.count==2&&!other->periods[@"2024-07"]);
        NSArray *months=trendMonths(@"2024");
        TEST(months.count==12&&EQ(months.firstObject,@"2024-01")&&EQ(months.lastObject,@"2024-12"));
        NSDictionary *annual=annualReport(@"2024-12",NO);
        NSArray *bars=reportBars(@[annual],YES,nil),*onlyGames=reportBars(@[annual],YES,@"游戏");
        TEST(bars.count==12&&onlyGames.count==12);
        NSInteger annualSum=0,categorySum=0;
        for(int i=0;i<12;i++){
            RZReportBar *bar=bars[i],*games=onlyGames[i];
            NSDictionary *month=reportData(rowsFor(months[i]),NO);
            RZReportBar *recent=reportBars(@[month],NO,nil).firstObject;
            TEST(bar->amount==N(month[@"net"])&&bar->amount==recent->amount&&[bar->keys isEqual:recent->keys]);
            TEST(games->amount==N(reportSection(month,@"游戏")[@"v"]));
            double weight=0;
            for(NSString *key in bar->keys){
                TEST(barShare(bar,key)==barShare(recent,key));weight+=barShare(bar,key);
            }
            TEST(bar->amount?(weight>.999999999&&weight<1.000000001):weight==0);
            annualSum+=bar->amount;categorySum+=games->amount;
        }
        RZReportBar *janBar=bars[0],*aprBar=bars[3],*mayBar=bars[4],*junBar=bars[5];
        TEST(janBar->amount==1700&&barShare(janBar,@"游戏")==1);
        TEST(barShare(aprBar,@"购物")==1&&barShare(mayBar,@"购物")==1&&mayBar->amount==-5000);
        TEST(junBar->amount==23&&barShare(junBar,@"还款")==1);
        TEST(annualSum==N(annual[@"net"])&&categorySum==4950);
        for(NSString *p in history->names){
            RZTrendSeries *group=[history series:p sub:nil];
            NSInteger fromChildren=0,fromYears=0;
            for(NSString *sub in group->children)fromChildren+=[history series:p sub:sub]->amount;
            for(NSString *yr in history->years){
                RZTrendTotal *yearSum=group->periods[yr];if(!yearSum)continue;
                NSInteger fromMonths=0,count=0;
                for(NSString *month in trendMonths(yr)){
                    RZTrendTotal *bucket=group->periods[month];if(!bucket)continue;
                    TEST(bucket->amount==sum(bucket->rows,nil).out);
                    fromMonths+=bucket->amount;count+=bucket->rows.count;
                }
                TEST(fromMonths==yearSum->amount&&count==yearSum->rows.count);
                fromYears+=fromMonths;
            }
            TEST(fromChildren==group->amount&&fromYears==group->amount);
        }
        RZTrendIndex *in=[[RZTrendIndex alloc]initWithRows:ROWS income:YES];
        RZTrendSeries *earned=[in series:@"游戏" sub:@"项目甲"];
        TEST(in->years.count==1&&earned->amount==49500&&earned->rows.count==1&&Book==snapshot);
    }
    RZTrendIndex *empty=[[RZTrendIndex alloc]initWithRows:@[] income:NO];
    TEST(!empty->names.count&&!empty->years.count&&![empty series:nil sub:nil]);
    Book=blankBook();
    puts("PASS: month/year category and child totals, uncategorized rows, exact names, refunds, transfers, income, yearly stacks and drill-down parity.");
    return 0;
}
