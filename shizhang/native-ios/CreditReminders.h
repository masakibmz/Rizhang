#pragma once
// Coalesce identical due dates across cards. Identifiers and lock-screen
// content never include account keys, bank names or amounts.
static long scheduleEpoch;
static void scheduleCreditDates(long epoch){
    UNUserNotificationCenter *center=[UNUserNotificationCenter currentNotificationCenter];
    [center getPendingNotificationRequestsWithCompletionHandler:^(NSArray *pending){
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            if(epoch!=scheduleEpoch||Demo||ReadError)return;
            NSMutableArray *obsolete=[NSMutableArray new];
            for(UNNotificationRequest *r in pending)if([r.identifier hasPrefix:@"rizhang.due."])[obsolete addObject:r.identifier];
            NSString *now=stamp([NSDate date]),*day=prefix(now,10);
            NSMutableDictionary *events=[NSMutableDictionary new];
            for(NSString *key in dictOrEmpty(Book[@"wallet"])){
                for(NSString *due in creditReminderDates(key,day)){
                    for(int advance=3;advance>=0;advance-=3){
                        NSString *d=creditReminderDate(due,advance);
                        if(!d.length||[F(@"%@ 09:00:00",d) compare:now]<=0)continue;
                        NSString *identifier=F(@"rizhang.due.%@.%d",d,advance);
                        events[identifier]=@{@"date":d,@"advance":@(advance)};
                    }
                }
            }
            for(NSString *identifier in events){
                [obsolete removeObject:identifier];
                NSString *d=events[identifier][@"date"];
                NSDateComponents *date=[NSDateComponents new];
                date.year=N(prefix(d,4));date.month=N(piece(d,5,2));date.day=N(piece(d,8,2));date.hour=9;date.minute=0;
                UNMutableNotificationContent *content=[UNMutableNotificationContent new];
                content.title=@"还款提醒";content.body=N(events[identifier][@"advance"])?@"距离还款日还有 3 天，请在钱包核对本期应还。":@"今天是还款日，请核对是否已还清。";
                content.sound=[UNNotificationSound defaultSound];
                UNCalendarNotificationTrigger *trigger=[UNCalendarNotificationTrigger triggerWithDateMatchingComponents:date repeats:NO];
                UNNotificationRequest *request=[UNNotificationRequest requestWithIdentifier:identifier content:content trigger:trigger];
                [center addNotificationRequest:request withCompletionHandler:^(NSError *err){
                    if(err)NSLog(@"日账未能安排本期还款提醒，请检查通知权限。");
                }];
            }
            if(obsolete.count)[center removePendingNotificationRequestsWithIdentifiers:obsolete];
        }];
    }];
}
// Prepare only missing automatic cards. A sort or default-account edit can
// reuse the same row snapshot. The worker never consults Book or UI caches.
static void refreshCreditReminders(void){
    if(Demo||ReadError)return;
    static NSOperationQueue *queue;
    long epoch=++scheduleEpoch;
    [queue cancelAllOperations];
    NSString *date=today();
    NSMutableDictionary *missing=[NSMutableDictionary new];
    for(NSString *key in dictOrEmpty(Book[@"wallet"])){
        if(accountRemoved(key)||!creditType(accountKind(key)))continue;
        NSDictionary *rule=dictOrEmpty(accountInfo(key)[@"statement"]);
        if(automaticRule(rule)&&!cachedCredit(key,rule,date))missing[key]=[rule copy];
    }
    if(!missing.count){scheduleCreditDates(epoch);return;}
    NSArray *rows=ROWS;
    NSDictionary *rules=[missing copy],*indexed=accountRows==rows?cachedAccounts[@"groups"]:nil;
    if(!queue){queue=[NSOperationQueue new];queue.maxConcurrentOperationCount=1;}
    [queue addOperationWithBlock:^{
        @autoreleasepool{
            NSMutableDictionary *items=[NSMutableDictionary new],*results=[NSMutableDictionary new];
            if(!indexed)for(NSDictionary *row in rows){
                NSString *from=row[@"from"],*to=row[@"to"];
                if(rules[from])indexAccount(items,from,row);
                if(rules[to]&&!EQ(from,to))indexAccount(items,to,row);
            }
            for(NSString *key in rules)
                results[key]=buildCreditStatement(key,rules[key],date,nil,(indexed?:items)[key]);
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(epoch!=scheduleEpoch||Demo||ReadError)return;
                if(ROWS!=rows||!EQ(date,today())){refreshCreditReminders();return;}
                for(NSString *key in results){
                    NSDictionary *current=dictOrEmpty(accountInfo(key)[@"statement"]);
                    if([current isEqual:rules[key]]&&!cachedCredit(key,current,date))storeCredit(key,current,results[key]);
                }
                scheduleCreditDates(epoch);
            }];
        }
    }];
}
