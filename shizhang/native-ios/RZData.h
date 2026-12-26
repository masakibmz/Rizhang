#pragma once
// Keep imported transaction dictionaries intact. All user preferences live in
// the same, versioned book as the entries to make a complete backup portable.
static NSDictionary *RZLibrary;
static void loadLibrary(void){
    NSURL *url=[[NSBundle mainBundle] URLForResource:@"RZLibrary" withExtension:@"json" subdirectory:nil];
    NSData *bytes=url?[NSData dataWithContentsOfURL:url]:nil;
    RZLibrary=bytes?[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0]:nil;
}
static NSDictionary *dictOrEmpty(id x){return [x isKindOfClass:[NSDictionary class]]?x:[NSDictionary new];}
static NSArray *arrayOrEmpty(id x){return [x isKindOfClass:[NSArray class]]?x:[NSArray array];}
static void mergeNames(NSMutableArray *arr,NSArray *names){
    for(id name in names)if(text(name).length&&![arr containsObject:name])[arr addObject:name];
}
static NSString *standardLabel(NSString *name){
    return (@{@"三餐":@"餐饮",@"饮料":@"饮品",@"电器数码":@"数码",@"付费会员":@"会员订阅",@"其它":@"其他",@"住房":@"居家",@"话费网费":@"通讯",@"微信支付":@"微信",@"招行":@"招商银行",@"建行":@"建设银行"})[name]?:name;
}
// Look up artwork by the stable catalog key, never by a renamed caption.
static NSString *tileResource(NSString *name){
    NSString *key=text(name),*canonical=standardLabel(key);
    return RZLibrary[@"logos"][key]?:RZLibrary[@"logos"][canonical]?:RZLibrary[@"tiles"][canonical];
}
static NSString *categoryOf(NSDictionary *r){
    NSString *key=rowLabel(r);
    if(tileResource(key)||moveRow(r)||EQ(r[@"type"],@"退款"))return key;
    return text(r[@"category"]);
}
static BOOL categoryRemoved(NSString *kind,NSString *parent,NSString *key);
// Derive frequency from saved rows. Equal counts prefer the most recently
// used category. A cancelled draft never contributes a usage event.
static NSArray *frequentOptions(NSString *kind,NSString *parent,NSArray *names){
    if(N(Book[@"fixedOrder"])||names.count<2)return names;
    static NSArray *source;
    static NSMutableDictionary *orders;
    if(source!=ROWS){source=ROWS;orders=[NSMutableDictionary new];}
    NSString *cacheKey=parent?F(@"%@/%@",kind,parent):kind;
    if(orders[cacheKey])return orders[cacheKey];
    NSDictionary *counts=parent?catalog()[@"nested"][kind][parent]:catalog()[@"byCategory"][kind];
    NSMutableDictionary *recent=[NSMutableDictionary new];
    for(NSDictionary *r in ROWS){
        if(!EQ(kind,r[@"type"])||(parent&&!EQ(parent,r[@"category"])))continue;
        NSString *k=r[parent?@"sub":@"category"];
        if(k.length&&!recent[k])recent[k]=r[@"date"];
        if(recent.count==names.count)break;
    }
    NSArray *ranked=[names sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        long x=N(counts[a]),y=N(counts[b]);
        if(x!=y)return x>y?-1:1;
        NSInteger v=[text(recent[b]) compare:text(recent[a])];
        return v?:[a compare:b];
    }];
    orders[cacheKey]=ranked;return ranked;
}
static NSArray *allGroupNames(NSString *kind){
    NSMutableArray *list=[NSMutableArray new];
    NSArray *active=categoriesFor(kind);
    if(!N(Book[@"fixedOrder"]))mergeNames(list,frequentOptions(kind,nil,active));
    for(NSString *name in RZLibrary[kind]){
       BOOL alias=NO;
       for(NSString *a in active)if(EQ(standardLabel(a),name)&&!categoryRemoved(kind,nil,a)){alias=YES;break;}
       if(!alias)mergeNames(list,@[name]);
    }
    mergeNames(list,active);
    mergeNames(list,arrayOrEmpty(dictOrEmpty(Book[@"extraCats"])[kind]));
    return list;
}
static NSArray *allChildNames(NSString *kind,NSString *category){
    NSArray *used=subcategoriesFor(kind,category);
    NSMutableArray *a=[NSMutableArray new];
    if(!N(Book[@"fixedOrder"]))mergeNames(a,frequentOptions(kind,category,used));
    if(EQ(category,@"游戏")){
        mergeNames(a,RZLibrary[@"seededGames"]);
        mergeNames(a,arrayOrEmpty(Book[@"myGames"]));
    }
    for(NSString *label in RZLibrary[@"subs"][standardLabel(category)]){
        if(!EQ(category,@"游戏")||![RZLibrary[@"gameLibrary"] containsObject:label])mergeNames(a,@[label]);
    }
    mergeNames(a,used);
    mergeNames(a,arrayOrEmpty(dictOrEmpty(Book[@"extraItems"])[F(@"%@/%@",kind,category)]));
    return a;
}
#import "CategoryPrefs.h"
static BOOL saveFeedbackEnabled(void){
    id muted=Book[@"muteSaveFeedback"];
    return ![muted isKindOfClass:[NSNumber class]]||![muted boolValue];
}
static NSString *saveFeedbackTitle(BOOL editing,NSString *type){
    if(!saveFeedbackEnabled())return nil;
    return editing?@"修改已保存":EQ(type,@"退款")?@"退款已记录":EQ(type,@"还款")?@"还款已记录":@"已记一笔";
}
static NSString *recentAccount(NSString *type,NSString *c,NSString *sub){
    NSString *exact=nil,*parent=nil;long x=-1,p=-1;
    for(NSDictionary *r in ROWS){
       if(!EQ(type,r[@"type"])||!EQ(c,r[@"category"])||!text(r[@"from"]).length||accountRemoved(r[@"from"]))continue;
       long order=N(r[@"accountUse"]);
       if(order>p){p=order;parent=r[@"from"];}
       if(sub.length&&EQ(sub,r[@"sub"])&&order>x){x=order;exact=r[@"from"];}
    }
    return exact?:parent?:accounts().firstObject?:@"";
}
static NSDictionary *accountInfo(NSString *name){
    NSDictionary *info=dictOrEmpty(dictOrEmpty(Book[@"wallet"])[name]);
    if(info.count)return info;
    // Imported names can include the parent wallet, e.g. 支付宝花呗 or 微信分付.
    int kind=1;
    if([name containsString:@"信用卡"])kind=2;
    else if([name containsString:@"花呗"]||[name containsString:@"白条"]||
            [name containsString:@"美团月付"]||[name containsString:@"微信分付"])kind=4;
    else if([name containsString:@"微信"]||[name containsString:@"支付"])kind=0;
    else if([name containsString:@"现金"])kind=3;
    return @{@"type":@(kind),@"issuer":standardLabel(name),@"paint":@(kind)};
}
static NSArray *typeNames(void){return arrayOrEmpty(RZLibrary[@"accountTypes"]);}
static NSString *accountDisplay(NSString *name){
    if(!name.length)return @"";
    NSString *alias=text(dictOrEmpty(dictOrEmpty(Book[@"wallet"])[name])[@"label"]);
    return alias.length?alias:name;
}
#import "Reimbursement.h"
static NSString *rowAccounts(NSDictionary *r){
    NSString *from=text(r[@"from"]).length?accountDisplay(r[@"from"]):@"未指定账户";
    if(moveRow(r)&&text(r[@"to"]).length)return F(@"%@ → %@",from,accountDisplay(r[@"to"]));
    if(pendingReimbursement(r))return F(@"待报销 · %@",from);
    return from;
}
static long accountKind(NSString *name){long k=N(accountInfo(name)[@"type"]);return k<0||k>=typeNames().count?1:k;}
static BOOL creditType(long n){return n==2||n==4;}
static BOOL savingsType(long n){return n==5;}
static NSString *fundName(long n){return creditType(n)?@"总待还":savingsType(n)?@"存款余额":@"当前余额";}
static long netFor(NSString *a){return N(accountIndex()[@"flows"][a]);}
// b24 stored available limits in balances. They cannot tell us how much
// was borrowed. Keep that field intact and use a separate signed baseline.
static id baseForAccount(NSString *a){
    if(!a.length)return nil;
    return creditType(accountKind(a))?dictOrEmpty(Book[@"debtBases"])[a]:Book[@"balances"][a];
}
static BOOL knownAccount(NSString *a){return [baseForAccount(a) isKindOfClass:[NSNumber class]];}
#import "GoalIndex.h"
static long currentFunds(NSString *a){return knownAccount(a)?N(baseForAccount(a))+netFor(a)-goalHeld(a):0;}
static NSString *fundText(NSString *a){
    if(!knownAccount(a))return creditType(accountKind(a))?@"待填写":@"未填写";
    long n=currentFunds(a);
    return creditType(accountKind(a))&&n>0&&!Hidden?F(@"溢缴 %@",money(n)):money(n);
}
#import "CardCurrency.h"
#import "CardFiles.h"
#import "AccountState.h"
#import "Savings.h"
#import "GoalData.h"
typedef struct { long cents,count,missing; } RZFundGroup;
typedef struct { RZFundGroup balance,credit,savings; } RZWalletTotals;
static RZWalletTotals walletTotals(NSArray *names){
    RZWalletTotals totals={0};
    for(NSString *name in names){
        long kind=accountKind(name);
        RZFundGroup *group=creditType(kind)?&totals.credit:savingsType(kind)?&totals.savings:&totals.balance;
        group->count++;
        if(knownAccount(name)){
            long n=currentFunds(name);
            if(group!=&totals.credit||n<0)group->cents+=n;
        }
        else group->missing++;
    }
    return totals;
}
static BOOL configureAccount(NSString *name,NSDictionary *info,NSString *amount){
    if(!name.length||accountRemoved(name))return NO;
    NSMutableDictionary *wallet=[dictOrEmpty(Book[@"wallet"]) mutableCopy];wallet[name]=info;
    BOOL credit=creditType(N(info[@"type"]));
    if((savedAt(name)>0&&(credit||savingsType(N(info[@"type"]))))||
       (savedIn(name)>0&&!savingsType(N(info[@"type"]))))return NO;
    NSString *field=credit?@"debtBases":@"balances";
    NSMutableDictionary *bases=[dictOrEmpty(Book[field]) mutableCopy];
    if(!amount.length&&savingsType(N(info[@"type"]))&&![allAccountKeys() containsObject:name])amount=@"0";
    if(amount.length){
       long n=parseAmount(amount);
       if(n<0||n<savedAt(name)||n<savedIn(name))return NO;
       bases[name]=@((credit?-n:n-legacySavedAt(name))-netFor(name));
    }else if(credit!=creditType(accountKind(name)))[bases removeObjectForKey:name];
    return commit(@{@"wallet":wallet,field:bases});
}
static NSDictionary *shortfall(NSDictionary *prior,NSDictionary *after){
    NSMutableArray *names=[NSMutableArray new];
    if(after)mergeNames(names,@[text(after[@"from"]),text(after[@"to"])]);
    if(prior)mergeNames(names,@[text(prior[@"from"]),text(prior[@"to"])]);
    for(NSString *a in names){
       if(creditType(accountKind(a)))continue;
       long diff=payableChange(prior,a)-payableChange(after,a);
       if(diff>0&&(!knownAccount(a)||payableFunds(a)<diff))return @{@"name":a,@"need":@(diff)};
    }
    return nil;
}
