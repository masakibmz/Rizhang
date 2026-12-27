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
static NSString *const remainingKey=@"\u2063其余分类";
static NSString *reportTitle(NSString *key,BOOL income){
    return EQ(key,remainingKey)?@"其余分类":categoryTitle(income?@"收入":@"支出",nil,key);
}
static long dialOrder(NSString *key){
    if(EQ(key,remainingKey))return -1;
    NSNumber *order=RZLibrary[@"dialOrder"][standardLabel(key)];
    if(order)return N(order);
    return 1000+(key.length?[key characterAtIndex:0]:0);
}
static unsigned dialInk(NSString *key){
    if(EQ(key,remainingKey))return 0x94a4bd;
    NSArray *palette=RZLibrary[@"dialPalette"];
    return palette.count?(unsigned)N(palette[dialOrder(key)%palette.count]):0x4269f5;
}
static NSDictionary *buildReportData(NSArray *rows,BOOL income,BOOL annual){
    NSMutableDictionary *groups=[NSMutableDictionary new];
    NSMutableDictionary *series=annual?[NSMutableDictionary new]:nil;
    NSMutableArray *included=[NSMutableArray new];
    for(NSDictionary *r in rows){
        long value=income?(EQ(r[@"type"],@"收入")&&![r[@"flag"] containsString:@"收支"]?CENTS(r):0):spending(r,NO);
        if(!value)continue;
        NSString *name=text(r[@"category"]).length?r[@"category"]:r[@"type"];
        NSMutableDictionary *g=bucket(groups,name);
        if(!g[@"rows"]){g[@"name"]=name;g[@"rows"]=[NSMutableArray new];}
        addCount(g,@"v",value);[g[@"rows"] addObject:r];[included addObject:r];
        if(annual){
            NSString *m=piece(r[@"date"],5,2);
            addCount(series,m,value);addCount(bucket(g,@"series"),m,value);
        }
    }
    NSArray *rank=[groups.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        long x=N(groups[a][@"v"]),y=N(groups[b][@"v"]);return x==y?[a compare:b]:x>y?-1:1;
    }];
    long total=0,positive=0;
    for(NSString *key in rank)if(N(groups[key][@"v"])>0){total+=N(groups[key][@"v"]);positive++;}
    Totals t=sum(rows,nil);
    return @{@"ranking":rank,@"groups":groups,@"rows":rows,@"included":included,@"income":@(t.in),@"expense":@(t.out),
             @"series":series?:[NSDictionary new],
             @"net":@(income?t.in:t.out),@"total":@(total),@"positive":@(positive)};
}
static NSDictionary *reportData(NSArray *rows,BOOL income){return buildReportData(rows,income,NO);}
static NSDictionary *annualReport(NSString *period,BOOL income){
    return buildReportData(rowsFor(prefix(period,4)),income,YES);
}
static NSArray *reportSlices(NSDictionary *data,NSString *focus){
    NSMutableArray *parts=[NSMutableArray new],*rest=[NSMutableArray new];
    NSMutableDictionary *series=[NSMutableDictionary new];
    long sumRest=0,limit=N(data[@"positive"])>7?6:7,rank=0;
    for(NSString *name in data[@"ranking"]){
        NSDictionary *g=data[@"groups"][name];long v=N(g[@"v"]);
        if(v<=0)continue;
        if(rank++<limit||EQ(name,focus))[parts addObject:g];
        else {
            sumRest+=v;[rest addObjectsFromArray:g[@"rows"]];
            for(NSString *m in g[@"series"])addCount(series,m,N(g[@"series"][m]));
        }
    }
    if(sumRest)[parts addObject:@{@"name":remainingKey,@"rows":sortedRows(rest),@"v":@(sumRest),@"series":series}];
    return [parts sortedArrayUsingComparator:^NSComparisonResult(NSDictionary *a,NSDictionary *b){
        long x=dialOrder(a[@"name"]),y=dialOrder(b[@"name"]);
        return x==y?[a[@"name"] compare:b[@"name"]]:x<y?-1:1;
    }];
}
// The ring, detail heading, full list and trend all use this one group.
// Preserve a chosen category when a different period has no matches.
static NSDictionary *reportSection(NSDictionary *data,NSArray *parts,NSString *key){
    if(!key)return nil;
    for(NSDictionary *part in parts)if(EQ(part[@"name"],key))return part;
    return data[@"groups"][key]?:@{@"name":key,@"v":@0,@"rows":[NSArray array]};
}
static NSArray *monthWindow(NSArray *months,BOOL income){
    // Retain only the last window. Moving one month commonly reuses five
    // aggregates, and a new row snapshot or income mode invalidates them.
    static __weak NSArray *source;
    static BOOL priorIncome;
    static NSDictionary *prior;
    NSArray *rows=ROWS;
    if(!rows||source!=rows||income!=priorIncome)prior=nil;
    NSMutableDictionary *next=[NSMutableDictionary new];
    NSMutableArray *window=[NSMutableArray new];
    for(NSString *m in months){
        NSDictionary *month=prior[m]?:reportData(rowsFor(m),income);
        next[m]=month;[window addObject:month];
    }
    source=rows;priorIncome=income;prior=next;
    return window;
}
