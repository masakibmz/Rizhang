#pragma once
// Category names in existing records are stable keys. Keep display preferences
// separate so a rename never changes a balance, a refund link or an import match.
static NSString *categoryScope(NSString *kind,NSString *parent){
    return parent.length?F(@"%@/%@",kind,parent):kind;
}
static NSDictionary *categoryPrefs(NSString *kind,NSString *parent){
    NSDictionary *all=dictOrEmpty(Book[@"categoryPrefs"]);
    if(!all.count||!kind.length)return nil;
    return dictOrEmpty(all[categoryScope(kind,parent)]);
}
static BOOL defaultCategoryKey(NSString *kind,NSString *parent,NSString *key){
    if(!parent.length){
        if([RZLibrary[kind] containsObject:key])return YES;
        // Older imports may be the only visible spelling of a stock group.
        return [RZLibrary[kind] containsObject:standardLabel(key)]&&
               ![arrayOrEmpty(dictOrEmpty(Book[@"extraCats"])[kind]) containsObject:key];
    }
    if(EQ(parent,@"游戏")&&[RZLibrary[@"gameLibrary"] containsObject:key])
        return [RZLibrary[@"seededGames"] containsObject:key];
    return [RZLibrary[@"subs"][standardLabel(parent)] containsObject:key];
}
static NSString *categoryTitleIn(NSDictionary *prefs,NSString *kind,NSString *parent,NSString *key){
    if(!key.length||!kind.length||!prefs)return text(key);
    NSDictionary *group=dictOrEmpty(dictOrEmpty(prefs)[categoryScope(kind,parent)]);
    NSString *name=text(dictOrEmpty(group[key])[@"name"]);
    return name.length?name:key;
}
static NSString *categoryTitle(NSString *kind,NSString *parent,NSString *key){
    return categoryTitleIn(Book[@"categoryPrefs"],kind,parent,key);
}
static BOOL categoryRemoved(NSString *kind,NSString *parent,NSString *key){
    if(!key.length||!Book[@"categoryPrefs"])return NO;
    return N(dictOrEmpty(categoryPrefs(kind,parent)[key])[@"removed"])&&!defaultCategoryKey(kind,parent,key);
}
static NSArray *categoryKeys(NSString *kind,NSString *parent,BOOL includeHidden){
    NSArray *pool=parent.length?allChildNames(kind,parent):allGroupNames(kind);
    if(includeHidden||!categoryPrefs(kind,parent).count)return pool;
    NSMutableArray *visible=[NSMutableArray new];
    for(NSString *key in pool)if(!categoryRemoved(kind,parent,key))[visible addObject:key];
    return visible;
}
static NSArray *groupNames(BOOL income){return categoryKeys(income?@"收入":@"支出",nil,NO);}
static NSArray *itemsInCategory(NSString *kind,NSString *category){return categoryKeys(kind,category,NO);}
static NSString *rowCategoryKind(NSDictionary *r){
    return EQ(r[@"type"],@"退款")||EQ(r[@"type"],@"报销")?@"支出":r[@"type"];
}
static NSString *rowCategoryTitle(NSDictionary *r,BOOL child){
    return categoryTitle(rowCategoryKind(r),child?r[@"category"]:nil,r[child?@"sub":@"category"]);
}
static NSString *displayRowLabel(NSDictionary *r){
    if(moveRow(r)||EQ(r[@"type"],@"退款")||!text(r[@"category"]).length)return rowLabel(r);
    return rowCategoryTitle(r,text(r[@"sub"]).length>0);
}
typedef enum {RZCatAdd,RZCatRename,RZCatDelete,RZCatRestore} RZCategoryAction;
static NSString *cleanCategoryName(NSString *input){
    return [text(input) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
}
static BOOL sameCategoryName(NSString *a,NSString *b){
    return EQ(cleanCategoryName(a).lowercaseString,cleanCategoryName(b).lowercaseString);
}
// Returns the original key on success. Deletion removes an option from the
// picker, including suggestions rebuilt from history. Adding it back restores it.
static NSString *changeCategory(NSString *kind,NSString *parent,NSString *key,NSString *input,RZCategoryAction op,NSString **why){
    *why=@"分类已变化，请重新打开列表。";
    if(!kind.length)return nil;
    NSArray *pool=categoryKeys(kind,parent,YES);
    if(op!=RZCatAdd&&(!key.length||![pool containsObject:key]))return nil;
    if(op==RZCatDelete&&defaultCategoryKey(kind,parent,key)){
        *why=@"内置分类不能删除。";return nil;
    }
    NSString *value=cleanCategoryName(input);
    if(op==RZCatRename||op==RZCatAdd){
        if(!value.length||[value hasPrefix:@"＋"]||[value containsString:@"\n"]||[value containsString:@"\r"]){
            *why=@"请输入有效的分类名称。";return nil;
        }
        for(NSString *other in pool){
            if(op==RZCatRename&&EQ(other,key))continue;
            if(!sameCategoryName(value,other)&&!sameCategoryName(value,categoryTitle(kind,parent,other)))continue;
            if(op==RZCatAdd&&categoryRemoved(kind,parent,other)){
                key=other;op=RZCatRestore;break;
            }
            *why=@"这个名称已被使用，请换个名称。";return nil;
        }
    }
    *why=ReadError?:@"请检查本机存储空间。";
    NSString *scope=categoryScope(kind,parent);
    if(op==RZCatAdd){
        NSString *field=parent.length?@"extraItems":@"extraCats";
        NSMutableDictionary *set=[dictOrEmpty(Book[field]) mutableCopy];
        NSMutableArray *options=[arrayOrEmpty(set[scope]) mutableCopy];
        [options addObject:value];set[scope]=options;
        return commit(@{field:set})?value:nil;
    }
    NSMutableDictionary *all=[dictOrEmpty(Book[@"categoryPrefs"]) mutableCopy];
    NSMutableDictionary *group=[dictOrEmpty(all[scope]) mutableCopy];
    NSMutableDictionary *pref=[dictOrEmpty(group[key]) mutableCopy];
    if(op==RZCatDelete)pref[@"removed"]=@YES;
    else if(op==RZCatRestore)[pref removeObjectForKey:@"removed"];
    if(op==RZCatRename||(op==RZCatRestore&&value.length)){
        if(EQ(value,key))[pref removeObjectForKey:@"name"];else pref[@"name"]=value;
    }
    if(pref.count)group[key]=pref;else [group removeObjectForKey:key];
    if(group.count)all[scope]=group;else [all removeObjectForKey:scope];
    if([all isEqual:Book[@"categoryPrefs"]])return key;
    NSMutableDictionary *patch=[NSMutableDictionary new];patch[@"categoryPrefs"]=all;
    // Keep the key of a managed, history-only option even if the last
    // bill referencing it is later deleted or moved to another category.
    if(!defaultCategoryKey(kind,parent,key)){
        NSString *field=parent.length?@"extraItems":@"extraCats";
        NSMutableDictionary *set=[dictOrEmpty(Book[field]) mutableCopy];
        NSMutableArray *options=[arrayOrEmpty(set[scope]) mutableCopy];
        if(![options containsObject:key]){[options addObject:key];set[scope]=options;patch[field]=set;}
    }
    return commit(patch)?key:nil;
}
