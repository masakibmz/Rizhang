#pragma once
#if defined(GNUSTEP)
#import <Foundation/Foundation.h>
#else
#import "Platform.h"
#endif
#define F(...) [NSString stringWithFormat:__VA_ARGS__]
#define EQ(a,b) [(a) isEqualToString:(b)]
#define N(k) [(k) integerValue]
#define ROWS ((NSArray *)Book[@"rows"])
#define CENTS(r) N((r)[@"amount"])
typedef struct { NSInteger in,out; } Totals;
static NSDictionary *Book;
static NSString *Day,*Review,*ReadError;
static NSURL *LedgerDirectory;
static BOOL Demo=NO,Hidden=NO;
static long Generation=0;
static void (*creditScheduleChanged)(void);
static void (*ledgerPublished)(BOOL replaced);
static NSString *prefix(NSString *s,NSUInteger n){return s.length>=n?[s substringToIndex:n]:s;}
static NSString *text(id s){return [s isKindOfClass:[NSString class]]?s:@"";}
static NSString *piece(NSString *s,NSUInteger i,NSUInteger len){
    return s.length>=i+len?[s substringWithRange:(NSRange){i,len}]:@"";
}
static NSDateFormatter *dateFormat(NSString *pattern){
    // Import runs on a background queue. Each thread has its own formatters.
    NSMutableDictionary *thread=[[NSThread currentThread] threadDictionary];
    NSMutableDictionary *formats=thread[@"shizhang.dateFormats"];
    if(!formats){formats=[NSMutableDictionary new];thread[@"shizhang.dateFormats"]=formats;}
    NSDateFormatter *f=formats[pattern];
    if(!f){
        f=[NSDateFormatter new];f.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];f.dateFormat=pattern;formats[pattern]=f;
    }
    return f;
}
static NSString *dateOf(NSDate *date){return [dateFormat(@"yyyy-MM-dd") stringFromDate:date];}
static NSString *today(void){return dateOf([NSDate date]);}
static NSString *stamp(NSDate *date){return [dateFormat(@"yyyy-MM-dd HH:mm:ss") stringFromDate:date];}
static NSDate *toDate(NSString *s){return [dateFormat(s.length>10?@"yyyy-MM-dd HH:mm:ss":@"yyyy-MM-dd") dateFromString:s];}
static NSString *shift(NSString *day,long n,BOOL months){
    NSDate *d=toDate(months?F(@"%@-01",prefix(day,7)):day);
    if(!d)return today();
    NSDate *next=[[NSCalendar currentCalendar] dateByAddingUnit:months?8:16 value:n toDate:d options:0];
    return dateOf(next?:d);
}
static NSString *dayName(NSString *s){
    if(EQ(s,today()))return @"今天";if(EQ(s,shift(today(),-1,NO)))return @"昨天";
    if(EQ(s,shift(today(),1,NO)))return @"明天";
    return F(@"%ld月%ld日",(long)N(piece(s,5,2)),(long)N(piece(s,8,2)));
}
static NSString *weekday(NSString *d) {
    NSInteger num=N([dateFormat(@"e") stringFromDate:toDate(d)]);
    return (@[@"周日",@"周一",@"周二",@"周三",@"周四",@"周五",@"周六"])[num>0&&num<=7?num-1:0];
}
static NSString *decimal(NSInteger n){
    long long a=n<0?-n:n;
    return F(@"%@%lld.%02lld",n<0?@"-":@"",a/100,a%100);
}
static NSString *calendarFigure(long amount,BOOL income){
    if(Hidden)return @"•••";
    long n=amount<0?-amount:amount;
    NSString *value=n>=1000000?F(@"%.1f万",n/1000000.):n%100?decimal(n):F(@"%ld",n/100);
    return F(@"%@%@",income?@"+":amount<0?@"退":@"−",value);
}
static NSString *moneyWithPrivacy(NSInteger n,BOOL mask){
    if(mask)return @"¥ ••••";
    long long a=n<0?-n:n;
    NSString *s=F(@"%lld",a/100);
    for(long i=(long)s.length-3;i>0;i-=3)s=F(@"%@,%@",[s substringToIndex:i],[s substringFromIndex:i]);
    return F(@"%@¥%@.%02lld",n<0?@"−":@"",s,a%100);
}
static NSString *money(NSInteger n){return moneyWithPrivacy(n,Hidden);}
static NSInteger parseAmount(NSString *s){
    if(!s.length)return -1;
    NSInteger n=0;int digits=0,places=-1;
    for(NSUInteger i=0;i<s.length;i++){
        unichar c=[s characterAtIndex:i];
        if(c=='.'&&places<0){places=0;continue;}
        if(c<'0'||c>'9'||places>=2||n>999999999999L)return -1;
        n=n*10+c-'0';digits++;if(places>=0)places++;
    }
    if(places<1)n*=100;else if(places==1)n*=10;
    return digits&&n<=999999999999L?n:-1;
}
static BOOL moveRow(NSDictionary *r){return EQ(r[@"type"],@"转账")||EQ(r[@"type"],@"还款");}
static BOOL plusRow(NSDictionary *r){return EQ(r[@"type"],@"收入")||EQ(r[@"type"],@"退款");}
static NSString *rowLabel(NSDictionary *r){
    if(moveRow(r)||EQ(r[@"type"],@"退款"))return r[@"type"];
    return text(r[@"sub"]).length?r[@"sub"]:text(r[@"category"]).length?r[@"category"]:r[@"type"];
}
static NSInteger spending(NSDictionary *r,BOOL forBudget){
    if([r[@"flag"] containsString:forBudget?@"预算":@"收支"]||EQ(r[@"type"],@"收入"))return 0;
    if(moveRow(r))return N(r[@"fee"]);
    return EQ(r[@"type"],@"退款")?-CENTS(r):CENTS(r);
}
// Search runs on an immutable row snapshot. Keep this calculation independent
// of Book and the UI so it can share the report's exact cent-based rules.
static void addRowToTotals(Totals *t,NSDictionary *r){
    t->out+=spending(r,NO);
    if(EQ(r[@"type"],@"收入")&&![r[@"flag"] containsString:@"收支"])t->in+=CENTS(r);
}
static Totals sum(NSArray *rows,NSString *match){
    Totals t={0,0};
    for(NSDictionary *r in rows){
        if(match.length&&![r[@"date"] hasPrefix:match])continue;
        addRowToTotals(&t,r);
    }
    return t;
}
static NSInteger balanceChange(NSDictionary *r,NSString *account){
    NSInteger v=EQ(r[@"from"],account)?(plusRow(r)?CENTS(r):-CENTS(r)):0;
    return v+(moveRow(r)&&EQ(r[@"to"],account)?CENTS(r)+N(r[@"coupon"])-N(r[@"fee"]):0);
}
static NSArray *sortedRows(NSArray *rows){
    // Stable sort keeps both distinct IDs and their original order when seconds coincide.
    return [rows sortedArrayWithOptions:16 usingComparator:^NSComparisonResult(NSDictionary *a,NSDictionary *b){return [b[@"date"] compare:a[@"date"]];}];
}
// Published rows are immutable. Check the ordering once per snapshot,
// including after an undo, restore or import. Older unsorted books keep
// their original order and take the linear path.
static __weak NSArray *orderedRows;
static BOOL datesOrdered;
static BOOL descendingDates(NSArray *rows){
    if(orderedRows==rows)return datesOrdered;
    NSString *last=nil;
    datesOrdered=YES;
    for(NSDictionary *r in rows){
        NSString *date=r[@"date"];
        if(last&&[last compare:date]<0){datesOrdered=NO;break;}
        last=date;
    }
    orderedRows=rows;return datesOrdered;
}
static NSUInteger periodBound(NSArray *rows,NSString *match,NSUInteger low,BOOL after){
    NSUInteger high=rows.count;
    while(low<high){
        NSUInteger mid=low+(high-low)/2;
        NSString *date=rows[mid][@"date"];
        if([date hasPrefix:match]?after:[date compare:match]>0)low=mid+1;
        else high=mid;
    }
    return low;
}
static NSArray *rowsFor(NSString *match){
    NSArray *rows=ROWS;
    if((match.length==10||match.length==7||match.length==4)&&descendingDates(rows)){
        NSUInteger start=periodBound(rows,match,0,NO);
        if(start==rows.count||![rows[start][@"date"] hasPrefix:match])return [NSArray array];
        NSUInteger end=periodBound(rows,match,start+1,YES);
        return [rows subarrayWithRange:(NSRange){start,end-start}];
    }
    NSMutableArray *selected=[NSMutableArray new];
    for(NSDictionary *r in rows)if([r[@"date"] hasPrefix:match])[selected addObject:r];
    return selected;
}
typedef struct {BOOL available;NSInteger out,in;} RZPeriodChange;
static NSString *previousPeriod(NSString *period){
    NSInteger year=N(prefix(period,4)),month=N(piece(period,5,2));
    if(period.length==4)return year>1?F(@"%04ld",(long)year-1):nil;
    if(period.length!=7||month<1||month>12)return nil;
    if(month==1){year--;month=13;}
    return year>0?F(@"%04ld-%02ld",(long)year,(long)month-1):nil;
}
// Compare like calendar periods. An empty book before the first import
// is not a previous period with zero income or zero expenses.
static RZPeriodChange periodChange(NSString *period,Totals current,BOOL hasRecords){
    if(Hidden||!hasRecords)return (RZPeriodChange){0};
    NSString *prior=previousPeriod(period);
    NSArray *rows=prior?rowsFor(prior):nil;
    if(!rows.count)return (RZPeriodChange){0};
    Totals before=sum(rows,nil);
    return (RZPeriodChange){YES,current.out-before.out,current.in-before.in};
}
static NSString *differenceText(NSInteger change){
    if(Hidden)return @"";
    if(!change)return @"持平";
    NSString *value=money(change<0?-change:change);
    return change%100?value:prefix(value,value.length-3);
}
// Before b51 the eye button only changed RAM. A stored hidden flag could
// therefore disagree with what the user saw. Adopt visible/silent defaults
// once per legacy book, leaving the original slots untouched until a save.
// An absent mask means visible. Only an explicit muteEffects=false opts in.
static BOOL amountsHidden(NSDictionary *snapshot){
    return [snapshot[@"maskAmounts"] isEqual:@YES];
}
static void applyDisplaySoundDefaults(NSMutableDictionary *snapshot){
    if([snapshot[@"displaySoundVersion"] isEqual:@1])return;
    [snapshot removeObjectForKey:@"maskAmounts"];
    [snapshot removeObjectForKey:@"muteEffects"];
    snapshot[@"displaySoundVersion"]=@1;
}
static NSDictionary *blankBook(void){
    return @{@"format":@"shizhang-v1",@"displaySoundVersion":@1,@"baseCurrency":@"CNY",@"fxRates":[NSDictionary new],@"revision":@0,@"budget":@0,@"rows":[NSArray array],@"history":[NSArray array],@"theme":@"auto",@"account":@"",@"balances":[NSDictionary new]};
}
static NSMutableDictionary *newRow(void){
    return [@{@"id":[[NSUUID UUID] UUIDString],@"origin":@"local",@"type":@"支出",@"date":stamp([NSDate date]),@"amount":@0,@"category":@"餐饮",@"sub":@"",@"from":@"",@"to":@"",@"note":@"",@"flag":@"",@"fee":@0,@"coupon":@0,@"tags":@"",@"image":@"",@"ref":@""} mutableCopy];
}
#import "ReconcileValidation.h"
#import "WalletValidation.h"
#import "ExchangeRate.h"
#import "CloudVersion.h"
static BOOL validLedgerID(NSString *uid);
static BOOL validBookFields(id b){
    if(![b isKindOfClass:[NSDictionary class]]||!EQ(text(b[@"format"]),@"shizhang-v1")||![b[@"rows"] isKindOfClass:[NSArray class]]
       ||![b[@"revision"] isKindOfClass:[NSNumber class]]||![b[@"budget"] isKindOfClass:[NSNumber class]]||![b[@"history"] isKindOfClass:[NSArray class]]
       ||![b[@"balances"] isKindOfClass:[NSDictionary class]]||![b[@"account"] isKindOfClass:[NSString class]]||![@[@"auto",@"light",@"dark"] containsObject:b[@"theme"]])return NO;
    if(!validFXBook(b)||(b[@"cloudBookId"]&&!validLedgerID(b[@"cloudBookId"]))||!validAdjustments(b[@"adjustments"])||!validWalletFields(b))return NO;
    if(b[@"trash"]&&![b[@"trash"] isKindOfClass:[NSArray class]])return NO;
    // These fields are absent on older builds. Validate optional state
    // before treating an imported backup as a source of automatic plans.
    if(b[@"debtBases"]&&![b[@"debtBases"] isKindOfClass:[NSDictionary class]])return NO;
    for(NSString *key in b[@"debtBases"])if(!text(key).length||![b[@"debtBases"][key] isKindOfClass:[NSNumber class]])return NO;
    if(b[@"pendingExpenses"]&&![b[@"pendingExpenses"] isKindOfClass:[NSDictionary class]])return NO;
    for(NSString *key in b[@"pendingExpenses"])if(!text(key).length||![b[@"pendingExpenses"][key] isKindOfClass:[NSNumber class]])return NO;
    for(NSString *field in @[@"removedAccounts",@"debtSeedVersions",@"claimSeedKeys"]){
        if(b[field]&&![b[field] isKindOfClass:[NSArray class]])return NO;
        for(id value in b[field])if(!text(value).length)return NO;
    }
    for(NSString *field in @[@"savingGoals",@"savingPlans",@"savingJournal"]){
        if(!b[field])continue;
        if(![b[field] isKindOfClass:[NSArray class]])return NO;
        NSMutableDictionary *seen=[NSMutableDictionary new];
        for(NSDictionary *obj in b[field]){
            if(![obj isKindOfClass:[NSDictionary class]]||!text(obj[@"id"]).length||seen[obj[@"id"]])return NO;
            seen[obj[@"id"]]=@YES;
            if(EQ(field,@"savingGoals")){
                if(!text(obj[@"name"]).length||![obj[@"target"] isKindOfClass:[NSNumber class]]||N(obj[@"target"])<0)return NO;
                continue;
            }
            if(!text(obj[@"goal"]).length||!text(obj[@"account"]).length)return NO;
            if(EQ(field,@"savingJournal")){
                if(![obj[@"delta"] isKindOfClass:[NSNumber class]]||text(obj[@"date"]).length!=19)return NO;
                continue;
            }
            for(NSString *k in @[@"amount",@"cycle",@"enabled"])if(![obj[k] isKindOfClass:[NSNumber class]])return NO;
            if(N(obj[@"cycle"])<0||N(obj[@"cycle"])>3||N(obj[@"amount"])<=0||N(obj[@"amount"])>999999999999L)return NO;
            if(text(obj[@"first"]).length!=19||(N(obj[@"enabled"])&&text(obj[@"next"]).length!=19))return NO;
        }
    }
    NSMutableDictionary *ids=[NSMutableDictionary new];
    // One ID namespace across the two partitions. Old books have no trash.
    for(NSString *field in @[@"rows",@"trash"]){
        BOOL inTrash=EQ(field,@"trash");
        for(NSDictionary *r in b[field]){
            if(![r isKindOfClass:[NSDictionary class]])return NO;
            if(inTrash){
                if(!validLedgerStamp(r[@"deletedAt"]))return NO;
                NSDictionary *place=r[@"trashPosition"];
                if(place&&(![place isKindOfClass:[NSDictionary class]]||
                   ![place[@"index"] isKindOfClass:[NSNumber class]]||N(place[@"index"])<0||
                   ![place[@"previous"] isKindOfClass:[NSString class]]||
                   ![place[@"next"] isKindOfClass:[NSString class]]))return NO;
            }else if(r[@"deletedAt"])return NO;
            for(NSString *key in @[@"id",@"origin",@"type",@"date",@"category",@"sub",@"from",@"to",@"note",@"flag",@"tags",@"image",@"ref"])
                if(![r[key] isKindOfClass:[NSString class]])return NO;
            for(NSString *key in @[@"amount",@"fee",@"coupon"])
                if(![r[key] isKindOfClass:[NSNumber class]]||N(r[key])<0||N(r[key])>999999999999L)return NO;
            if(!validFXRow(r))return NO;
            if(r[@"extra"]&&![r[@"extra"] isKindOfClass:[NSDictionary class]])return NO;
            if(r[@"source"]&&![r[@"source"] isKindOfClass:[NSDictionary class]])return NO;
            if(r[@"receiptPhotos"]){
                if(![r[@"receiptPhotos"] isKindOfClass:[NSArray class]])return NO;
                for(id key in r[@"receiptPhotos"])if(text(key).length!=36)return NO;
            }
            if(!text(r[@"id"]).length||ids[r[@"id"]]||text(r[@"date"]).length!=19||
               ![@[@"支出",@"收入",@"转账",@"还款",@"退款",@"报销"] containsObject:r[@"type"]])return NO;
            ids[r[@"id"]]=@1;
        }
    }
    for(NSDictionary *h in b[@"history"]){
        if(![h isKindOfClass:[NSDictionary class]]||![h[@"name"] isKindOfClass:[NSString class]]||
           ![h[@"date"] isKindOfClass:[NSString class]]||![h[@"count"] isKindOfClass:[NSNumber class]])return NO;
    }
    return YES;
}
static BOOL validBook(id b){return validBookFields(b)&&validSyncIndex(b);}
#import "LedgerBooks.h"
static NSDictionary *demoBook(void){
    NSMutableDictionary *b=[blankBook() mutableCopy];
    NSMutableArray *items=[NSMutableArray new];
    NSArray *samples=@[
      @[@0,@"12:38",@"餐饮",@"午餐",@3250,@"微信支付",@"照烧鸡腿饭"],
      @[@0,@"09:10",@"咖啡",@"",@1690,@"支付宝",@"冰拿铁"],
      @[@0,@"08:27",@"交通",@"地铁",@450,@"支付宝",@""],
      @[@1,@"21:22",@"购物",@"日用",@12600,@"招商银行",@""],
      @[@1,@"18:05",@"餐饮",@"晚餐",@5860,@"微信支付",@""],
      @[@2,@"13:30",@"居家",@"房租",@125000,@"招商银行",@""],
      @[@3,@"16:40",@"娱乐",@"电影",@7200,@"支付宝",@""],
      @[@4,@"10:18",@"工资",@"",@920000,@"招商银行",@"本月工资"],
      @[@5,@"12:20",@"购物",@"衣服",@28200,@"支付宝",@""],
      @[@6,@"17:12",@"交通",@"高铁",@19200,@"微信支付",@""],
      @[@7,@"09:15",@"餐饮",@"早餐",@1480,@"现金",@""]
    ];
    for(NSArray *v in samples){
        NSMutableDictionary *r=newRow();
        [r addEntriesFromDictionary:@{@"date":F(@"%@ %@:00",shift(Day,-N(v[0]),NO),v[1]),@"category":v[2],@"sub":v[3],@"amount":v[4],@"from":v[5],@"note":v[6]}];
        if(EQ(v[2],@"工资"))r[@"type"]=@"收入";
        [items addObject:r];
    }
    for(int i=9;i<26;i+=2){
        NSMutableDictionary *r=newRow();
        r[@"category"]=(@[@"学习",@"咖啡",@"餐饮",@"交通",@"运动",@"娱乐",@"购物"])[i%7];r[@"date"]=F(@"%@ 10:10:00",shift(Day,-i,NO));r[@"from"]=@"支付宝";r[@"amount"]=@(i*531);
        [items addObject:r];
    }
    for(int i=1;i<6;i++)for(int j=0;j<2;j++){
        NSMutableDictionary *r=newRow();r[@"from"]=@"招商银行";r[@"date"]=F(@"%@ 09:32:00",shift(Day,-i,YES));
        r[@"type"]=j?@"收入":@"支出";r[@"category"]=j?@"工资":@"居家";
        r[@"amount"]=j?(@[@800000,@720000,@930000,@685000,@783000])[i-1]:(@[@412000,@351900,@498200,@243600,@306700])[i-1];
        [items addObject:r];
    }
    b[@"rows"]=sortedRows(items);b[@"budget"]=@480000;b[@"theme"]=[Review hasPrefix:@"dark"]?@"dark":@"light";
    return b;
}
static void loadLedger(void){
    Day=today();Hidden=NO;BookIndex=nil;ActiveBookID=nil;ReadError=nil;LedgerDirectory=nil;
    Review=[NSProcessInfo processInfo].environment[@"SHIZHANG_REVIEW"]?:@"";
    Demo=[Review hasPrefix:@"light-"]||[Review hasPrefix:@"dark-"];
    if(Demo){Book=demoBook();return;}
    Book=blankBook();
    NSFileManager *fm=[NSFileManager defaultManager];
    LedgerDirectory=[[[fm URLsForDirectory:14 inDomains:1] firstObject] URLByAppendingPathComponent:@"Shizhang"];
    if(!LedgerDirectory||![fm createDirectoryAtURL:LedgerDirectory withIntermediateDirectories:YES attributes:nil error:0]||
       ![LedgerDirectory setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:0]){
        ReadError=@"无法打开本机账本，已暂停写入。请勿卸载应用。";return;
    }
    if(!openBookDirectory())ReadError=@"账本或索引无法读取。已停止写入以保护原文件，请检查可用空间，勿卸载应用。";
}
// Preparation only reads the captured snapshot. Publishing remains serialized on the main queue.
static NSDictionary *preparedLedger(NSDictionary *base,NSDictionary *patch,BOOL replace){
    if(![patch isKindOfClass:[NSDictionary class]])return nil;
    NSMutableDictionary *next=replace?[patch mutableCopy]:[base mutableCopy];
    if(!replace)[next addEntriesFromDictionary:patch];
    long rev;
    if(__builtin_add_overflow(N(base[@"revision"]),1,&rev)||rev<1)return nil;
    next[@"revision"]=@(rev);
    if(replace)applyDisplaySoundDefaults(next);
    if(!next[@"baseCurrency"])next[@"baseCurrency"]=@"CNY";
    if(!next[@"fxRates"])next[@"fxRates"]=[NSDictionary new];
    // Validate payloads before indexing them. Check row/clock consistency
    // only after local changes have received their new per-ID versions.
    if(!validBookFields(next))return nil;
    if(!replace&&!patch[@"syncVersions"]&&(patch[@"rows"]||patch[@"trash"]))
        trackCloudChanges(base,next,rev);
    if(!validSyncIndex(next))return nil;
    if(replace&&[next[@"syncVersions"] count]){
        // A restored book starts another local revision sequence. Preserve
        // the cross-device edit clocks, but rebase private export cursors.
        NSMutableDictionary *versions=[NSMutableDictionary new];
        for(NSString *uid in next[@"syncVersions"]){
            NSMutableDictionary *v=[next[@"syncVersions"][uid] mutableCopy];
            v[@"changedIn"]=@(rev);versions[uid]=[v copy];
        }
        next[@"syncVersions"]=[versions copy];
    }
    return [next copy];
}
static void publishPreparedLedger(NSDictionary *next,NSDictionary *patch,BOOL replace){
    Book=next;Generation++;
    // Update the UI only after durable publication, before widget export.
    if(replace||patch[@"maskAmounts"])Hidden=amountsHidden(Book);
    if(!Demo&&ledgerPublished)ledgerPublished(replace);
    if(!Demo&&creditScheduleChanged&&(patch[@"wallet"]||patch[@"rows"]||patch[@"removedAccounts"]))creditScheduleChanged();
}
static BOOL publishLedger(NSDictionary *patch,BOOL replace){
    if(ReadError)return NO;
    NSDictionary *next=preparedLedger(Book,patch,replace);
    if(!next)return NO;
    long rev=N(next[@"revision"]);
    if(!Demo){
        NSData *data=[NSJSONSerialization dataWithJSONObject:next options:0 error:0];
        if(!data||![data writeToURL:slot(rev) atomically:YES])return NO;
        NSData *readBack=[NSData dataWithContentsOfURL:slot(rev)];
        if(![data isEqualToData:readBack]){
            [[NSFileManager defaultManager] removeItemAtURL:slot(rev) error:0];return NO;
        }
        if(replace||patch[@"history"]||patch[@"syncVersions"]){
            // Imports are infrequent. Re-open the committed snapshot and check all
            // cells before publishing it to the UI; leave the previous slot intact.
            NSDictionary *disk=[NSJSONSerialization JSONObjectWithData:readBack options:0 error:0];
            if(!validBook(disk)||![disk isEqual:next]){
                [[NSFileManager defaultManager] removeItemAtURL:slot(rev) error:0];
                return NO;
            }
        }
    }
    publishPreparedLedger(next,patch,replace);
    return YES;
}
static BOOL commit(NSDictionary *patch){return publishLedger(patch,NO);}
static BOOL setAmountsHidden(BOOL hidden){
    if(Hidden==hidden&&amountsHidden(Book)==hidden)return YES;
    return commit(@{@"maskAmounts":@(hidden)});
}
// A restore replaces the whole snapshot. Never carry optional fields from
// the initial device setup into an older backup that did not contain them.
static BOOL replaceLedger(NSDictionary *snapshot){return publishLedger(snapshot,YES);}
static NSDictionary *trashPatch(NSDictionary *base,NSDictionary *item){
    if(!text(item[@"id"]).length)return nil;
    NSMutableArray *rows=[NSMutableArray new],*trash=[base[@"trash"] mutableCopy]?:[NSMutableArray new];
    NSDictionary *deleted=nil;NSUInteger at=0;
    for(NSDictionary *r in base[@"rows"]){
        if(EQ(r[@"ref"],item[@"id"]))return nil;
        if(!EQ(r[@"id"],item[@"id"]))[rows addObject:r];
        else {deleted=r;at=rows.count;}
    }
    if(![deleted isEqual:item])return nil;
    for(NSDictionary *r in trash)if(EQ(r[@"ref"],item[@"id"]))return nil;
    NSMutableDictionary *copy=[deleted mutableCopy];copy[@"deletedAt"]=stamp([NSDate date]);
    // Preserve the order of imports sharing the same second.
    NSString *previous=at?rows[at-1][@"id"]:@"",*next=at<rows.count?rows[at][@"id"]:@"";
    copy[@"trashPosition"]=@{@"index":@(at),@"previous":previous,@"next":next};
    [trash insertObject:[copy copy] atIndex:0];
    return @{@"rows":[rows copy],@"trash":[trash copy]};
}
// The user's row and any earmark withdrawals must share one revision.
static BOOL saveEntryRows(NSDictionary *item,NSArray *withdrawals,NSDictionary *goalPatch){
    if(!text(item[@"id"]).length)return NO;
    NSMutableArray *rows=[NSMutableArray new];[rows addObject:[item copy]];
    if(withdrawals.count)[rows addObjectsFromArray:withdrawals];
    for(NSDictionary *r in ROWS)if(!EQ(r[@"id"],item[@"id"]))[rows addObject:r];
    NSMutableDictionary *patch=[@{@"rows":sortedRows(rows)} mutableCopy];
    if(goalPatch)[patch addEntriesFromDictionary:goalPatch];
    // The first credit into an unconfigured account starts from zero,
    // without turning its pre-existing imported movement into spendable funds.
    NSString *recipient=moveRow(item)?text(item[@"to"]):plusRow(item)?text(item[@"from"]):@"";
    if(recipient.length&&!Book[@"balances"][recipient]){
       long flow=0;
       for(NSDictionary *r in ROWS)flow+=balanceChange(r,recipient);
       NSMutableDictionary *bases=[Book[@"balances"] mutableCopy];
       bases[recipient]=@(-flow);patch[@"balances"]=bases;
    }
    BOOL saved=commit(patch);
    if(saved)Day=prefix(item[@"date"],10);
    return saved;
}
static BOOL saveRow(NSDictionary *item,BOOL remove){
    return remove?commit(trashPatch(Book,item)):saveEntryRows(item,nil,nil);
}

#import "Catalog.h"
