// Minimal forward declarations used by the Windows preview build.
// The runtime classes and functions come from Apple's public system frameworks on iPhone.
typedef signed long NSInteger;
typedef unsigned long NSUInteger;
typedef double CGFloat;
typedef _Bool BOOL;
#define nil ((id)0)
#define YES ((_Bool)1)
#define NO ((_Bool)0)
typedef struct CGPoint { double x,y; } CGPoint;
typedef struct CGSize { double width,height; } CGSize;
typedef struct CGRect { CGPoint origin; CGSize size; } CGRect;
typedef struct UIEdgeInsets { double top,left,bottom,right; } UIEdgeInsets;
static inline CGRect box(double x,double y,double w,double h){ return (CGRect){{x,y},{w,h}}; }
typedef struct objc_class *Class;
@class NSString,NSURL,NSDictionary,NSArray,NSNumber,NSError,UIColor,UIViewController,UIWindow,UIImage,UIFont,UIView,CALayer,WKWebView,WKScriptMessage,WKUserContentController;
extern Class NSClassFromString(NSString *name);
extern NSString *const NSURLIsExcludedFromBackupKey;
extern int UIApplicationMain(int,char **,NSString *,NSString *);
extern NSString *NSTemporaryDirectory(void);
// Mirror the public NSObject instance layout. Clang can fold ivar offsets for direct subclasses.
@interface NSObject { Class isa; }
+ (instancetype)new;
+ (instancetype)alloc;
+ (Class)class;
+ (BOOL)respondsToSelector:(SEL)sel;
- (instancetype)init;
- (BOOL)isKindOfClass:(Class)cls;
- (BOOL)respondsToSelector:(SEL)sel;
@end
// UIKit checks protocol conformance before it creates a scene.
// Keep the inheritance chain in this standalone build identical to UIKit.
@protocol UIApplicationDelegate
@end
@protocol UISceneDelegate
@optional
- (void)scene:(id)scene willConnectToSession:(id)session options:(id)options;
@end
@protocol UIWindowSceneDelegate <UISceneDelegate>
@optional
@property(strong) UIWindow *window;
@end
@interface UIResponder : NSObject @end
@interface NSProcessInfo : NSObject
+ (instancetype)processInfo;
- (NSDictionary *)environment;
@end
@interface NSString : NSObject
@property(readonly) NSUInteger length;
+ (instancetype)stringWithFormat:(NSString *)format,...;
+ (instancetype)stringWithContentsOfURL:(NSURL *)url encoding:(NSUInteger)enc error:(NSError **)error;
- (BOOL)isEqualToString:(NSString *)other;
- (BOOL)hasSuffix:(NSString *)suffix;
- (NSString *)lastPathComponent;
- (BOOL)writeToURL:(NSURL *)url atomically:(BOOL)atomic encoding:(NSUInteger)enc error:(NSError **)error;
@end
@interface NSArray : NSObject
@property(readonly) NSUInteger count;
+ (instancetype)arrayWithObjects:(const id[])objs count:(NSUInteger)n;
- (id)objectAtIndexedSubscript:(NSUInteger)i;
- (id)firstObject;
@end
@interface NSDictionary : NSObject
- (id)objectForKeyedSubscript:(id)key;
@end
@interface NSNumber : NSObject
+ (NSNumber *)numberWithBool:(BOOL)v;
- (NSInteger)integerValue;
- (BOOL)boolValue;
- (double)doubleValue;
@end
@interface NSURL : NSObject
+ (instancetype)fileURLWithPath:(NSString *)path;
- (NSURL *)URLByAppendingPathComponent:(NSString *)p;
- (NSURL *)URLByDeletingLastPathComponent;
- (BOOL)setResourceValue:(id)v forKey:(NSString *)k error:(NSError **)err;
- (NSString *)path;
- (BOOL)isFileURL;
@end
@interface NSBundle : NSObject
+ (instancetype)mainBundle;
- (NSURL *)URLForResource:(NSString *)name withExtension:(NSString *)ext subdirectory:(NSString *)dir;
@end
@interface NSFileManager : NSObject
+ (instancetype)defaultManager;
- (NSArray *)URLsForDirectory:(NSUInteger)dir inDomains:(NSUInteger)domain;
- (BOOL)createDirectoryAtURL:(NSURL *)url withIntermediateDirectories:(BOOL)recursive attributes:(NSDictionary *)attrs error:(NSError **)err;
- (BOOL)fileExistsAtPath:(NSString *)file;
- (BOOL)removeItemAtURL:(NSURL *)url error:(NSError **)error;
@end
@interface UIColor : NSObject
+ (instancetype)colorWithRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a;
+ (instancetype)whiteColor;
+ (instancetype)labelColor;
+ (instancetype)clearColor;
+ (instancetype)tertiarySystemFillColor;
@end
@interface UIFont : NSObject
+ (instancetype)systemFontOfSize:(CGFloat)size weight:(CGFloat)weight;
@end
@interface UIImageSymbolConfiguration : NSObject
+ (instancetype)configurationWithPointSize:(CGFloat)size weight:(NSInteger)weight;
@end
@interface UIImage : NSObject
+ (instancetype)systemImageNamed:(NSString *)name withConfiguration:(UIImageSymbolConfiguration *)cfg;
@end
@interface CALayer : NSObject
@property CGFloat cornerRadius;
@property BOOL masksToBounds;
@end
@interface UIView : UIResponder
@property CGRect frame;
@property(readonly) CGRect bounds;
@property(readonly) UIEdgeInsets safeAreaInsets;
@property(getter=isHidden) BOOL hidden;
@property(getter=isOpaque) BOOL opaque;
@property CGFloat alpha;
@property NSInteger overrideUserInterfaceStyle;
@property NSUInteger autoresizingMask;
@property(readonly) UIView *superview;
- (void)insertSubview:(UIView *)v belowSubview:(UIView *)other;
- (UIView *)snapshotViewAfterScreenUpdates:(BOOL)updates;
- (void)removeFromSuperview;
+ (void)animateWithDuration:(double)d delay:(double)delay usingSpringWithDamping:(double)damping initialSpringVelocity:(double)speed options:(NSUInteger)options animations:(void (^)(void))animations completion:(void (^)(BOOL))completion;
@property(getter=isUserInteractionEnabled) BOOL userInteractionEnabled;
@property NSInteger tag;
@property(strong) UIColor *backgroundColor;
@property(strong) UIColor *tintColor;
@property(readonly) CALayer *layer;
@property(copy) NSString *accessibilityLabel;
- (instancetype)initWithFrame:(CGRect)rect;
- (void)addSubview:(UIView *)v;
+ (void)animateWithDuration:(double)d animations:(void (^)(void))block;
@end
@interface UIViewController : UIResponder
@property(strong) UIView *view;
- (void)viewDidLoad;
- (void)viewDidLayoutSubviews;
- (void)setNeedsStatusBarAppearanceUpdate;
- (void)presentViewController:(UIViewController *)c animated:(BOOL)animated completion:(void (^)(void))completion;
@end
@interface UIScreen : NSObject
+ (instancetype)mainScreen;
- (CGRect)bounds;
@end
@interface UIWindow : UIView
- (instancetype)initWithWindowScene:(id)scene;
@property(strong) UIViewController *rootViewController;
- (void)makeKeyAndVisible;
@end
@interface UILabel : UIView
@property(copy) NSString *text;
@property(strong) UIFont *font;
@property(strong) UIColor *textColor;
@property NSInteger textAlignment;
@property BOOL adjustsFontSizeToFitWidth;
@property CGFloat minimumScaleFactor;
@end
@interface UIImageView : UIView
@property(strong) UIImage *image;
@property NSInteger contentMode;
@end
@interface UIButton : UIView
+ (instancetype)buttonWithType:(NSInteger)type;
- (void)addTarget:(id)target action:(SEL)action forControlEvents:(NSUInteger)events;
@end
@interface UIGlassEffect : NSObject
+ (instancetype)effectWithStyle:(NSInteger)style;
@property BOOL interactive;
@property(strong) UIColor *tintColor;
@end
@interface UIVisualEffectView : UIView
- (instancetype)initWithEffect:(id)effect;
@property(readonly) UIView *contentView;
@end
@interface UIActivityViewController : UIViewController
- (instancetype)initWithActivityItems:(NSArray *)items applicationActivities:(NSArray *)activities;
@property(copy) void (^completionWithItemsHandler)(NSString *, BOOL, NSArray *, NSError *);
@end
@interface UIScrollView : UIView
@property NSInteger contentInsetAdjustmentBehavior;
@property BOOL bounces;
@end
@interface WKContentWorld : NSObject
+ (instancetype)pageWorld;
@end
@interface WKFrameInfo : NSObject
- (BOOL)isMainFrame;
@end
@interface WKScriptMessage : NSObject
@property(readonly) WKFrameInfo *frameInfo;
@property(readonly) id body;
@end
@interface WKUserContentController : NSObject
- (void)addScriptMessageHandlerWithReply:(id)handler contentWorld:(WKContentWorld *)world name:(NSString *)name;
@end
@interface WKWebViewConfiguration : NSObject
@property(readonly) WKUserContentController *userContentController;
@end
@interface WKWebView : UIView
- (instancetype)initWithFrame:(CGRect)rect configuration:(WKWebViewConfiguration *)config;
- (id)loadFileURL:(NSURL *)url allowingReadAccessToURL:(NSURL *)dir;
- (void)evaluateJavaScript:(NSString *)src completionHandler:(void (^)(id,NSError *))completion;
@property(readonly) UIScrollView *scrollView;
@property(readonly) NSURL *URL;
@property(weak) id navigationDelegate;
@end
