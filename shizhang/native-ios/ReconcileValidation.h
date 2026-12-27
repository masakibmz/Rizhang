#pragma once
// Wall-clock stamps are local to the device that made the correction.
// Validate civil fields without reinterpreting them in a new time zone.
static BOOL validLedgerStamp(NSString *date){
    if(text(date).length!=19)return NO;
    for(int i=0;i<19;i++){
        unichar c=[date characterAtIndex:i];
        int separator=i==4||i==7?'-':i==10?' ':i==13||i==16?':':0;
        if(separator?c!=separator:c<'0'||c>'9')return NO;
    }
    NSInteger year=N(prefix(date,4)),month=N(piece(date,5,2)),day=N(piece(date,8,2));
    if(!year||month<1||month>12||day<1)return NO;
    const int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    BOOL leap=year%4==0&&(year%100!=0||year%400==0);
    return day<=days[month]+(month==2&&leap)&&N(piece(date,11,2))<24&&N(piece(date,14,2))<60&&N(piece(date,17,2))<60;
}
static BOOL validAdjustments(id history){
    if(!history)return YES;
    if(![history isKindOfClass:[NSArray class]])return NO;
    NSMutableDictionary *seen=[NSMutableDictionary new];
    for(NSDictionary *entry in history){
        if(![entry isKindOfClass:[NSDictionary class]])return NO;
        NSString *uid=text(entry[@"id"]);
        if(uid.length!=36||!EQ([[[NSUUID alloc]initWithUUIDString:uid] UUIDString],uid)||seen[uid]||
           !text(entry[@"account"]).length||!validLedgerStamp(entry[@"date"]))return NO;
        seen[uid]=@YES;
        for(NSString *field in @[@"before",@"after",@"delta",@"known",@"credit"]){
            id value=entry[field];
            if(![value isKindOfClass:[NSNumber class]]||[value doubleValue]!=(double)N(value))return NO;
        }
        NSInteger before=N(entry[@"before"]),after=N(entry[@"after"]),delta=N(entry[@"delta"]);
        NSInteger known=N(entry[@"known"]),credit=N(entry[@"credit"]),change;
        if(known<0||known>1||credit<0||credit>1||(!known&&before)||(known&&!delta)||
           after>999999999999LL||after<(credit?-999999999999LL:0)||
           before==(-9223372036854775807LL-1)||delta==(-9223372036854775807LL-1)||
           __builtin_sub_overflow(after,before,&change)||change!=delta)return NO;
    }
    return YES;
}
