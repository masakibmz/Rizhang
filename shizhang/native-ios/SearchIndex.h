#pragma once
static NSArray *filteredListRows(NSArray *rows,BOOL (^include)(NSDictionary *)){
    NSMutableArray *matches=[NSMutableArray new];
    for(NSDictionary *row in rows)if(include(row))[matches addObject:row];
    return matches;
}
static BOOL matchesListPeriod(NSDictionary *row,NSString *period,NSString *kind){
    if(![row[@"date"] hasPrefix:period])return NO;
    if(!kind)return YES;
    return EQ(kind,@"待报销")?pendingReimbursement(row):EQ(row[@"type"],kind);
}
// Overview categories use the original type, including excluded records.
// Reports and trends use signed contributions and the selected year/month.
static NSArray *categoryListRows(NSArray *rows,NSString *parent,NSString *sub,BOOL income,NSString *period){
    NSMutableArray *result=[NSMutableArray new];
    for(NSDictionary *row in rows){
        if(period){
            if(period.length&&![row[@"date"] hasPrefix:period])continue;
            if(!reportValue(row,income)||!EQ(reportCategory(row),parent))continue;
        }else if(!EQ(row[@"type"],income?@"收入":@"支出")||!EQ(row[@"category"],parent))continue;
        if(!sub||EQ(row[@"sub"],sub))[result addObject:row];
    }
    return result;
}
// One immutable display snapshot per list. Only the serial search queue
// builds or reads terms. Workers never access Book, UIKit or the live caches.
typedef struct {Totals flow;NSInteger pending;BOOL hasExpense;} RZSearchSummary;
@interface RZSearchIndex:NSObject{
    NSArray *rows,*terms,*sourceRows;
    NSDictionary *categories,*wallet,*marks;
}
- (instancetype)initWithRows:(NSArray *)list book:(NSDictionary *)book;
- (BOOL)matches:(NSDictionary *)book;
- (NSArray *)results:(NSString *)query summary:(RZSearchSummary *)summary;
@end
@implementation RZSearchIndex
- (instancetype)initWithRows:(NSArray *)list book:(NSDictionary *)book{
    self=[super init];
    if(self){
        rows=list;sourceRows=book[@"rows"];categories=book[@"categoryPrefs"];wallet=book[@"wallet"];marks=book[@"pendingExpenses"];
    }
    return self;
}
- (BOOL)matches:(NSDictionary *)book{
    return sourceRows==book[@"rows"]&&categories==book[@"categoryPrefs"]&&wallet==book[@"wallet"]&&marks==book[@"pendingExpenses"];
}
- (NSArray *)results:(NSString *)query summary:(RZSearchSummary *)summary{
    *summary=(RZSearchSummary){0};
    if(!query.length)return rows;
    NSString *q=query.lowercaseString;
    BOOL claims=EQ(q,@"待报销");
    if(!terms&&!claims){
        NSMutableArray *index=[NSMutableArray new];
        for(NSDictionary *r in rows)@autoreleasepool{
            NSString *kind=rowCategoryKind(r);
            NSString *parent=categoryTitleIn(categories,kind,nil,r[@"category"]);
            NSString *child=categoryTitleIn(categories,kind,r[@"category"],r[@"sub"]);
            NSString *accounts=rowAccountsIn(r,wallet,marks);
            [index addObject:F(@"%@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@ %@",
                r[@"date"],r[@"type"],r[@"category"],r[@"sub"],r[@"note"],r[@"from"],r[@"to"],
                r[@"tags"],decimal(CENTS(r)),r[@"id"],r[@"ref"],text(r[@"extra"][@"记账者"]),
                text(r[@"extra"][@"账本"]),parent,child,accounts).lowercaseString];
        }
        terms=index;
    }
    NSMutableArray *list=[NSMutableArray new];
    NSUInteger i=0;
    for(NSDictionary *r in rows){
        if(claims?pendingIn(r,marks):[terms[i] containsString:q]){
            [list addObject:r];
            if(claims)summary->pending+=CENTS(r);
            else{
                NSInteger before=summary->flow.out;
                addRowToTotals(&summary->flow,r);
                if(before!=summary->flow.out)summary->hasExpense=YES;
            }
        }
        i++;
    }
    return list;
}
@end
