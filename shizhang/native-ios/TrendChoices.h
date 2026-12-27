#pragma once
// Trend filters use the ledger's historical keys. nil is "all children",
// the empty string is an actual unassigned row, and a custom label may
// have either of those display names. Never use a label as a lookup key.
@interface RZTrendChoices:NSObject{
    NSString *kind,*parent,*selected;
    NSArray *keys,*matches;
    NSDictionary *preferences;
    BOOL includeAll;
}
- (instancetype)initWithKeys:(NSArray *)items kind:(NSString *)type parent:(NSString *)group selected:(NSString *)key;
- (void)filter:(NSString *)query;
- (NSUInteger)count;
- (BOOL)isSecondary;
- (BOOL)isSelected:(NSString *)key;
- (NSString *)keyAt:(NSUInteger)index;
- (NSString *)titleForKey:(NSString *)key;
@end
@implementation RZTrendChoices
- (instancetype)initWithKeys:(NSArray *)items kind:(NSString *)type parent:(NSString *)group selected:(NSString *)key{
    if((self=[super init])){
        keys=[items copy];kind=type;parent=group;selected=key;
        preferences=Book[@"categoryPrefs"];
        [self filter:@""];
    }
    return self;
}
- (NSString *)titleForKey:(NSString *)key{
    if(!key)return @"全部细项";
    if(!key.length)return @"无二级分类";
    return categoryTitleIn(preferences,kind,parent,key);
}
- (void)filter:(NSString *)query{
    NSString *q=cleanCategoryName(query).lowercaseString;
    includeAll=parent.length&&(!q.length||[[self titleForKey:nil] containsString:q]);
    if(!q.length){matches=keys;return;}
    NSMutableArray *found=[NSMutableArray new];
    for(NSString *key in keys){
        NSString *keywords=text(RZLibrary[@"keywords"][key]);
        if([key.lowercaseString containsString:q]||[[self titleForKey:key].lowercaseString containsString:q]||
           [keywords.lowercaseString containsString:q])[found addObject:key];
    }
    matches=found;
}
- (NSUInteger)count{return matches.count+(includeAll?1:0);}
- (BOOL)isSecondary{return parent!=nil;}
- (BOOL)isSelected:(NSString *)key{return key?EQ(selected,key):!selected;}
- (NSString *)keyAt:(NSUInteger)index{
    if(includeAll&&index==0)return nil;
    return matches[index-(includeAll?1:0)];
}
@end
