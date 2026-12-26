#pragma once
// Schedule only the current manually confirmed bill. Lockscreen text never
// includes an amount or account. Reconcile on a successful write and launch.
static long scheduleEpoch;
static void refreshCreditReminders(void){
    if(Demo||ReadError)return;
    long epoch=++scheduleEpoch;
    UNUserNotificationCenter *center=[UNUserNotificationCenter currentNotificationCenter];
    [center getPendingNotificationRequestsWithCompletionHandler:^(NSArray *pending){
        [[NSOperationQueue mainQueue] addOperationWithBlock:^{
            if(epoch!=scheduleEpoch||Demo||ReadError)return;
            NSMutableArray *obsolete=[NSMutableArray new];
            for(UNNotificationRequest *r in pending)if([r.identifier hasPrefix:@"rizhang.due."])[obsolete addObject:r.identifier];
            NSString *now=stamp([NSDate date]);
            for(NSString *key in dictOrEmpty(Book[@"wallet"])){
                NSDictionary *bill=creditStatement(key);
                if(!creditReminderNeeded(key,bill))continue;
                for(int days=3;days>=0;days-=3){
                    NSString *d=creditReminderDate(bill[@"due"],days);
                    if(!d.length||[F(@"%@ 09:00:00",d) compare:now]<=0)continue;
                    NSString *identifier=F(@"rizhang.due.%@.%d",bill[@"id"],days);
                    [obsolete removeObject:identifier];
                    NSDateComponents *date=[NSDateComponents new];
                    date.year=N(prefix(d,4));date.month=N(piece(d,5,2));date.day=N(piece(d,8,2));date.hour=9;date.minute=0;
                    UNMutableNotificationContent *content=[UNMutableNotificationContent new];
                    content.title=@"还款提醒";content.body=days?@"距离还款日还有 3 天，请在钱包核对本期应还。":@"今天是还款日，请核对是否已还清。";
                    content.sound=[UNNotificationSound defaultSound];
                    UNCalendarNotificationTrigger *trigger=[UNCalendarNotificationTrigger triggerWithDateMatchingComponents:date repeats:NO];
                    UNNotificationRequest *request=[UNNotificationRequest requestWithIdentifier:identifier content:content trigger:trigger];
                    [center addNotificationRequest:request withCompletionHandler:^(NSError *err){
                        if(err)NSLog(@"日账未能安排本期还款提醒，请检查通知权限。");
                    }];
                }
            }
            if(obsolete.count)[center removePendingNotificationRequestsWithIdentifiers:obsolete];
        }];
    }];
}
