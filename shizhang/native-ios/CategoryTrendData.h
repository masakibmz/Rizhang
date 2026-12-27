#pragma once
// One read-only snapshot per trend sheet. Use the same stable keys, signed
// cents and inclusion rules as ReportData. Keep references to the actual
// rows so a drill-down cannot pick up a similarly named category or note.
@interface RZTrendTotal:NSObject{
 @public NSInteger amount;
    NSMutableArray *rows;
}
@end
@implementation RZTrendTotal
- (instancetype)init{
    self=[super init];if(self)rows=[NSMutableArray new];return self;
}
@end

@interface RZTrendSeries:RZTrendTotal{
 @public NSMutableDictionary *periods,*children;
}
@end
@implementation RZTrendSeries
- (instancetype)init{
    self=[super init];if(self)periods=[NSMutableDictionary new];return self;
}
@end

static RZTrendSeries *collectTrendRow(NSMutableDictionary *groups,NSString *key,NSDictionary *row,
                                     NSInteger amount,NSString *year,NSString *month){
    RZTrendSeries *series=groups[key];
    if(!series){series=[RZTrendSeries new];groups[key]=series;}
    series->amount+=amount;[series->rows addObject:row];
    for(NSString *period in @[year,month]){
        RZTrendTotal *part=series->periods[period];
        if(!part){part=[RZTrendTotal new];series->periods[period]=part;}
        part->amount+=amount;[part->rows addObject:row];
    }
    return series;
}
static NSArray *trendKeys(NSDictionary *groups){
    return [groups.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        RZTrendSeries *left=groups[a],*right=groups[b];
        if(left->rows.count==right->rows.count)return [a compare:b];
        return left->rows.count>right->rows.count?-1:1;
    }];
}
@interface RZTrendIndex:NSObject{
 @public NSDictionary *groups;
    NSArray *names,*years;
}
- (instancetype)initWithRows:(NSArray *)rows income:(BOOL)income;
- (RZTrendSeries *)series:(NSString *)parent sub:(NSString *)sub;
@end
@implementation RZTrendIndex
- (instancetype)initWithRows:(NSArray *)rows income:(BOOL)income{
    self=[super init];if(!self)return nil;
    NSMutableDictionary *parents=[NSMutableDictionary new],*recorded=[NSMutableDictionary new];
    for(NSDictionary *row in rows)@autoreleasepool{
        NSInteger amount=reportValue(row,income);
        if(!amount||!validLedgerStamp(row[@"date"]))continue;
        NSString *month=prefix(row[@"date"],7),*year=prefix(month,4);
        recorded[year]=@YES;
        RZTrendSeries *category=collectTrendRow(parents,reportCategory(row),row,amount,year,month);
        if(!category->children)category->children=[NSMutableDictionary new];
        collectTrendRow(category->children,text(row[@"sub"]),row,amount,year,month);
    }
    groups=parents;names=trendKeys(groups);
    years=[recorded.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        return [b compare:a];
    }];
    return self;
}
- (RZTrendSeries *)series:(NSString *)parent sub:(NSString *)sub{
    RZTrendSeries *series=parent?groups[parent]:nil;
    // nil selects the parent. The empty key means only rows with no child.
    return series&&sub?series->children[sub]:series;
}
@end

static NSArray *trendMonths(NSString *year){
    NSMutableArray *periods=[NSMutableArray new];
    for(int m=1;m<=12;m++)[periods addObject:F(@"%@-%02d",year,m)];
    return periods;
}
static NSString *trendTitle(NSString *parent,NSString *sub,BOOL income){
    if(!sub)return reportTitle(parent,income);
    return sub.length?categoryTitle(income?@"收入":@"支出",parent,sub):@"无二级分类";
}
// A search is free text. Only an exact subcategory name can narrow a
// category list's trend. The historical series always uses the stable key.
static NSString *trendMatchedChild(NSArray *keys,NSString *parent,BOOL income,NSString *query){
    if(!query.length)return nil;
    for(NSString *key in keys)if(key.length&&sameCategoryName(query,trendTitle(parent,key,income)))return key;
    for(NSString *key in keys)if(key.length&&sameCategoryName(query,key))return key;
    return nil;
}
