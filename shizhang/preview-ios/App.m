#import "AppleAPI.h"

static UIColor *accent(double opacity) {
    return [UIColor colorWithRed:.96 green:.37 blue:.16 alpha:opacity];
}

#import "Glass.h"

@interface LedgerController : UIViewController {
    WKWebView *web;
    LedgerGlass *glass;
    BOOL lightStatus;
    CGSize viewport;
    NSURL *homeURL;
}
@end
@implementation LedgerController
- (NSInteger)preferredStatusBarStyle { return lightStatus?1:3; }
- (void)loadLedger {
    [web loadFileURL:homeURL allowingReadAccessToURL:[homeURL URLByDeletingLastPathComponent]];
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor colorWithRed:.65 green:.3 blue:.2 alpha:1];
    lightStatus=YES;
    WKWebViewConfiguration *config=[WKWebViewConfiguration new];
    [config.userContentController addScriptMessageHandlerWithReply:self contentWorld:[WKContentWorld pageWorld] name:@"ledger"];
    web=[[WKWebView alloc] initWithFrame:self.view.bounds configuration:config];
    web.scrollView.contentInsetAdjustmentBehavior=2;
    web.scrollView.bounces=NO;
    web.navigationDelegate=self;
    [self.view addSubview:web];
    homeURL=[[NSBundle mainBundle] URLForResource:@"index" withExtension:@"html" subdirectory:@"www"];
    [self loadLedger];
}
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)view {
    [glass reset];
    [self loadLedger];
}
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    CGRect b=self.view.bounds;
    if(viewport.width!=b.size.width || viewport.height!=b.size.height) {
        web.frame=b;viewport=b.size;
        [web evaluateJavaScript:@"window.refreshGlass?.()" completionHandler:nil];
    }
}
- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message replyHandler:(void (^)(id, NSString *))reply {
    if(![message.frameInfo isMainFrame] || ![web.URL.path isEqualToString:homeURL.path] || ![web.URL isFileURL]) { reply(nil,@"页面无效"); return; }
    NSDictionary *p=message.body;
    NSString *op=p[@"op"];
    if([op isEqualToString:@"start"]){
        if(!glass && [NSClassFromString(@"UIGlassEffect") respondsToSelector:@selector(effectWithStyle:)]){
            glass=[LedgerGlass new];
            [glass installIn:self.view web:web];
        }
        reply(@((BOOL)(glass!=nil)),nil);return;
    }
    if([op isEqualToString:@"review"]){
        // Only developer launches can opt into the isolated demo. No user records are read.
        reply([NSProcessInfo processInfo].environment[@"SHIZHANG_REVIEW"]?:@"",nil);return;
    }
    if([op isEqualToString:@"prepareSheet"]){
        [glass prepareSheet:web];reply(@YES,nil);return;
    }
    if([op isEqualToString:@"view"]){
        BOOL next=[p[@"light"] boolValue];
        if(lightStatus!=next){lightStatus=next;[self setNeedsStatusBarAppearanceUpdate];}
        [glass layout:p web:web];
        reply(@YES,nil);return;
    }
    NSFileManager *fm=[NSFileManager defaultManager];
    NSString *name=p[@"path"], *data=p[@"data"];
    if([op isEqualToString:@"share"]){
        if(![name isEqualToString:name.lastPathComponent]||(![name hasSuffix:@".csv"]&&![name hasSuffix:@".json"])){reply(nil,@"文件名无效");return;}
        NSURL *url=[[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:name];
        if(![data writeToURL:url atomically:YES encoding:4 error:0]){reply(nil,@"写入失败");return;}
        UIActivityViewController *sheet=[[UIActivityViewController alloc] initWithActivityItems:@[url] applicationActivities:nil];
        sheet.completionWithItemsHandler=^(NSString *type,BOOL finished,NSArray *result,NSError *err){
            [fm removeItemAtURL:url error:0];
            reply(@(finished),err?@"分享失败":nil);
        };
        [self presentViewController:sheet animated:YES completion:nil];return;
    }
    if(![name isEqualToString:@"ledger-0.json"]&&![name isEqualToString:@"ledger-1.json"]){reply(nil,@"文件名无效");return;}
    NSURL *base=[[[fm URLsForDirectory:14 inDomains:1] firstObject] URLByAppendingPathComponent:@"Shizhang"];
    if(![fm createDirectoryAtURL:base withIntermediateDirectories:YES attributes:nil error:0]||
       ![base setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:0]){reply(nil,@"无法打开本机目录");return;}
    NSURL *url=[base URLByAppendingPathComponent:name];
    if([op isEqualToString:@"read"]){
        if(![fm fileExistsAtPath:url.path]){reply(@"",nil);return;}
        NSString *saved=[NSString stringWithContentsOfURL:url encoding:4 error:0];
        reply(saved,saved?nil:@"账本读取失败");return;
    }
    if([op isEqualToString:@"write"]&&[data writeToURL:url atomically:YES encoding:4 error:0]){reply(@YES,nil);return;}
    reply(nil,@"账本写入失败");
}
@end

@interface LedgerDelegate : UIResponder <UIApplicationDelegate> @end
@implementation LedgerDelegate @end
@interface LedgerSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(strong) UIWindow *window;
@end
@implementation LedgerSceneDelegate
- (void)scene:(id)scene willConnectToSession:(id)session options:(id)options {
    self.window=[[UIWindow alloc] initWithWindowScene:scene];
    self.window.rootViewController=[LedgerController new];
    [self.window makeKeyAndVisible];
}
@end
int main(int argc,char **argv) {
    @autoreleasepool { return UIApplicationMain(argc,argv,nil,@"LedgerDelegate"); }
}
