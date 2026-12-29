#pragma once
// Only physical funds change net worth. Earmarks and goal reservations
// remain in their original accounts. A positive credit balance is an asset.
typedef struct {NSInteger assets,liabilities,net,known,missing,excluded;} RZNetWorth;
static RZNetWorth netWorth(void){
    RZNetWorth value={0};
    for(NSString *key in accounts()){
        if(excludedFromWorth(key)){value.excluded++;continue;}
        if(!knownAccount(key)){value.missing++;continue;}
        NSInteger actual=actualFunds(key);
        if(actual<0)value.liabilities-=actual;else value.assets+=actual;
        value.known++;
    }
    value.net=value.assets-value.liabilities;
    return value;
}

// Capture all state that depends on Book on the main thread. A deliberately
// excluded account still has its own independent trend.
static NSDictionary *worthSnapshot(NSString *account,NSString *todayKey){
    NSMutableDictionary *funds=[NSMutableDictionary new],*since=[NSMutableDictionary new],*credit=[NSMutableDictionary new];
    NSInteger missing=0,excluded=0;
    for(NSString *key in accounts()){
        if(account&&!EQ(key,account))continue;
        if(!account&&excludedFromWorth(key)){excluded++;continue;}
        if(!knownAccount(key)){missing++;continue;}
        funds[key]=@(actualFunds(key));credit[key]=@(creditType(accountKind(key)));
        NSString *start=prefix(text(accountInfo(key)[@"worthSince"]),10);
        if(start.length==10&&validLedgerStamp(F(@"%@ 00:00:00",start)))since[key]=start;
    }
    return @{@"funds":[funds copy],@"credit":[credit copy],@"since":[since copy],@"today":todayKey,
        @"rows":ROWS,@"adjustments":arrayOrEmpty(Book[@"adjustments"]),@"missing":@(missing),@"excluded":@(excluded)};
}
static NSInteger worthYears(NSInteger year){
    NSInteger previous=year-1;
    return previous*365+previous/4-previous/100+previous/400;
}
// Inverse of civilDay. Avoid crossing DST boundaries when dragging by one day.
static NSString *worthDate(NSInteger day){
    if(day<1||day>worthYears(10000))return @"";
    NSInteger year=(day-1)*400/146097+1;
    while(worthYears(year)>=day)year--;
    while(worthYears(year+1)<day)year++;
    NSInteger month=1,remaining=day-worthYears(year);
    while(remaining>lastDayOfMonth(year,month)){remaining-=lastDayOfMonth(year,month);month++;}
    return F(@"%04ld-%02ld-%02ld",(long)year,(long)month,(long)remaining);
}
static NSInteger worthMovement(NSDictionary *row,NSString *account){
    NSInteger change=balanceChange(row,account),reserve=reserveChange(row);
    if(reserve&&text(row[@"from"]).length&&text(row[@"to"]).length&&!EQ(row[@"from"],row[@"to"])){
        if(EQ(reserveOrigin(row),account))change+=reserve;
        if(EQ(reserveDestination(row),account))change-=reserve;
    }
    return change;
}
@interface RZWorthSeries:NSObject {
 @public NSArray *days,*totals,*coverage;
    NSInteger first,last,missing,excluded;
    BOOL future,undated;
}
@end
@implementation RZWorthSeries @end
static NSInteger worthIndex(RZWorthSeries *series,NSInteger day){
    NSInteger low=0,high=(NSInteger)series->days.count;
    while(low<high){
        NSInteger mid=low+(high-low)/2;
        if(N(series->days[mid])<=day)low=mid+1;
        else high=mid;
    }
    return low-1;
}
static void worthDelta(NSMutableDictionary *changes,NSMutableDictionary *opening,NSDictionary *bounds,
                       NSString *key,NSString *date,NSInteger amount){
    if(bounds[key]&&[date compare:bounds[key]]<0)return;
    if(!changes[date])changes[date]=@0;
    addCount(changes,date,amount);
    addCount(opening,key,-amount);
}
// Back out each eligible movement from today's balance, then replay per day.
// An initialization introduces a balance only on that day. Undated legacy
// bases form the opening position at the first recorded event in this scope.
static RZWorthSeries *worthHistory(NSDictionary *source){
    NSDictionary *funds=source[@"funds"],*credit=source[@"credit"];
    NSString *todayKey=source[@"today"];
    RZWorthSeries *series=[RZWorthSeries new];
    series->missing=N(source[@"missing"]);series->excluded=N(source[@"excluded"]);
    if(!funds.count||!validLedgerStamp(F(@"%@ 00:00:00",todayKey)))return series;
    NSMutableDictionary *bounds=[source[@"since"] mutableCopy],*opening=[funds mutableCopy];
    NSMutableDictionary *changes=[NSMutableDictionary new],*starts=[NSMutableDictionary new];
    changes[todayKey]=@0;
    for(NSDictionary *event in source[@"adjustments"]){
        NSString *key=event[@"account"];
        if(!funds[key]||N(event[@"credit"])!=N(credit[key])||N(event[@"known"]))continue;
        NSString *day=prefix(event[@"date"],10);
        if(!bounds[key]||[day compare:bounds[key]]>0)bounds[key]=day;
    }
    for(NSString *key in funds)if([bounds[key] compare:todayKey]>0){bounds[key]=todayKey;series->future=YES;}
    for(NSDictionary *event in source[@"adjustments"]){
        NSString *key=event[@"account"];
        if(!funds[key]||N(event[@"credit"])!=N(credit[key])||!N(event[@"known"]))continue;
        NSString *day=prefix(event[@"date"],10);
        if([day compare:todayKey]>0){day=todayKey;series->future=YES;}
        worthDelta(changes,opening,bounds,key,day,N(event[@"delta"]));
    }
    for(NSDictionary *row in source[@"rows"])@autoreleasepool{
        NSString *a=row[@"from"],*b=row[@"to"];
        BOOL from=funds[a]!=nil,to=moveRow(row)&&!EQ(a,b)&&funds[b]!=nil;
        if(!from&&!to)continue;
        NSString *day=prefix(row[@"date"],10);
        if(!validLedgerStamp(row[@"date"])){day=todayKey;series->undated=YES;}
        if([day compare:todayKey]>0){day=todayKey;series->future=YES;}
        if(from)worthDelta(changes,opening,bounds,a,day,worthMovement(row,a));
        if(to)worthDelta(changes,opening,bounds,b,day,worthMovement(row,b));
    }
    NSString *first=todayKey;
    for(NSString *day in changes)if([day compare:first]<0)first=day;
    for(NSString *key in bounds)if([bounds[key] compare:first]<0)first=bounds[key];
    for(NSString *key in opening){
        NSString *day=bounds[key]?:first;
        addCount(changes,day,N(opening[key]));addCount(starts,day,1);
    }
    NSArray *sorted=[changes.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){return [a compare:b];}];
    NSMutableArray *days=[NSMutableArray new],*totals=[NSMutableArray new],*coverage=[NSMutableArray new];
    NSInteger amount=0,known=0;
    for(NSString *date in sorted){
        amount+=N(changes[date]);known+=N(starts[date]);
        if(!known)continue;
        [days addObject:@(civilDay(date))];[totals addObject:@(amount)];[coverage addObject:@(known)];
    }
    series->days=days;series->totals=totals;series->coverage=coverage;
    series->first=N(days.firstObject);series->last=N(days.lastObject);
    return series;
}

