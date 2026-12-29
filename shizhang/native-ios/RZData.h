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
// Snapshot the two existing tie breakers separately. Frequency uses the
// first occurrence in ledger order. Suggestions use accountUse, skip removed
// accounts and keep the first occurrence when usage numbers are equal.
static void rememberAccount(NSMutableDictionary *options,NSString *key,NSDictionary *r){
    NSDictionary *prior=options[key];
    if(N(r[@"accountUse"])>(prior?N(prior[@"accountUse"]):-1))options[key]=r;
}
static NSDictionary *buildEntryHistory(NSArray *rows,NSArray *removed){
    NSMutableDictionary *dates=[NSMutableDictionary new],*children=[NSMutableDictionary new],*picks=[NSMutableDictionary new];
    for(NSDictionary *r in rows){
        NSString *kind=r[@"type"],*c=r[@"category"],*sub=r[@"sub"],*name=r[@"from"];
        if(!kind.length||!c)continue;
        NSMutableDictionary *main=bucket(dates,kind);
        if(c.length&&!main[c])main[c]=r[@"date"];
        if(sub.length){
            NSMutableDictionary *group=bucket(bucket(children,kind),c);
            if(!group[sub])group[sub]=r[@"date"];
        }
        if(!name.length||[removed containsObject:name])continue;
        NSMutableDictionary *options=bucket(bucket(picks,kind),c);
        rememberAccount(options,@"",r);
        if(sub.length)rememberAccount(options,sub,r);
    }
    return @{@"dates":dates,@"children":children,@"accounts":picks};
}
static __weak NSArray *historyRows;
static NSArray *historyRemoved;
static NSDictionary *cachedHistory;
static NSDictionary *entryHistory(void){
    NSArray *removed=Book[@"removedAccounts"];
    if(!cachedHistory||!ROWS||historyRows!=ROWS||removed!=historyRemoved){
        cachedHistory=buildEntryHistory(ROWS,unavailableAccountKeys());historyRows=ROWS;historyRemoved=removed;
    }
    return cachedHistory;
}
// Derive frequency from saved rows. Equal counts prefer the most recently
// used category. A cancelled draft never contributes a usage event.
static NSArray *rankRows;
static NSMutableDictionary *rankOrders;
static NSArray *frequentOptions(NSString *kind,NSString *parent,NSArray *names){
    if(N(Book[@"fixedOrder"])||names.count<2)return names;
    if(rankRows!=ROWS){rankRows=ROWS;rankOrders=[NSMutableDictionary new];}
    NSString *cacheKey=parent?F(@"%@/%@",kind,parent):kind;
    if(rankOrders[cacheKey])return rankOrders[cacheKey];
    NSDictionary *counts=parent?catalog()[@"nested"][kind][parent]:catalog()[@"byCategory"][kind];
    NSDictionary *history=entryHistory();
    NSDictionary *recent=parent?history[@"children"][kind][parent]:history[@"dates"][kind];
    NSArray *ranked=[names sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        long x=N(counts[a]),y=N(counts[b]);
        if(x!=y)return x>y?-1:1;
        NSInteger v=[text(recent[b]) compare:text(recent[a])];
        return v?:[a compare:b];
    }];
    rankOrders[cacheKey]=ranked;return ranked;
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
    NSDictionary *choices=type.length&&c?entryHistory()[@"accounts"][type][c]:nil;
    NSDictionary *choice=(sub.length?choices[sub]:nil)?:choices[@""];
    return choice[@"from"]?:accounts().firstObject?:@"";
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
static NSString *accountDisplayIn(NSString *name,NSDictionary *wallet){
    if(!name.length)return @"";
    if(wallet==Book[@"wallet"]&&purgedAccounts()[name])return F(@"%@（已删除）",purgedAccounts()[name]);
    if(!wallet)return name;
    NSString *alias=text(dictOrEmpty(dictOrEmpty(wallet)[name])[@"label"]);
    return alias.length?alias:name;
}
static NSString *accountDisplay(NSString *name){return accountDisplayIn(name,Book[@"wallet"]);}
#import "Reimbursement.h"
static NSString *rowAccountsIn(NSDictionary *r,NSDictionary *wallet,NSDictionary *marks){
    NSString *from=text(r[@"from"]).length?accountDisplayIn(r[@"from"],wallet):@"未指定账户";
    if(moveRow(r)&&text(r[@"to"]).length)return F(@"%@ → %@",from,accountDisplayIn(r[@"to"],wallet));
    if(pendingIn(r,marks))return F(@"待报销 · %@",from);
    return from;
}
static NSString *rowAccounts(NSDictionary *r){
    return rowAccountsIn(r,Book[@"wallet"],Book[@"pendingExpenses"]);
}
static NSString *recordNote(NSDictionary *r){
    NSString *value=text(r[@"note"]);
    if(!value.length)return @"";
    NSMutableArray *parts=[NSMutableArray new];
    for(NSString *part in [value componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]])
        if(part.length)[parts addObject:part];
    return [parts componentsJoinedByString:@" "];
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
// Keys are immutable. Reusing a display name must not reattach old rows,
// statement rules, card art or opening balances to the new account.
static BOOL accountTitleUsed(NSString *title,NSString *except){
    for(NSString *key in accounts())if(!EQ(key,except)&&EQ(accountDisplay(key),title))return YES;
    return NO;
}
static NSString *freshAccountKey(NSString *title){
    NSString *key=title;long n=1;
    while([allAccountKeys() containsObject:key]||purgedAccounts()[key]||
          Book[@"balances"][key]||Book[@"debtBases"][key]||accountTitleUsed(key,nil))
        key=F(@"%@（%ld）",title,++n);
    return key;
}
static NSString *restoredTitle(NSString *key){
    NSString *base=accountDisplay(key),*name=base;long n=0;
    while(accountTitleUsed(name,key)){
        ++n;name=n==1?F(@"%@（已恢复）",base):F(@"%@（已恢复%ld）",base,n);
    }
    return name;
}
static BOOL purgeRemovedAccount(NSString *key){
    if(![removedAccounts() containsObject:key]||savedAt(key)||savedIn(key)||goalHeld(key))return NO;
    NSMutableDictionary *patch=[NSMutableDictionary new],*deleted=[purgedAccounts() mutableCopy];
    // Keep a caption only for historical references or inferred built-in cards.
    BOOL referenced=rowsForAccount(key).count||[@[@"微信支付",@"支付宝",@"招商银行",@"现金"] containsObject:key];
    for(NSDictionary *row in arrayOrEmpty(Book[@"trash"]))
        if(EQ(row[@"from"],key)||EQ(row[@"to"],key)){referenced=YES;break;}
    for(NSString *field in @[@"savingJournal",@"adjustments"])
        for(NSDictionary *event in arrayOrEmpty(Book[field]))
            if(EQ(event[@"account"],key)){referenced=YES;break;}
    if(referenced){deleted[key]=accountDisplay(key);patch[@"purgedAccounts"]=deleted;}
    for(NSString *field in @[@"wallet",@"balances",@"debtBases"]){
        NSMutableDictionary *map=[dictOrEmpty(Book[field]) mutableCopy];
        [map removeObjectForKey:key];patch[field]=map;
    }
    for(NSString *field in @[@"removedAccounts",@"cardOrder",@"hiddenCards",@"worthExcluded"]){
        NSMutableArray *keys=[arrayOrEmpty(Book[field]) mutableCopy];
        [keys removeObject:key];patch[field]=keys;
    }
    if(EQ(Book[@"account"],key))patch[@"account"]=@"";
    NSMutableArray *plans=[NSMutableArray new];
    for(NSDictionary *plan in savingPlans())if(!EQ(plan[@"account"],key))[plans addObject:plan];
    patch[@"savingPlans"]=plans;
    return commit(patch);
}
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
#import "Reconcile.h"
static BOOL configureAccount(NSString *name,NSDictionary *info,NSString *amount){
    if(!name.length||!info||accountRemoved(name))return NO;
    NSMutableDictionary *wallet=[dictOrEmpty(Book[@"wallet"]) mutableCopy];
    NSMutableDictionary *config=[info mutableCopy];
    NSString *since=text(dictOrEmpty(wallet[name])[@"worthSince"]);
    BOOL credit=creditType(N(info[@"type"]));
    BOOL wasCredit=creditType(accountKind(name)),known=knownAccount(name);
    NSMutableDictionary *patch=[NSMutableDictionary new];
    if((savedAt(name)>0&&(credit||savingsType(N(info[@"type"]))))||
       (savedIn(name)>0&&!savingsType(N(info[@"type"]))))return NO;
    NSString *field=credit?@"debtBases":@"balances";
    NSMutableDictionary *bases=[dictOrEmpty(Book[field]) mutableCopy];
    if(!amount.length&&savingsType(N(info[@"type"]))&&![allAccountKeys() containsObject:name])amount=@"0";
    if(amount.length){
       long n=parseAmount(amount);
       if(n<0||n<savedAt(name)||n<savedIn(name))return NO;
       if((!known&&!rowsForAccount(name).count)||(known&&credit!=wasCredit))since=today();
       NSInteger target=credit?-n:n-savedIn(name);
       NSInteger base=(credit?-n:n-legacySavedAt(name))-netFor(name);
       bases[name]=@(base);
       // An edited balance changes today's closing value, never the entire
       // past series. Reuse the existing adjustment journal in this revision.
       if(known&&credit==wasCredit){
           NSInteger before=actualFunds(name);
           if(before!=target){
               RZBalanceCheck change={YES,credit,before,target,target-before,base};
               patch[@"adjustments"]=historyWithAdjustment(Book,name,stamp([NSDate date]),change);
           }
       }
    }else if(credit!=wasCredit)[bases removeObjectForKey:name];
    if(credit&&!wasCredit&&(wallet[name]||known)){
        // A reclassified debit card's purchases are not a credit statement.
        // The cutoff includes new charges today, not the old day's entries.
        NSMutableDictionary *rule=[dictOrEmpty(config[@"statement"]) mutableCopy];
        NSString *start=today();
        NSMutableArray *previous=[NSMutableArray new];
        for(NSArray *list in @[rowsForAccount(name),arrayOrEmpty(Book[@"trash"])])
            for(NSDictionary *row in list)
                if([row[@"date"] hasPrefix:start]&&(EQ(row[@"from"],name)||EQ(row[@"to"],name)))
                    [previous addObject:row[@"id"]];
        rule[@"automaticSince"]=start;
        if(previous.count)rule[@"priorDayRows"]=[previous copy];else [rule removeObjectForKey:@"priorDayRows"];
        config[@"statement"]=[rule copy];
    }
    if(since.length)config[@"worthSince"]=since;
    if(![allAccountKeys() containsObject:name]){
        NSMutableArray *order=[allAccountKeys() mutableCopy];[order insertObject:name atIndex:0];
        patch[@"cardOrder"]=order;
    }
    wallet[name]=[config copy];
    patch[@"wallet"]=wallet;patch[field]=bases;return commit(patch);
}
// Keep the display order stable. A goal id and a legacy account key may
// have the same value, and their display names need not be unique.
static NSArray *releaseSources(NSString *account,NSDictionary *prior,NSDictionary *after){
    NSMutableArray *options=[NSMutableArray new];
    if(accountRemoved(account)||!everydayAccount(account))return options;
    for(NSDictionary *goal in savingGoals()){
        NSInteger n=goalPair(goal[@"id"],account);
        if(n>0)[options addObject:@{@"goal":goal[@"id"],@"name":goal[@"name"],@"amount":@(n)}];
    }
    for(NSString *target in savingsOptions(YES)){
        NSInteger n=savedPair(account,target);
        if(n<=0)continue;
        // An edit can itself remove some of this pair's existing custody.
        NSInteger available=n;
        if(reserveChange(prior)&&EQ(account,reserveOrigin(prior))&&EQ(target,reserveDestination(prior)))
            available-=reserveChange(prior);
        if(reserveChange(after)&&EQ(account,reserveOrigin(after))&&EQ(target,reserveDestination(after)))
            available+=reserveChange(after);
        if(available<n)n=available;
        if(n>0)[options addObject:@{@"target":target,@"name":accountDisplay(target),@"amount":@(n)}];
    }
    return [options copy];
}
static NSArray *entryShortfalls(NSDictionary *prior,NSDictionary *after){
    NSMutableArray *names=[NSMutableArray new];
    NSMutableArray *issues=[NSMutableArray new];
    if(after)mergeNames(names,@[text(after[@"from"]),text(after[@"to"])]);
    if(prior)mergeNames(names,@[text(prior[@"from"]),text(prior[@"to"])]);
    for(NSString *a in names){
       if(creditType(accountKind(a)))continue;
       long diff=payableChange(prior,a)-payableChange(after,a);
       if(diff<=0)continue;
       if(!knownAccount(a)){[issues addObject:@{@"name":a,@"need":@(diff)}];continue;}
       NSInteger payable=payableFunds(a);
       if(payable>=diff)continue;
       NSInteger actual=actualFunds(a);
       if(actual<diff){
           [issues addObject:@{@"name":a,@"need":@(diff),@"actual":@(actual)}];
       }else{
           [issues addObject:@{@"name":a,@"need":@(diff),@"actual":@(actual),@"payable":@(payable),
                              @"held":@(savedAt(a)),@"deficit":@(diff-payable),@"sources":releaseSources(a,prior,after)}];
       }
    }
    return issues;
}
static NSDictionary *shortfall(NSDictionary *prior,NSDictionary *after){
    return entryShortfalls(prior,after).firstObject;
}
static NSString *shortfallMessage(NSDictionary *err,BOOL mask){
    if(!err[@"actual"])return F(@"请先填写%@",fundName(accountKind(err[@"name"])));
    if(!err[@"deficit"])return F(@"实际余额 %@，本次需扣 %@",moneyWithPrivacy(N(err[@"actual"]),mask),moneyWithPrivacy(N(err[@"need"]),mask));
    return F(@"实际余额 %@，已存留存 %@\n当前可支配 %@，本次还差 %@",
             moneyWithPrivacy(N(err[@"actual"]),mask),moneyWithPrivacy(N(err[@"held"]),mask),
             moneyWithPrivacy(N(err[@"payable"]),mask),moneyWithPrivacy(N(err[@"deficit"]),mask));
}
static NSString *releaseTitle(NSDictionary *err,BOOL mask){
    NSArray *sources=err[@"sources"];
    NSString *from=sources.count==1?F(@"「%@」",sources.firstObject[@"name"]):@"存钱";
    return F(@"从%@取回%@并记账",from,mask?@"差额":F(@" %@ ",moneyWithPrivacy(N(err[@"deficit"]),mask)));
}
// Selections are only proposals. Check the snapshot, all affected accounts,
// source identity, caps and order before staging photos or publishing anything.
static BOOL saveFundedEntry(NSDictionary *base,NSDictionary *row,NSArray *photos,NSDictionary *selections){
    if(base!=Book||!selections.count)return NO;
    NSDictionary *previous=catalog()[@"byId"][row[@"id"]];
    if(savingsConflict(previous,row))return NO;
    NSArray *issues=entryShortfalls(previous,row);
    if(issues.count!=selections.count)return NO;
    NSMutableArray *withdrawals=[NSMutableArray new],*events=[NSMutableArray new];
    NSMutableDictionary *changes=[NSMutableDictionary new];
    NSString *date=stamp([NSDate date]);
    for(NSDictionary *err in issues){
        NSString *account=err[@"name"];
        NSInteger rest=N(err[@"deficit"]);
        NSArray *selected=selections[account],*sources=err[@"sources"];
        if(rest<=0||!selected.count)return NO;
        if(selected.count==1){
            if(![sources containsObject:selected.firstObject])return NO;
        }else if(![selected isEqual:sources])return NO;
        for(NSDictionary *source in selected){
            NSInteger n=N(source[@"amount"]);if(n>rest)n=rest;
            if(n<=0||n>999999999999L)return NO;
            NSString *uid=source[@"goal"];
            if(uid){
                [events addObject:goalEvent(uid,account,-n,date,nil,nil)];
                addCount(changes,uid,-n);
            }else [withdrawals addObject:savingsTransfer(source[@"target"],account,n,YES,NO,date)];
            rest-=n;if(!rest)break;
        }
        if(rest)return NO;
    }
    NSDictionary *journal=events.count?goalJournalPatch(events,changes):nil;
    return saveEntryWithPhotos(row,photos,NO,withdrawals,journal);
}
#import "Trash.h"
#import "WalletPreferences.h"
#import "NetWorth.h"
