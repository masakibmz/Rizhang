#pragma once
// A bar is always one calendar month. The annual summary has already
// accumulated each group's signed series, so scrubbing needs no row scan.
@interface RZReportBar:NSObject{
 @public NSInteger amount;
    NSArray *keys;
    NSDictionary *values;
    double magnitude;
}
@end
@implementation RZReportBar @end

static double barShare(RZReportBar *bar,NSString *key){
    NSInteger value=N(bar->values[key]);
    if(!value||!bar->magnitude)return 0;
    return (value<0?-(double)value:(double)value)/bar->magnitude;
}
static NSArray *reportBars(NSArray *summaries,BOOL annual,NSString *focus){
    NSMutableArray *result=[NSMutableArray new];
    for(NSInteger i=0;i<(annual?12:summaries.count);i++){
        NSDictionary *summary=summaries[annual?0:i],*groups=summary[@"groups"];
        NSString *month=annual?F(@"%02ld",(long)i+1):nil;
        NSDictionary *scope=focus?groups[focus]:summary;
        RZReportBar *bar=[RZReportBar new];
        bar->amount=annual?N(scope[@"series"][month]):N(scope[focus?@"v":@"net"]);
        NSMutableDictionary *values=[NSMutableDictionary new];
        // Height is the net amount. As on the ring, only groups contributing
        // in the direction of the net can occupy a positive share of a bar.
        if(bar->amount)for(NSString *key in (focus?@[focus]:groups.allKeys)){
            NSDictionary *g=groups[key];
            NSInteger n=annual?N(g[@"series"][month]):N(g[@"v"]);
            if(!n||(n<0)!=(bar->amount<0))continue;
            values[key]=@(n);bar->magnitude+=n<0?-(double)n:(double)n;
        }
        bar->keys=[values.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
            return compareDialKeys(a,b);
        }];
        bar->values=values;
        [result addObject:bar];
    }
    return result;
}