// Retain the high and low of each screen column, in their original order.
// Cursor queries always use the full series, including omitted days.
enum { RZWorthColumns=260 };
@interface RZWorthRange:NSObject{
 @public NSInteger first,last,minimum,maximum;
    NSArray *indices;
}
@end
@implementation RZWorthRange @end
// Compute distances in cents before converting to doubles. Unsigned
// subtraction also represents the full span across negative and positive
// balances without overflowing the signed range.
static double worthPlotRatio(NSInteger value,NSInteger minimum,NSInteger maximum){
    if(minimum>=maximum)return .5;
    if(value<=minimum)return 1;
    if(value>=maximum)return 0;
    NSUInteger span=(NSUInteger)maximum-(NSUInteger)minimum;
    NSUInteger distance=(NSUInteger)maximum-(NSUInteger)value;
    return (double)distance/(double)span;
}

// Use integral cents even for a one-cent range above the precision of a
// double. Select a 1/2/5 step with at most five intervals, including zero
// whenever the trace crosses it. Do not stretch the underlying data range.
enum { RZWorthTickCount=6 };
typedef struct {NSInteger values[RZWorthTickCount],step;int count;} RZWorthAxis;
static RZWorthAxis worthAxis(NSInteger minimum,NSInteger maximum){
    RZWorthAxis axis={0};
    if(minimum>=maximum){axis.values[0]=minimum;axis.count=1;return axis;}
    NSUInteger span=(NSUInteger)maximum-(NSUInteger)minimum;
    NSUInteger target=span/5+(span%5!=0),step=1;
    while(step<=target/10)step*=10;
    if(step<target)step*=target<=2*step?2:target<=5*step?5:10;
    axis.step=(NSInteger)step;
    NSInteger rem=minimum%axis.step;
    NSInteger tick=minimum+(rem>0?axis.step-rem:-rem);
    while(axis.count<RZWorthTickCount){
        axis.values[axis.count++]=tick;
        if((NSUInteger)maximum-(NSUInteger)tick<step)break;
        tick+=axis.step;
    }
    return axis;
}
static NSString *worthTickLabel(NSInteger value,NSInteger step,BOOL mask){
    if(mask)return @"";
    if(value==0)return @"¥0";
    NSUInteger mag=value<0?0-(NSUInteger)value:(NSUInteger)value;
    NSString *sign=value<0?@"−¥":@"¥";
    NSUInteger unit=0;
    if(mag>=10000000000ULL&&(!step||step>=100000000))unit=10000000000ULL;
    else if(mag>=1000000&&(!step||step>=10000))unit=1000000;
    if(unit){
        NSString *suffix=unit==1000000?@"万":@"亿";
        double amount=(double)mag/unit;
        if(mag%unit==0)return F(@"%@%.0f%@",sign,amount,suffix);
        if(mag%(unit/10)==0)return F(@"%@%.1f%@",sign,amount,suffix);
        return F(@"%@%.2f%@",sign,amount,suffix);
    }
    unsigned long long yuan=mag/100;
    unsigned cents=(unsigned)(mag%100);
    if(!cents)return F(@"%@%llu",sign,yuan);
    if(cents%10==0)return F(@"%@%llu.%u",sign,yuan,cents/10);
    return F(@"%@%llu.%02u",sign,yuan,cents);
}
static RZWorthRange *worthRange(RZWorthSeries *series,NSInteger length){
    if(!series->days.count)return nil;
    RZWorthRange *range=[RZWorthRange new];
    range->last=series->last;
    range->first=length&&series->last-series->first>=length?series->last-length+1:series->first;
    NSInteger start=worthIndex(series,range->first),span=range->last-range->first;
    if(span<=0)span=1;
    range->minimum=range->maximum=N(series->totals[start]);
    NSMutableArray *trace=[NSMutableArray new];
    [trace addObject:@(start)];
    for(NSInteger i=start+1;i<series->days.count;){
        NSInteger low=i,high=i,bucket=(N(series->days[i])-range->first)*RZWorthColumns/span;
        do{
            NSInteger n=N(series->totals[i]);
            if(n<range->minimum)range->minimum=n;
            if(n>range->maximum)range->maximum=n;
            if(n<N(series->totals[low]))low=i;
            if(n>N(series->totals[high]))high=i;
            i++;
        }while(i<series->days.count&&(N(series->days[i])-range->first)*RZWorthColumns/span==bucket);
        [trace addObject:@(low<high?low:high)];
        if(low!=high)[trace addObject:@(low<high?high:low)];
        if(i-1!=low&&i-1!=high)[trace addObject:@(i-1)];
    }
    range->indices=trace;
    return range;
}
