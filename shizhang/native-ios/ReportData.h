#pragma once
static NSString *reportPickerDate(NSString *period,NSString *day){
    return period.length==7&&!EQ(period,prefix(day,7))?F(@"%@-01",period):day;
}
// The report keeps a month cursor in both modes. This makes a return
// from the annual trend land on the month under the finger.
static NSString *reportMonthInYear(NSString *period,NSInteger year){
    if(year<1||year>9999)return period;
    return F(@"%04ld-%@",(long)year,piece(period,5,2));
}
static NSArray *reportYears(NSString *period,NSString *current){
    NSMutableDictionary *years=[NSMutableDictionary new];
    years[prefix(period,4)]=years[prefix(current,4)]=@1;
    for(NSString *month in catalog()[@"months"]){
        NSString *year=prefix(month,4);
        if(N(year)>=1&&N(year)<=9999)years[year]=@1;
    }
    return [years.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){return [b compare:a];}];
}
static NSString *reportTitle(NSString *key,BOOL income){
    return categoryTitle(income?@"收入":@"支出",nil,key);
}
static long dialOrder(NSString *key){
    NSNumber *order=RZLibrary[@"dialOrder"][standardLabel(key)];
    if(order)return N(order);
    return 1000+(key.length?[key characterAtIndex:0]:0);
}
static unsigned dialInk(NSString *key){
    NSArray *palette=RZLibrary[@"dialPalette"];
    return palette.count?(unsigned)N(palette[dialOrder(key)%palette.count]):0x4269f5;
}
static NSComparisonResult compareDialKeys(NSString *a,NSString *b){
    long x=dialOrder(a),y=dialOrder(b);
    return x==y?[a compare:b]:x<y?-1:1;
}
static NSInteger reportValue(NSDictionary *r,BOOL income){
    return income?(EQ(r[@"type"],@"收入")&&![r[@"flag"] containsString:@"收支"]?CENTS(r):0):spending(r,NO);
}
static NSString *reportCategory(NSDictionary *r){
    return text(r[@"category"]).length?r[@"category"]:r[@"type"];
}
static NSDictionary *buildReportData(NSArray *rows,BOOL income,BOOL annual){
    NSMutableDictionary *groups=[NSMutableDictionary new];
    NSMutableDictionary *series=annual?[NSMutableDictionary new]:nil;
    NSMutableArray *included=[NSMutableArray new];
    for(NSDictionary *r in rows){
        NSInteger value=reportValue(r,income);
        if(!value)continue;
        NSString *name=reportCategory(r);
        NSMutableDictionary *g=bucket(groups,name);
        if(!g[@"rows"]){g[@"name"]=name;g[@"rows"]=[NSMutableArray new];}
        addCount(g,@"v",value);[g[@"rows"] addObject:r];[included addObject:r];
        if(annual){
            NSString *m=piece(r[@"date"],5,2);
            addCount(series,m,value);addCount(bucket(g,@"series"),m,value);
        }
    }
    NSArray *rank=[groups.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        NSInteger x=N(groups[a][@"v"]),y=N(groups[b][@"v"]);return x==y?[a compare:b]:x>y?-1:1;
    }];
    NSInteger total=0;
    for(NSString *key in rank)if(N(groups[key][@"v"])>0)total+=N(groups[key][@"v"]);
    Totals t=sum(rows,nil);
    return @{@"ranking":rank,@"groups":groups,@"rows":rows,@"included":included,@"income":@(t.in),@"expense":@(t.out),
             @"series":series?:[NSDictionary new],
             @"net":@(income?t.in:t.out),@"total":@(total)};
}
static NSDictionary *reportData(NSArray *rows,BOOL income){return buildReportData(rows,income,NO);}
static NSDictionary *annualReport(NSString *period,BOOL income){
    return buildReportData(rowsFor(prefix(period,4)),income,YES);
}
// Selection changes emphasis only. Every positive group in this period
// keeps its own value, rows and angular order, regardless of its rank.
static NSArray *reportSlices(NSDictionary *data){
    NSMutableArray *parts=[NSMutableArray new];
    for(NSString *name in data[@"ranking"]){
        NSDictionary *group=data[@"groups"][name];
        if(N(group[@"v"])>0)[parts addObject:group];
    }
    return [parts sortedArrayUsingComparator:^NSComparisonResult(NSDictionary *a,NSDictionary *b){
        return compareDialKeys(a[@"name"],b[@"name"]);
    }];
}
// The ring, detail heading, full list and trend all use this one group.
// Preserve a chosen category when a different period has no matches.
static NSDictionary *reportSection(NSDictionary *data,NSString *key){
    if(!key)return nil;
    return data[@"groups"][key]?:@{@"name":key,@"v":@0,@"rows":[NSArray array]};
}
static __weak NSArray *windowRows;
static BOOL windowIncome;
static NSDictionary *windowData;
static NSArray *monthWindow(NSArray *months,BOOL income){
    // Retain only the last window. Moving one month commonly reuses five
    // aggregates, and a new row snapshot or income mode invalidates them.
    NSArray *rows=ROWS;
    if(!rows||windowRows!=rows||income!=windowIncome)windowData=nil;
    NSMutableDictionary *next=[NSMutableDictionary new];
    NSMutableArray *window=[NSMutableArray new];
    for(NSString *m in months){
        NSDictionary *month=windowData[m]?:reportData(rowsFor(m),income);
        next[m]=month;[window addObject:month];
    }
    windowRows=rows;windowIncome=income;windowData=next;
    return window;
}
#import "ReportBars.h"
#import "CategoryTrendData.h"
