#pragma once
// Session-only values. The ledger row keeps the original id, source fields,
// note, tags and timestamps. No draft state is serialized.
static NSArray *entryKinds(void){return @[@"支出",@"收入",@"转账",@"还款"];}
static NSArray *entryAmountKeys(void){
    return @[@"1",@"2",@"3",@"删除",@"4",@"5",@"6",@"+",@"7",@"8",@"9",@"−",@".",@"0",@"00",@"完成"];
}
static NSString *appendAmountDigit(NSString *digits,NSString *key){
    if(EQ(key,@"."))return [digits containsString:@"."]?digits:digits.length?F(@"%@.",digits):@"0.";
    NSString *next=EQ(digits,@"0")?key:F(@"%@%@",digits,key);
    if(EQ(next,@"00"))next=@"0";
    return parseAmount(next)<0?digits:next;
}
// Both operands stay in the original currency's minor units. Only a
// completed, non-negative result may replace the expression in the draft.
@interface RZEntryAmount:NSObject{
 @public NSString *digits,*op;
    NSInteger accumulator;
 @private BOOL resolved;
}
- (NSInteger)result;
- (NSString *)actionTitle;
- (NSString *)pressKey:(NSString *)key;
@end
@implementation RZEntryAmount
- (instancetype)init{self=[super init];if(self)digits=@"";return self;}
- (NSInteger)result{
    NSInteger n=parseAmount(digits.length?digits:@"0");
    return n<0?-1:op?accumulator+(EQ(op,@"+")?n:-n):n;
}
- (NSString *)actionTitle{return op?@"=":@"完成";}
- (NSString *)pressKey:(NSString *)key{
    if(EQ(key,@"清空")){
        digits=@"";op=nil;accumulator=0;resolved=NO;
    }else if(EQ(key,@"删除")){
        resolved=NO;
        if(digits.length)digits=prefix(digits,digits.length-1);
        else if(op){digits=decimal(accumulator);op=nil;accumulator=0;}
    }else if(EQ(key,@"+")||EQ(key,@"−")||EQ(key,@"=")){
        BOOL equals=EQ(key,@"=");
        if(equals&&!op)return nil;
        NSInteger n=[self result];
        if(n<0)return @"金额不能为负数，请调整算式";
        if(n>999999999999LL)return @"计算结果超出金额上限";
        resolved=equals;
        if(equals){digits=decimal(n);op=nil;accumulator=0;}
        else{accumulator=n;op=key;digits=@"";}
    }else{
        digits=appendAmountDigit(resolved?@"":digits,key);resolved=NO;
    }
    return nil;
}
@end
// The amount is right-aligned. Match the prefix first so typing another
// identical digit highlights the new one. Ignore unchanged suffixes like .00.
static NSRange entryChangedDigits(NSString *old,NSString *next){
    NSRange none={0,0};
    if(!old.length||!next.length||[old containsString:@"•"]||[next containsString:@"•"])return none;
    NSUInteger a=0,b=old.length,c=next.length;
    while(a<b&&a<c&&[old characterAtIndex:a]==[next characterAtIndex:a])a++;
    while(b>a&&c>a&&[old characterAtIndex:b-1]==[next characterAtIndex:c-1]){b--;c--;}
    if(c==a)return none;
    for(NSUInteger i=a;i<c;i++){
        unichar ch=[next characterAtIndex:i];if(ch<'0'||ch>'9')return none;
    }
    return (NSRange){a,c-a};
}
// The date being browsed is not a transaction timestamp. Keep the single
// clock reading from newRow(), including when opening around midnight.
static NSMutableDictionary *freshEntry(NSString *category){
    NSMutableDictionary *entry=newRow();
    entry[@"category"]=category;
    entry[@"from"]=defaultEntryAccount()?:accounts().firstObject?:@"";
    return entry;
}
// Copy only editable values. A repeated entry is local, has its own id and
// timestamp, and has no receipt, refund, import or credit-statement links.
static NSMutableDictionary *repeatEntryDraft(NSDictionary *record){
    NSMutableDictionary *draft=newRow();
    // A new foreign-currency entry resolves today's quote on appearance.
    for(NSString *key in @[@"type",@"category",@"sub",@"amount",@"currency",@"originalAmount",
                           @"fee",@"coupon",@"originalFee",@"originalCoupon",@"from",@"to",@"savingsFlow",
                           @"note",@"tags",@"flag"])
        if(record[key])draft[key]=record[key];
    for(NSString *key in @[@"from",@"to"])if(accountRemoved(draft[key]))draft[key]=@"";
    return draft;
}
// In the editor all editable monetary fields use the same original unit.
static NSInteger entryOriginalAmount(NSMutableDictionary *draft){
    if(!draft[@"originalAmount"])return CENTS(draft);
    draft[@"fee"]=draft[@"originalFee"]?:@0;
    draft[@"coupon"]=draft[@"originalCoupon"]?:@0;
    return N(draft[@"originalAmount"]);
}
// Availability depends only on editing, repayment and refund linkage.
// A previous recognition and the currency never reserve these controls.
static BOOL entryCanCapture(BOOL editing,NSDictionary *repaySuggestion,NSDictionary *item){
    return !editing&&!repaySuggestion&&!text(item[@"ref"]).length;
}
static NSArray *captureEntryKinds(void){return @[@"支出",@"收入",@"退款"];}
static BOOL replaceCapturedDraft(NSMutableDictionary *current,RZEntryAmount *amount,NSDictionary *draft){
    if(!current||!amount||!draft||![captureEntryKinds() containsObject:text(draft[@"type"])]||
       text(draft[@"ref"]).length||!fxCode(draft[@"currency"]?:@"CNY"))return NO;
    NSMutableDictionary *next=[draft mutableCopy];
    NSInteger original=entryOriginalAmount(next);
    if(original<=0||original>999999999999LL)return NO;
    // Tags and flags are manually assigned. Do not carry over calculator
    // operands, stale exchange rates or a transfer's second account.
    for(NSString *field in @[@"tags",@"flag"])if(text(current[field]).length)next[field]=current[field];
    [current removeAllObjects];[current addEntriesFromDictionary:next];
    [amount pressKey:@"清空"];amount->digits=decimal(original);
    return YES;
}
static NSString *entryAccount(NSString *kind,NSString *category,NSString *child){
    return defaultEntryAccount()?:recentAccount(kind,category,child);
}
// Prioritise likely accounts without excluding loans or unclassified imports.
static NSArray *repaymentAccounts(BOOL incoming,NSString *other){
    NSMutableArray *preferred=[NSMutableArray new],*rest=[NSMutableArray new];
    for(NSString *a in accounts()){
        if(EQ(a,other))continue;
        [(creditType(accountKind(a))==incoming?preferred:rest) addObject:a];
    }
    [preferred addObjectsFromArray:rest];return preferred;
}
static NSString *soleCreditAccount(void){
    NSString *only=nil;
    for(NSString *a in accounts())if(creditType(accountKind(a))){
        if(only)return @"";
        only=a;
    }
    return only?:@"";
}
static void prepareRepayment(NSMutableDictionary *item,NSString *recipient,NSString *payer){
    NSString *to=recipient.length?recipient:soleCreditAccount();
    NSString *from=payer.length?payer:defaultEntryAccount()?:@"";
    if(accountRemoved(from))from=@"";
    if(accountRemoved(to))to=@"";
    if(EQ(from,to)||(!payer.length&&creditType(accountKind(from))))from=@"";
    item[@"type"]=@"还款";item[@"from"]=from;item[@"to"]=to;
    item[@"category"]=@"";item[@"sub"]=@"";
}
#import "CreditDue.h"
// Only a confirmed or computed statement may suggest a repayment amount.
// Session state never enters the transaction or the exported ledger.
static NSDictionary *suggestRepayment(NSMutableDictionary *item,NSString *key,NSDictionary *bill){
    NSString *payer=defaultEntryAccount();
    if(payer.length&&(creditType(accountKind(payer))||EQ(payer,key)))payer=nil;
    if(!payer.length)for(NSDictionary *payment in cardPayments(key)){
        NSString *from=text(payment[@"from"]);
        if(from.length&&!EQ(from,key)&&[accounts() containsObject:from]&&!creditType(accountKind(from))){
            payer=from;break;
        }
    }
    prepareRepayment(item,key,payer);
    if(Hidden||!key.length||!EQ(key,item[@"to"])||!bill[@"amount"]||!text(bill[@"id"]).length)return nil;
    NSInteger rest=outstandingCredit(key,bill);
    if(rest<=0||rest>999999999999LL)return nil;
    item[@"amount"]=@(rest);
    return @{@"to":key,@"id":bill[@"id"],@"due":text(bill[@"due"]),@"remaining":@(rest),@"date":prefix(item[@"date"],10)};
}
static NSInteger suggestedDebit(NSDictionary *ticket,NSInteger fee,NSInteger coupon){
    NSInteger rest=N(ticket[@"remaining"]);
    if(!ticket||rest<=0||rest>999999999999LL||fee<0||fee>999999999999LL||coupon<0||coupon>999999999999LL)return 0;
    NSInteger debit=rest+fee-coupon;
    return debit>0&&debit<=999999999999LL?debit:0;
}
static BOOL currentRepaymentSuggestion(NSDictionary *ticket,NSDictionary *item){
    if(!ticket)return YES;
    NSString *key=text(ticket[@"to"]);
    if(!EQ(item[@"type"],@"还款")||!EQ(key,item[@"to"])||accountRemoved(key)||
       CENTS(item)!=suggestedDebit(ticket,N(item[@"fee"]),N(item[@"coupon"]))||
       !EQ(ticket[@"date"],today())||!EQ(ticket[@"date"],prefix(item[@"date"],10)))return NO;
    NSDictionary *bill=creditStatement(key);
    return EQ(ticket[@"id"],bill[@"id"])&&EQ(ticket[@"due"],text(bill[@"due"]))&&
           N(ticket[@"remaining"])==outstandingCredit(key,bill);
}
static NSString *entryTimestamp(NSString *prior,NSString *picked,BOOL timeOnly){
    // Preserve the imported seconds when the user only changes the day.
    if(!timeOnly)return F(@"%@ %@",prefix(picked,10),piece(prior,11,8));
    if(EQ(piece(prior,11,5),piece(picked,11,5)))return prior;
    return F(@"%@ %@:00",prefix(prior,10),piece(picked,11,5));
}
static void entryChooseAccount(NSMutableDictionary *item,NSString *key,NSString *name){
    NSString *other=EQ(key,@"from")?@"to":@"from";
    if(moveRow(item)&&EQ(item[other],name))item[other]=item[key];
    item[key]=name;
}
// The arrow points to the recipient. Keep the accounts in their original
// screen positions while reversing their roles in the draft.
static NSString *entryTransferKey(NSInteger row,BOOL upward){
    return row==(upward?0:1)?@"to":@"from";
}
static BOOL entryReverseTransfer(NSMutableDictionary *item,BOOL *upward){
    if(!EQ(item[@"type"],@"转账"))return NO;
    NSString *from=text(item[@"from"]),*to=text(item[@"to"]);
    if(!from.length||!to.length||EQ(from,to))return NO;
    item[@"from"]=to;item[@"to"]=from;*upward=!*upward;
    return YES;
}
static BOOL entrySwitch(NSMutableDictionary *item,NSMutableDictionary *drafts,
                        NSString *target,NSString *fallback,BOOL *picked){
    NSString *old=item[@"type"];
    NSArray *kinds=entryKinds();
    if(EQ(old,target)||![kinds containsObject:old]||![kinds containsObject:target])return NO;
    NSArray *keys=@[@"type",@"category",@"sub",@"from",@"to",@"coupon",@"fee"];
    NSMutableDictionary *snapshot=[NSMutableDictionary new];
    for(NSString *k in keys)snapshot[k]=item[k];
    snapshot[@"picked"]=@(*picked);
    drafts[old]=snapshot;
    NSDictionary *prior=drafts[target];
    if(prior){
        for(NSString *k in keys)item[k]=prior[k];
        *picked=[prior[@"picked"] boolValue];
    }else{
        NSString *from=text(item[@"from"]),*to=@"";
        // Keep explicitly chosen endpoints and imported metadata when
        // converting an existing movement. Never guess a second credit card.
        if(moveRow(item)&&from.length&&text(item[@"to"]).length&&
           (EQ(target,@"转账")||(EQ(target,@"还款")&&*picked))){
            item[@"type"]=target;
            return YES;
        }
        if(EQ(target,@"还款")){
            BOOL transfer=EQ(old,@"转账");
            BOOL credit=creditType(accountKind(from));
            NSString *recipient=*picked&&credit?from:@"";
            NSString *payer=(transfer||*picked)&&!credit?from:@"";
            prepareRepayment(item,recipient,payer);
            if(!transfer){item[@"fee"]=@0;item[@"coupon"]=@0;}
            *picked=NO;
            return YES;
        }
        if(EQ(target,@"转账")){
            NSArray *names=accounts();
            if(!from.length||accountRemoved(from))from=names.firstObject?:@"";
            for(NSString *name in names)if(!EQ(name,from)){to=name;break;}
        }
        [item addEntriesFromDictionary:@{@"type":target,@"category":fallback?:@"",@"sub":@"",
            @"from":from,@"to":to,@"coupon":@0,@"fee":@0}];
        *picked=NO;
    }
    return YES;
}
static NSArray *entryQuickNames(NSArray *names,NSString *selected,NSUInteger capacity){
    if(!capacity)return [NSArray array];
    if(names.count<=capacity&&(!selected.length||[names containsObject:selected]))return names;
    NSMutableArray *quick=[NSMutableArray new];
    for(NSString *name in names){
        if(quick.count>=capacity)break;
        [quick addObject:name];
    }
    if(selected.length&&![quick containsObject:selected]){
        if(quick.count==capacity)quick[capacity-1]=selected;
        else [quick addObject:selected];
    }
    return quick;
}
