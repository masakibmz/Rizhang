#pragma once
// One immutable display snapshot per list. Only the serial search queue
// builds or reads terms. Workers never access Book, UIKit or the live caches.
@interface RZSearchIndex:NSObject{
    NSArray *rows,*terms;
    NSDictionary *categories,*wallet,*marks;
}
- (instancetype)initWithRows:(NSArray *)list book:(NSDictionary *)book;
- (BOOL)matches:(NSDictionary *)book;
- (NSArray *)results:(NSString *)query pendingTotal:(NSInteger *)total;
@end
@implementation RZSearchIndex
- (instancetype)initWithRows:(NSArray *)list book:(NSDictionary *)book{
    self=[super init];
    if(self){
        rows=list;categories=book[@"categoryPrefs"];wallet=book[@"wallet"];marks=book[@"pendingExpenses"];
    }
    return self;
}
- (BOOL)matches:(NSDictionary *)book{
    return categories==book[@"categoryPrefs"]&&wallet==book[@"wallet"]&&marks==book[@"pendingExpenses"];
}
- (NSArray *)results:(NSString *)query pendingTotal:(NSInteger *)total{
    *total=0;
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
            if(claims)*total+=CENTS(r);
        }
        i++;
    }
    return list;
}
@end
