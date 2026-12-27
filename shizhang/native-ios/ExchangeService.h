#pragma once
// Only the three-letter ISO pair leaves the device. Consume the quote
// on the main queue, never after the active book or editor changed.
static void fetchFXRate(NSString *code,void (^done)(NSDictionary *quote)){
    if(!fxCode(code)||EQ(code,@"CNY")||Demo){done(nil);return;}
    NSURL *url=[NSURL URLWithString:F(@"https://api.frankfurter.dev/v2/rate/%@/CNY",code)];
    NSURLRequest *request=[NSURLRequest requestWithURL:url cachePolicy:1 timeoutInterval:10];
    long epoch=BookEpoch;
    NSURLSessionDataTask *task=[[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData *data,NSURLResponse *response,NSError *error){
        @autoreleasepool{
            BOOL success=!error&&[response isKindOfClass:[NSHTTPURLResponse class]]&&((NSHTTPURLResponse *)response).statusCode==200;
            NSDictionary *quote=success?fxResponse(data,code,stamp([NSDate date])):nil;
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(epoch==BookEpoch)done(quote);
            }];
        }
    }];
    [task resume];
}
static BOOL cacheFXRate(NSString *code,NSDictionary *quote){
    if(!validFXRate(quote)||!fxCode(code)||EQ(code,@"CNY"))return NO;
    NSMutableDictionary *cache=[dictOrEmpty(Book[@"fxRates"]) mutableCopy];
    cache[code]=quote;
    return commit(@{@"fxRates":[cache copy]});
}
