#pragma once
#if __has_include(<UIKit/UIKit.h>) && !defined(RZ_STANDALONE_ABI)
#import <UIKit/UIKit.h>
#import <PhotosUI/PhotosUI.h>
#import <Vision/Vision.h>
#import <Speech/Speech.h>
#import <CloudKit/CloudKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <UserNotifications/UserNotifications.h>
#import <math.h>
static inline CGRect box(double x,double y,double w,double h){ return CGRectMake(x,y,w,h); }
#else
// Shared public ABI for the Windows preview and the native Xcode host.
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
typedef struct NSDirectionalEdgeInsets { CGFloat top,leading,bottom,trailing; } NSDirectionalEdgeInsets;
static inline CGRect box(double x,double y,double w,double h){ return (CGRect){{x,y},{w,h}}; }
typedef struct objc_class *Class;
typedef struct {NSUInteger location,length;} NSRange;
typedef struct CGAffineTransform {CGFloat a,b,c,d,tx,ty;} CGAffineTransform;
typedef struct CATransform3D {
    CGFloat m11,m12,m13,m14,m21,m22,m23,m24;
    CGFloat m31,m32,m33,m34,m41,m42,m43,m44;
} CATransform3D;
typedef unsigned short unichar;
typedef long NSComparisonResult;
typedef const void *CGColorRef;
typedef const void *CGPathRef;
typedef struct CGContext *CGContextRef;
typedef struct CGImage *CGImageRef;
@class UITabBarController,UINavigationController,UINavigationItem,UIButtonConfiguration,UITabBarItem,UIBarButtonItem,UITraitCollection,UITextField,UIAlertAction,NSDate,NSLocale,NSData,NSMutableArray,NSUUID,NSCalendar,UIAction,UIMenu,UIWindowScene,NSString;
extern double sin(double),cos(double),round(double),fabs(double),floor(double),exp(double);
extern void NSLog(NSString *format,...);
@class NSString,NSURL,NSDictionary,NSArray,NSNumber,NSError,UIColor,UIViewController,UIWindow,UIImage,UIFont,UIView,CALayer;
extern Class NSClassFromString(NSString *name);
extern NSString *const NSURLIsExcludedFromBackupKey;
extern NSString *const NSRunLoopCommonModes;
extern int UIApplicationMain(int,char **,NSString *,NSString *);
extern NSString *NSTemporaryDirectory(void);
// Mirror the public NSObject instance layout. Clang can fold ivar offsets for direct subclasses.
@protocol NSObject @end
typedef struct { unsigned long state; __unsafe_unretained id *itemsPtr; unsigned long *mutationsPtr; unsigned long extra[5]; } NSFastEnumerationState;
@protocol NSFastEnumeration
- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])stackbuf count:(NSUInteger)len;
@end
@interface NSObject <NSObject> { Class isa; }
+ (instancetype)new;
+ (instancetype)alloc;
+ (Class)class;
+ (BOOL)instancesRespondToSelector:(SEL)selector;
+ (BOOL)respondsToSelector:(SEL)sel;
- (instancetype)init;
- (id)copy;
- (id)mutableCopy;
- (BOOL)isEqual:(id)obj;
- (NSString *)description;
- (void)performSelector:(SEL)selector withObject:(id)obj afterDelay:(double)delay;
- (void)addObserver:(NSObject *)observer forKeyPath:(NSString *)key options:(NSUInteger)options context:(void *)context;
- (void)removeObserver:(NSObject *)observer forKeyPath:(NSString *)key context:(void *)context;
- (void)observeValueForKeyPath:(NSString *)key ofObject:(id)object change:(NSDictionary *)change context:(void *)context;
- (BOOL)isKindOfClass:(Class)cls;
- (BOOL)respondsToSelector:(SEL)sel;
@end
@interface NSNotificationCenter:NSObject
+ (instancetype)defaultCenter;
- (void)addObserver:(id)observer selector:(SEL)selector name:(NSString *)name object:(id)object;
- (void)removeObserver:(id)observer name:(NSString *)name object:(id)object;
@end
extern NSString * const UIApplicationDidBecomeActiveNotification;
@interface NSUserDefaults:NSObject
+ (instancetype)standardUserDefaults;
- (NSDictionary *)dictionaryRepresentation;
- (NSInteger)integerForKey:(NSString *)key;
- (void)setInteger:(NSInteger)n forKey:(NSString *)key;
- (void)setObject:(id)value forKey:(NSString *)key;
- (NSString *)stringForKey:(NSString *)key;
- (void)removeObjectForKey:(NSString *)key;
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
@interface NSArray : NSObject <NSFastEnumeration>
@property(readonly) NSUInteger count;
+ (instancetype)arrayWithObjects:(const id[])objs count:(NSUInteger)n;
- (id)objectAtIndexedSubscript:(NSUInteger)i;
- (id)firstObject;
@end
@interface NSDictionary : NSObject <NSFastEnumeration>
- (id)objectForKeyedSubscript:(id)key;
@end
@interface NSNumber : NSObject
- (const char *)objCType;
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
@interface NSError:NSObject
@property(readonly) NSInteger code;
@end
@interface NSKeyedArchiver:NSObject
+ (NSData *)archivedDataWithRootObject:(id)object requiringSecureCoding:(BOOL)secure error:(NSError **)error;
- (instancetype)initRequiringSecureCoding:(BOOL)secure;
- (void)finishEncoding;
@property(readonly) NSData *encodedData;
@end
@interface NSKeyedUnarchiver:NSObject
+ (id)unarchivedObjectOfClass:(Class)cls fromData:(NSData *)data error:(NSError **)error;
- (instancetype)initForReadingFromData:(NSData *)data error:(NSError **)error;
@property BOOL requiresSecureCoding;
- (void)finishDecoding;
@end
@interface CKServerChangeToken:NSObject @end
@interface CKRecordZoneID:NSObject @end
@interface CKRecordZone:NSObject
- (instancetype)initWithZoneName:(NSString *)name;
@property(readonly) CKRecordZoneID *zoneID;
@end
@interface CKRecordID:NSObject
- (instancetype)initWithRecordName:(NSString *)name zoneID:(CKRecordZoneID *)zoneID;
@property(readonly) NSString *recordName;
@property(readonly) CKRecordZoneID *zoneID;
@end
@interface CKRecord:NSObject
- (instancetype)initWithRecordType:(NSString *)name recordID:(CKRecordID *)uid;
- (instancetype)initWithCoder:(id)coder;
- (void)encodeSystemFieldsWithCoder:(id)coder;
@property(readonly) CKRecordID *recordID;
@property(readonly) NSString *recordType;
- (id)objectForKey:(NSString *)key;
- (void)setObject:(id)value forKey:(NSString *)key;
@end
@interface CKDatabase:NSObject
- (void)saveRecordZone:(CKRecordZone *)zone completionHandler:(void (^)(CKRecordZone *,NSError *))callback;
- (void)addOperation:(id)operation;
@end
@interface CKContainer:NSObject
+ (instancetype)containerWithIdentifier:(NSString *)name;
@property(readonly) CKDatabase *privateCloudDatabase;
- (void)fetchUserRecordIDWithCompletionHandler:(void (^)(CKRecordID *,NSError *))callback;
@end
@interface CKFetchRecordZoneChangesConfiguration:NSObject
@property(strong) CKServerChangeToken *previousServerChangeToken;
@end
@interface CKFetchRecordZoneChangesOperation:NSObject
- (instancetype)initWithRecordZoneIDs:(NSArray *)ids configurationsByRecordZoneID:(NSDictionary *)configs;
@property BOOL fetchAllChanges;
@property(copy) void (^recordWasChangedBlock)(CKRecordID *,CKRecord *,NSError *);
@property(copy) void (^recordWithIDWasDeletedBlock)(CKRecordID *,NSString *);
@property(copy) void (^recordZoneFetchCompletionBlock)(CKRecordZoneID *,CKServerChangeToken *,NSData *,BOOL,NSError *);
@property(copy) void (^fetchRecordZoneChangesCompletionBlock)(NSError *);
@end
@interface CKModifyRecordsOperation:NSObject
- (instancetype)initWithRecordsToSave:(NSArray *)records recordIDsToDelete:(NSArray *)ids;
@property NSInteger savePolicy;
@property(getter=isAtomic) BOOL atomic;
@property(copy) void (^modifyRecordsCompletionBlock)(NSArray *,NSArray *,NSError *);
@end
@interface NSURL (LedgerNetwork)
+ (instancetype)URLWithString:(NSString *)value;
@property(readonly) NSString *scheme,*host,*absoluteString;
@end
@interface NSURLRequest:NSObject
+ (instancetype)requestWithURL:(NSURL *)url cachePolicy:(NSUInteger)policy timeoutInterval:(double)seconds;
@end
@interface NSURLResponse:NSObject @end
@interface NSHTTPURLResponse:NSURLResponse
@property(readonly) NSInteger statusCode;
@end
@interface NSURLSessionDataTask:NSObject
- (void)resume;
- (void)cancel;
@end
@interface NSURLSession:NSObject
+ (instancetype)sharedSession;
- (NSURLSessionDataTask *)dataTaskWithRequest:(NSURLRequest *)request completionHandler:(void (^)(NSData *,NSURLResponse *,NSError *))handler;
@end
@interface NSBundle : NSObject
@property(readonly) NSURL *builtInPlugInsURL;
+ (instancetype)mainBundle;
- (id)objectForInfoDictionaryKey:(NSString *)key;
- (NSURL *)URLForResource:(NSString *)name withExtension:(NSString *)ext subdirectory:(NSString *)dir;
@end
@interface UIOpenURLContext:NSObject
@property(readonly) NSURL *URL;
@end
@class NSSet;
@interface UISceneConnectionOptions:NSObject
@property(readonly) NSSet *URLContexts;
@property(readonly) id notificationResponse;
@end
@interface NSFileManager : NSObject
- (NSURL *)containerURLForSecurityApplicationGroupIdentifier:(NSString *)group;
- (NSArray *)contentsOfDirectoryAtPath:(NSString *)path error:(NSError **)error;
- (NSDictionary *)attributesOfItemAtPath:(NSString *)path error:(NSError **)error;
- (BOOL)moveItemAtURL:(NSURL *)old toURL:(NSURL *)target error:(NSError **)error;
+ (instancetype)defaultManager;
- (NSArray *)URLsForDirectory:(NSUInteger)dir inDomains:(NSUInteger)domain;
- (BOOL)createDirectoryAtURL:(NSURL *)url withIntermediateDirectories:(BOOL)recursive attributes:(NSDictionary *)attrs error:(NSError **)err;
- (BOOL)fileExistsAtPath:(NSString *)file;
- (BOOL)removeItemAtURL:(NSURL *)url error:(NSError **)error;
@end
@interface UIColor : NSObject
+ (instancetype)colorWithRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a;
+ (instancetype)colorWithDynamicProvider:(UIColor *(^)(UITraitCollection *traits))provider;
+ (instancetype)whiteColor;
+ (instancetype)labelColor;
+ (instancetype)clearColor;
+ (instancetype)tertiarySystemFillColor;
@end
@interface UIFont : NSObject
@property(readonly) CGFloat pointSize;
+ (instancetype)systemFontOfSize:(CGFloat)size weight:(CGFloat)weight;
+ (instancetype)monospacedDigitSystemFontOfSize:(CGFloat)size weight:(CGFloat)weight;
@end
typedef struct CGColorSpace *CGColorSpaceRef;
extern CGColorSpaceRef CGColorSpaceCreateDeviceRGB(void);
extern void CGColorSpaceRelease(CGColorSpaceRef);
extern CGContextRef CGBitmapContextCreate(void *,NSUInteger,NSUInteger,NSUInteger,NSUInteger,CGColorSpaceRef,unsigned);
extern void CGContextDrawImage(CGContextRef,CGRect,CGImageRef);
extern void CGContextRelease(CGContextRef);
extern void CGContextSaveGState(CGContextRef),CGContextRestoreGState(CGContextRef);
extern void CGContextSetRGBFillColor(CGContextRef,CGFloat,CGFloat,CGFloat,CGFloat);
extern void CGContextFillRect(CGContextRef,CGRect);
extern CGContextRef UIGraphicsGetCurrentContext(void);
extern NSUInteger CGImageGetWidth(CGImageRef);
extern NSUInteger CGImageGetHeight(CGImageRef);
@interface NSTextCheckingResult:NSObject
@property(readonly) NSUInteger numberOfRanges;
- (NSRange)rangeAtIndex:(NSUInteger)index;
@end
@interface NSRegularExpression:NSObject
+ (instancetype)regularExpressionWithPattern:(NSString *)pattern options:(NSUInteger)options error:(NSError **)error;
- (NSTextCheckingResult *)firstMatchInString:(NSString *)s options:(NSUInteger)options range:(NSRange)range;
- (NSArray *)matchesInString:(NSString *)s options:(NSUInteger)options range:(NSRange)range;
- (NSString *)stringByReplacingMatchesInString:(NSString *)s options:(NSUInteger)options range:(NSRange)range withTemplate:(NSString *)replacement;
@end
@class AVAudioPCMBuffer;
@interface SFTranscription:NSObject
@property(readonly) NSString *formattedString;
@end
@interface SFSpeechRecognitionResult:NSObject
@property(readonly) SFTranscription *bestTranscription;
@property(readonly,getter=isFinal) BOOL final;
@end
@interface SFSpeechRecognitionTask:NSObject
- (void)cancel;
- (void)finish;
@end
@interface SFSpeechAudioBufferRecognitionRequest:NSObject
@property BOOL requiresOnDeviceRecognition,shouldReportPartialResults;
- (void)appendAudioPCMBuffer:(AVAudioPCMBuffer *)buffer;
- (void)endAudio;
@end
@interface SFSpeechRecognizer:NSObject
+ (void)requestAuthorization:(void (^)(NSInteger))completion;
- (instancetype)initWithLocale:(NSLocale *)locale;
@property(readonly,getter=isAvailable) BOOL available;
@property(readonly) BOOL supportsOnDeviceRecognition;
- (SFSpeechRecognitionTask *)recognitionTaskWithRequest:(SFSpeechAudioBufferRecognitionRequest *)request
        resultHandler:(void (^)(SFSpeechRecognitionResult *,NSError *))handler;
@end
@interface VNRecognizedText:NSObject
@property(readonly) NSString *string;
@end
@interface VNRecognizedTextObservation:NSObject
@property(readonly) CGRect boundingBox;
- (NSArray *)topCandidates:(NSUInteger)count;
@end
@interface VNRecognizeTextRequest:NSObject
@property(copy) NSArray *recognitionLanguages;
@property NSInteger recognitionLevel;
@property BOOL usesLanguageCorrection;
@property(readonly) NSArray *results;
@end
@interface VNImageRequestHandler:NSObject
- (instancetype)initWithCGImage:(CGImageRef)cg options:(NSDictionary *)options;
- (BOOL)performRequests:(NSArray *)requests error:(NSError **)error;
@end
@interface UIPasteboard:NSObject
+ (instancetype)generalPasteboard;
@property(readonly) UIImage *image;
@end
@interface UIImageSymbolConfiguration : NSObject
+ (instancetype)configurationWithPointSize:(CGFloat)size weight:(NSInteger)weight;
@end
@interface UIImage : NSObject
- (void)drawInRect:(CGRect)rect;
@property(readonly) CGImageRef CGImage;
+ (instancetype)imageWithData:(NSData *)data;
- (UIImage *)imageByPreparingThumbnailOfSize:(CGSize)size;
@property(readonly) CGSize size;
+ (instancetype)imageNamed:(NSString *)name;
+ (instancetype)systemImageNamed:(NSString *)name;
+ (instancetype)systemImageNamed:(NSString *)name withConfiguration:(UIImageSymbolConfiguration *)cfg;
@end
@interface UIGraphicsImageRendererContext:NSObject
@property(readonly) CGContextRef CGContext;
@end
@interface UIGraphicsImageRenderer:NSObject
- (instancetype)initWithSize:(CGSize)size;
- (UIImage *)imageWithActions:(void (^)(UIGraphicsImageRendererContext *context))actions;
@end
extern NSString *const kCATransitionPush,*const kCATransitionFade,*const kCATransitionFromTop,*const kCATransitionFromBottom;
@interface CATransition:NSObject
+ (instancetype)animation;
@property double duration;
@property(copy) NSString *type,*subtype;
@end
@interface CALayer : NSObject
- (void)addAnimation:(id)animation forKey:(NSString *)key;
- (void)removeAnimationForKey:(NSString *)key;
@property(strong) id contents;
@property CGRect contentsRect;
- (void)renderInContext:(CGContextRef)context;
@property CGFloat cornerRadius;
@property(copy) NSString *cornerCurve;
@property BOOL masksToBounds;
@property BOOL allowsEdgeAntialiasing;
@end
@interface UIView : UIResponder
@property CGRect frame;
@property CGRect bounds;
@property(readonly) UIEdgeInsets safeAreaInsets;
@property(getter=isHidden) BOOL hidden;
@property(getter=isOpaque) BOOL opaque;
@property CGFloat alpha;
@property NSInteger overrideUserInterfaceStyle;
@property NSInteger tintAdjustmentMode;
@property NSUInteger autoresizingMask;
@property(readonly) UIView *superview;
@property(strong) UIView *maskView;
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
+ (void)performWithoutAnimation:(void (^)(void))changes;
@end
@interface UIViewController : UIResponder
@property(strong) UIView *view;
- (void)addChildViewController:(UIViewController *)child;
- (void)didMoveToParentViewController:(UIViewController *)parent;
- (void)viewDidLoad;
- (void)viewDidLayoutSubviews;
- (void)setNeedsStatusBarAppearanceUpdate;
- (void)presentViewController:(UIViewController *)c animated:(BOOL)animated completion:(void (^)(void))completion;
@end
@interface UIScreen : NSObject
+ (instancetype)mainScreen;
- (CGRect)bounds;
@property(readonly) CGFloat scale;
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
@property NSInteger numberOfLines;
@property NSInteger lineBreakMode;
@property BOOL adjustsFontSizeToFitWidth;
@property CGFloat minimumScaleFactor;
@end
@interface UIImageView : UIView
@property(strong) UIImage *image;
@property NSInteger contentMode;
@end
@interface UIControl : UIView
@property(getter=isHighlighted) BOOL highlighted;
@property(getter=isEnabled) BOOL enabled;
@property(readonly,getter=isTracking) BOOL tracking;
- (void)sendActionsForControlEvents:(NSUInteger)events;
- (void)addTarget:(id)target action:(SEL)action forControlEvents:(NSUInteger)events;
@end
@interface UIAction : NSObject
+ (instancetype)actionWithTitle:(NSString *)title image:(UIImage *)image identifier:(NSString *)identifier handler:(void (^)(UIAction *))handler;
@property NSInteger state;
@end
@interface UIMenu : NSObject
+ (instancetype)menuWithTitle:(NSString *)title image:(UIImage *)image identifier:(NSString *)identifier options:(NSUInteger)options children:(NSArray *)children;
+ (instancetype)menuWithTitle:(NSString *)title children:(NSArray *)children;
@end
@interface UIButton : UIControl
+ (instancetype)buttonWithConfiguration:(UIButtonConfiguration *)configuration primaryAction:(UIAction *)action;
@property(strong) UIMenu *menu;
@property BOOL showsMenuAsPrimaryAction;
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
@protocol UIScrollViewDelegate @end
@interface UIScrollView : UIView
@property NSInteger contentInsetAdjustmentBehavior;
@property BOOL bounces;
@end

@interface NSCharacterSet:NSObject
+ (instancetype)whitespaceAndNewlineCharacterSet;
@end
@interface NSThread:NSObject
+ (instancetype)currentThread;
- (id)threadDictionary;
@end
@interface NSOperationQueue:NSObject
+ (instancetype)mainQueue;
@property NSInteger maxConcurrentOperationCount;
- (void)cancelAllOperations;
- (void)addOperationWithBlock:(void (^)(void))block;
@end
@interface NSData:NSObject
- (instancetype)initWithBase64EncodedString:(NSString *)text options:(NSUInteger)options;
- (NSString *)base64EncodedStringWithOptions:(NSUInteger)opts;
@property(readonly) NSUInteger length;
@property(readonly) const void *bytes;
+ (instancetype)dataWithContentsOfURL:(NSURL *)url;
+ (instancetype)dataWithBytes:(const void *)bytes length:(NSUInteger)n;
- (BOOL)writeToURL:(NSURL *)url atomically:(BOOL)atomic;
- (BOOL)isEqualToData:(NSData *)other;
@end
@interface NSJSONSerialization:NSObject
+ (BOOL)isValidJSONObject:(id)obj;
+ (NSData *)dataWithJSONObject:(id)obj options:(NSUInteger)opts error:(NSError **)err;
+ (id)JSONObjectWithData:(NSData *)data options:(NSUInteger)opts error:(NSError **)err;
@end
@interface NSString (Native)
- (CGSize)sizeWithAttributes:(NSDictionary *)attrs;
- (const char *)fileSystemRepresentation;
- (unichar)characterAtIndex:(NSUInteger)i;
- (instancetype)initWithData:(NSData *)data encoding:(NSUInteger)enc;
- (NSString *)substringToIndex:(NSUInteger)i;
- (NSString *)substringFromIndex:(NSUInteger)i;
- (NSString *)substringWithRange:(NSRange)range;
- (NSString *)stringByAppendingString:(NSString *)other;
- (NSString *)stringByReplacingOccurrencesOfString:(NSString *)a withString:(NSString *)b;
- (NSArray *)componentsSeparatedByString:(NSString *)separator;
- (NSArray *)componentsSeparatedByCharactersInSet:(NSCharacterSet *)set;
- (BOOL)hasPrefix:(NSString *)s;
- (BOOL)containsString:(NSString *)s;
- (NSInteger)integerValue;
- (NSComparisonResult)compare:(NSString *)v;
- (NSString *)lowercaseString;
- (NSString *)uppercaseString;
- (NSString *)pathExtension;
- (NSString *)stringByTrimmingCharactersInSet:(id)set;
- (double)doubleValue;
- (NSData *)dataUsingEncoding:(NSUInteger)enc;
@end
@interface NSMutableString:NSString
+ (instancetype)string;
- (void)appendString:(NSString *)s;
- (void)appendFormat:(NSString *)s,...;
@end
@interface NSArray (Collection)
- (NSArray *)subarrayWithRange:(NSRange)range;
+ (instancetype)array;
- (id)lastObject;
- (NSArray *)arrayByAddingObject:(id)obj;
- (BOOL)containsObject:(id)obj;
- (NSUInteger)indexOfObject:(id)obj;
- (NSArray *)sortedArrayWithOptions:(NSUInteger)options usingComparator:(NSComparisonResult (^)(id,id))cmp;
- (NSArray *)sortedArrayUsingComparator:(NSComparisonResult (^)(id,id))cmp;
- (NSString *)componentsJoinedByString:(NSString *)sep;
@end
@interface NSMutableArray:NSArray
- (void)addObject:(id)obj;
- (void)addObjectsFromArray:(NSArray *)list;
- (void)insertObject:(id)obj atIndex:(NSUInteger)i;
- (void)removeObjectAtIndex:(NSUInteger)i;
- (void)removeAllObjects;
- (void)removeObject:(id)object;
- (void)setObject:(id)obj atIndexedSubscript:(NSUInteger)i;
@end
@interface NSDictionary (Collection)
+ (instancetype)dictionaryWithObjects:(const id[])values forKeys:(const id[])keys count:(NSUInteger)n;
- (NSArray *)allKeys;
@property(readonly) NSUInteger count;
@end
@interface NSMutableDictionary:NSDictionary
- (void)removeAllObjects;
- (void)setObject:(id)obj forKeyedSubscript:(id)key;
- (void)addEntriesFromDictionary:(NSDictionary *)d;
- (void)removeObjectForKey:(id)key;
@end
@interface NSNumber (Numeric)
+ (NSNumber *)numberWithInt:(int)v;
+ (NSNumber *)numberWithLong:(long)v;
+ (NSNumber *)numberWithDouble:(double)v;
+ (NSNumber *)numberWithInteger:(NSInteger)v;
+ (NSNumber *)numberWithUnsignedLong:(unsigned long)v;
+ (NSNumber *)numberWithUnsignedInteger:(NSUInteger)v;
@end
@interface NSUUID:NSObject
- (instancetype)initWithUUIDString:(NSString *)s;
+ (instancetype)UUID;
- (NSString *)UUIDString;
@end
@interface NSDate:NSObject
+ (instancetype)dateWithTimeIntervalSince1970:(double)time;
- (double)timeIntervalSince1970;
+ (instancetype)date;
- (NSDate *)dateByAddingTimeInterval:(double)t;
@end
@interface NSDateComponents:NSObject
@property NSInteger year,month,day,hour,minute;
@end
@interface UNNotificationSound:NSObject
+ (instancetype)defaultSound;
@end
@interface UNMutableNotificationContent:NSObject
@property(copy) NSString *title,*body;
@property(copy) UNNotificationSound *sound;
@end
@interface UNCalendarNotificationTrigger:NSObject
+ (instancetype)triggerWithDateMatchingComponents:(NSDateComponents *)date repeats:(BOOL)repeats;
@end
@interface UNNotificationRequest:NSObject
@property(readonly) NSString *identifier;
+ (instancetype)requestWithIdentifier:(NSString *)identifier content:(UNMutableNotificationContent *)content trigger:(UNCalendarNotificationTrigger *)trigger;
@end
@interface UNUserNotificationCenter:NSObject
+ (instancetype)currentNotificationCenter;
- (void)requestAuthorizationWithOptions:(NSUInteger)options completionHandler:(void (^)(BOOL,NSError *))handler;
- (void)getPendingNotificationRequestsWithCompletionHandler:(void (^)(NSArray *))handler;
- (void)removePendingNotificationRequestsWithIdentifiers:(NSArray *)ids;
- (void)addNotificationRequest:(UNNotificationRequest *)request withCompletionHandler:(void (^)(NSError *))handler;
@end
@interface NSCalendar:NSObject
+ (instancetype)currentCalendar;
- (NSDate *)dateByAddingUnit:(NSUInteger)unit value:(NSInteger)amount toDate:(NSDate *)date options:(NSUInteger)opts;
@end
@interface NSLocale:NSObject
+ (instancetype)localeWithLocaleIdentifier:(NSString *)name;
+ (NSArray *)commonISOCurrencyCodes;
- (NSString *)localizedStringForCurrencyCode:(NSString *)code;
@end
@interface NSDateFormatter:NSObject
@property(strong) NSLocale *locale;
@property(copy) NSString *dateFormat;
- (NSString *)stringFromDate:(NSDate *)d;
- (NSDate *)dateFromString:(NSString *)s;
@end
@interface UIColor (Palette)
@property(readonly) CGColorRef CGColor;
- (BOOL)getRed:(CGFloat *)r green:(CGFloat *)g blue:(CGFloat *)b alpha:(CGFloat *)a;
+ (instancetype)secondaryLabelColor;
+ (instancetype)systemBackgroundColor;
+ (instancetype)secondarySystemGroupedBackgroundColor;
+ (instancetype)systemGroupedBackgroundColor;
+ (instancetype)systemGray5Color;
+ (instancetype)separatorColor;
+ (instancetype)blackColor;
+ (instancetype)systemOrangeColor;
+ (instancetype)systemRedColor;
- (instancetype)colorWithAlphaComponent:(CGFloat)a;
@end
@interface CALayer (Style)
@property CATransform3D sublayerTransform;
+ (instancetype)layer;
@property CGRect frame;
@property CGColorRef borderColor;
@property CGColorRef shadowColor;
@property CGColorRef backgroundColor;
@property CGFloat borderWidth;
@property CGFloat shadowRadius;
@property CGSize shadowOffset;
@property float shadowOpacity;
@property CGPathRef shadowPath;
@property NSUInteger maskedCorners;
@property BOOL shouldRasterize;
@property CGFloat rasterizationScale;
@property(strong) CALayer *mask;
- (void)insertSublayer:(CALayer *)view atIndex:(unsigned int)i;
- (void)addSublayer:(CALayer *)layer;
- (void)removeFromSuperlayer;
@end
@interface CAGradientLayer:CALayer
@property(copy) NSArray *colors;
@property(copy) NSArray *locations;
@property CGPoint startPoint;
@property CGPoint endPoint;
@end
@interface CAShapeLayer:CALayer
@property CGPathRef path;
@property BOOL unusedNativeFlag;
@property(copy) NSString *fillRule;
@end
@interface UIBezierPath:NSObject
+ (instancetype)bezierPathWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)radius;
+ (instancetype)bezierPathWithOvalInRect:(CGRect)rect;
@property(readonly) CGPathRef CGPath;
- (void)appendPath:(UIBezierPath *)path;
@end
@interface UITraitCollection:NSObject
@property(readonly) NSInteger userInterfaceStyle,userInterfaceLevel;
@end
@interface UIView (Layout)
@property(readonly) NSArray *subviews;
@property(readonly) UITraitCollection *traitCollection;
@property(readonly) UIWindow *window;
@property CGPoint center;
@property CGAffineTransform transform;
@property CATransform3D transform3D;
@property BOOL clipsToBounds;
- (UIView *)viewWithTag:(NSInteger)tag;
- (void)addGestureRecognizer:(id)recognizer;
- (void)bringSubviewToFront:(UIView *)v;
- (BOOL)endEditing:(BOOL)force;
- (void)layoutIfNeeded;
- (void)sizeToFit;
- (void)layoutSubviews;
- (CGSize)sizeThatFits:(CGSize)size;
- (CGPoint)convertPoint:(CGPoint)point toView:(UIView *)view;
- (void)didMoveToWindow;
- (void)setNeedsLayout;
- (BOOL)isDescendantOfView:(UIView *)v;
@end
@interface UITouch:NSObject
@property(readonly) UIView *view;
@property(readonly) double timestamp;
- (CGPoint)locationInView:(UIView *)view;
@end
@class UIEvent;
@interface NSSet:NSObject
@property(readonly) NSUInteger count;
- (id)anyObject;
- (BOOL)containsObject:(id)other;
@end
@interface NSMutableSet:NSSet
- (void)addObject:(id)obj;
- (void)removeObject:(id)obj;
@end
@interface UIView (RZInput)
@property(getter=isMultipleTouchEnabled) BOOL multipleTouchEnabled;
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event;
@end
@interface UIGestureRecognizer:NSObject
@property BOOL cancelsTouchesInView;
@property(weak) id delegate;
- (instancetype)initWithTarget:(id)target action:(SEL)action;
@property(readonly) NSInteger state;
@property(readonly) UIView *view;
@end
@interface UIPanGestureRecognizer:UIGestureRecognizer
- (CGPoint)translationInView:(UIView *)view;
- (CGPoint)velocityInView:(UIView *)view;
@property NSUInteger maximumNumberOfTouches;
@end
@protocol UIGestureRecognizerDelegate @end
@interface UIScrollView (Scroll)
@property CGFloat maximumZoomScale;
@property CGFloat minimumZoomScale;
@property CGFloat zoomScale;
@property CGSize contentSize;
@property CGPoint contentOffset;
@property BOOL showsVerticalScrollIndicator;
@property BOOL showsHorizontalScrollIndicator;
@property BOOL alwaysBounceVertical;
@property(getter=isScrollEnabled) BOOL scrollEnabled;
@property(readonly,getter=isTracking) BOOL tracking;
@property(readonly,getter=isDragging) BOOL dragging;
@property(readonly,getter=isDecelerating) BOOL decelerating;
@property BOOL delaysContentTouches;
@property BOOL canCancelContentTouches;
- (BOOL)touchesShouldCancelInContentView:(UIView *)view;
@property CGFloat decelerationRate;
@property(weak) id delegate;
- (void)setContentOffset:(CGPoint)point animated:(BOOL)animated;
@end
@protocol UIViewControllerTransitionCoordinatorContext <NSObject>
@property(readonly,getter=isCancelled) BOOL cancelled;
@end
@protocol UIViewControllerTransitionCoordinator <UIViewControllerTransitionCoordinatorContext>
- (BOOL)animateAlongsideTransition:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))animations completion:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))completion;
- (BOOL)animateAlongsideTransitionInView:(UIView *)view animation:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))animation completion:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))completion;
@end
@interface UIViewController (Lifecycle)
@property(readonly) id<UIViewControllerTransitionCoordinator> transitionCoordinator;
@property(readonly,getter=isBeingDismissed) BOOL beingDismissed;
@property(strong) UITabBarItem *tabBarItem;
@property BOOL hidesBottomBarWhenPushed;
@property(readonly) UITabBarController *tabBarController;
@property(readonly) UINavigationController *navigationController;
@property(readonly) UINavigationItem *navigationItem;
@property(readonly) UIViewController *presentedViewController;
@property(readonly) UIViewController *presentingViewController;
@property(copy) NSString *title;
@property NSInteger modalPresentationStyle;
@property(getter=isModalInPresentation) BOOL modalInPresentation;
@property NSInteger overrideUserInterfaceStyle;
@property(readonly) UITraitCollection *traitCollection;
- (void)viewWillAppear:(BOOL)flag;
- (void)viewWillDisappear:(BOOL)flag;
- (void)viewDidAppear:(BOOL)flag;
- (void)traitCollectionDidChange:(UITraitCollection *)prev;
- (void)dismissViewControllerAnimated:(BOOL)animated completion:(void (^)(void))completion;
@end
@interface UITabBarItem:NSObject
@property(copy) NSString *accessibilityLabel;
@property(strong) UIImage *image;
- (instancetype)initWithTitle:(NSString *)s image:(UIImage *)image tag:(NSInteger)tag;
@end
@interface UITab:NSObject
@property(copy) NSString *accessibilityLabel;
- (instancetype)initWithTitle:(NSString *)s image:(UIImage *)image identifier:(NSString *)i viewControllerProvider:(UIViewController *(^)(UITab *))block;
@property(readonly) NSString *identifier;
@end
@protocol UITabBarControllerDelegate @end
@interface UITabBarController:UIViewController
- (instancetype)initWithTabs:(NSArray *)tabs;
@property(copy) NSArray *viewControllers;
@property(copy) NSArray *tabs;
@property(weak) id delegate;
@property NSUInteger selectedIndex;
@property(readonly) UIViewController *selectedViewController;
@property(strong) UITab *selectedTab;
@property(readonly) UIView *tabBar;
@end
extern NSString *const NSFontAttributeName,*const NSForegroundColorAttributeName;
@interface UINavigationBar:UIView
@property(copy) NSDictionary *titleTextAttributes;
@end
@protocol UINavigationControllerDelegate @end
@interface UINavigationController:UIViewController
@property(weak) id<UINavigationControllerDelegate> delegate;
@property(copy) NSArray *viewControllers;
@property(readonly,getter=isNavigationBarHidden) BOOL navigationBarHidden;
- (void)setNavigationBarHidden:(BOOL)hidden animated:(BOOL)animated;
- (void)setViewControllers:(NSArray *)controllers animated:(BOOL)animated;
@property(readonly) UINavigationBar *navigationBar;
- (instancetype)initWithRootViewController:(UIViewController *)vc;
@property(readonly) UIViewController *topViewController;
- (void)pushViewController:(UIViewController *)vc animated:(BOOL)flag;
- (UIViewController *)popViewControllerAnimated:(BOOL)flag;
@end
@interface UINavigationItem:NSObject
@property BOOL hidesBackButton;
@property(strong) UIBarButtonItem *leftBarButtonItem;
@property(strong) UIBarButtonItem *rightBarButtonItem;
@property(copy) NSArray *rightBarButtonItems;
@property(strong) UIView *titleView;
@end
@interface UIBarButtonItem:NSObject
@property(getter=isEnabled) BOOL enabled;
@property(copy) NSString *accessibilityLabel;
- (instancetype)initWithImage:(UIImage *)image style:(NSInteger)style target:(id)target action:(SEL)sel;
- (instancetype)initWithTitle:(NSString *)title style:(NSInteger)style target:(id)target action:(SEL)sel;
@end
enum { UIButtonConfigurationCornerStyleCapsule=4 };
@interface UIButtonConfiguration:NSObject
+ (instancetype)glassButtonConfiguration;
+ (instancetype)prominentGlassButtonConfiguration;
+ (instancetype)filledButtonConfiguration;
@property NSInteger cornerStyle;
@property NSDirectionalEdgeInsets contentInsets;
@property(strong) UIImageSymbolConfiguration *preferredSymbolConfigurationForImage;
@property(strong) UIColor *baseForegroundColor;
@property(strong) UIColor *baseBackgroundColor;
@property(strong) UIImage *image;
@end
@interface UIButton (Buttons)
@property(copy) UIButtonConfiguration *configuration;
@property(readonly) UILabel *titleLabel;
@property(readonly) UIImageView *imageView;
- (void)setTitle:(NSString *)title forState:(NSUInteger)state;
- (void)setTitleColor:(UIColor *)color forState:(NSUInteger)state;
- (void)setImage:(UIImage *)image forState:(NSUInteger)state;
@end
@interface UIImage (Image)
- (UIImage *)imageWithTintColor:(UIColor *)color renderingMode:(NSInteger)mode;
@end
extern NSData *UIImageJPEGRepresentation(UIImage *image,CGFloat compression);
@interface NSCache:NSObject
@property NSUInteger countLimit,totalCostLimit;
- (void)setObject:(id)obj forKey:(id)key cost:(NSUInteger)cost;
- (id)objectForKey:(id)key;
- (void)setObject:(id)obj forKey:(id)key;
@end
@protocol NSItemProviderReading @end
@interface NSItemProvider:NSObject
- (id)loadObjectOfClass:(Class)c completionHandler:(void (^)(id<NSItemProviderReading> object,NSError *error))handler;
@end
@interface PHPickerFilter:NSObject
+ (instancetype)imagesFilter;
@end
@interface PHPickerConfiguration:NSObject
@property NSInteger selectionLimit;
@property(copy) PHPickerFilter *filter;
@end
@interface PHPickerResult:NSObject
@property(readonly) NSItemProvider *itemProvider;
@end
@protocol PHPickerViewControllerDelegate <NSObject> @end
@interface PHPickerViewController:UIViewController
- (instancetype)initWithConfiguration:(PHPickerConfiguration *)configuration;
@property(weak) id<PHPickerViewControllerDelegate> delegate;
@end
@interface UISegmentedControl:UIControl
@property(strong) UIColor *selectedSegmentTintColor;
- (instancetype)initWithItems:(NSArray *)items;
@property NSInteger selectedSegmentIndex;
@end
@interface UIDatePicker:UIControl
@property(strong) NSDate *date;
@property NSInteger datePickerMode;
@property NSInteger preferredDatePickerStyle;
@property(strong) NSLocale *locale;
@end
@interface UITextField:UIControl
@property(copy) NSString *placeholder;
@property(copy) NSString *text;
@property NSInteger keyboardType;
@property NSInteger returnKeyType;
@property(strong) UIFont *font;
@property NSInteger borderStyle;
@property(readonly,getter=isFirstResponder) BOOL firstResponder;
- (BOOL)resignFirstResponder;
- (BOOL)becomeFirstResponder;
@end
@interface NSIndexPath:NSObject
@property(readonly) NSInteger row;
@end
@protocol UITableViewDataSource @end
@protocol UITableViewDelegate <UIScrollViewDelegate> @end
@interface UIAccessibilityCustomAction:NSObject
- (instancetype)initWithName:(NSString *)title actionHandler:(BOOL (^)(UIAccessibilityCustomAction *))handler;
@end
@interface UIView (RZAccessibility)
@property(copy) NSArray *accessibilityCustomActions;
@end
@interface UITableViewCell:UIView
- (instancetype)initWithStyle:(NSInteger)style reuseIdentifier:(NSString *)identifier;
@property(readonly) UIView *contentView;
@property NSInteger selectionStyle;
@end
@interface UITableView:UIScrollView
@property(readonly) NSArray *visibleCells;
- (instancetype)initWithFrame:(CGRect)frame style:(NSInteger)style;
@property(weak) id dataSource;
@property CGFloat rowHeight;
@property CGFloat estimatedRowHeight;
@property NSInteger separatorStyle;
@property NSInteger keyboardDismissMode;
- (UITableViewCell *)dequeueReusableCellWithIdentifier:(NSString *)identifier;
- (UITableViewCell *)cellForRowAtIndexPath:(NSIndexPath *)path;
- (NSIndexPath *)indexPathForRowAtPoint:(CGPoint)p;
- (NSIndexPath *)indexPathForCell:(UITableViewCell *)cell;
- (void)deleteRowsAtIndexPaths:(NSArray *)indexes withRowAnimation:(NSInteger)animation;
- (void)reloadData;
@end
@interface UISearchBar:UIView
@property(copy) NSString *placeholder;
@property(copy) NSString *text;
@property NSInteger searchBarStyle;
@property(weak) id delegate;
- (BOOL)becomeFirstResponder;
- (BOOL)resignFirstResponder;
@end
@protocol UISearchBarDelegate @end
@interface UIAlertAction:NSObject
@property(getter=isEnabled) BOOL enabled;
+ (instancetype)actionWithTitle:(NSString *)title style:(NSInteger)style handler:(void (^)(UIAlertAction *))handler;
@end
@interface UIAlertController:UIViewController
@property(strong) UIAlertAction *preferredAction;
@property(copy) NSString *message;
+ (instancetype)alertControllerWithTitle:(NSString *)title message:(NSString *)message preferredStyle:(NSInteger)style;
- (void)addAction:(UIAlertAction *)action;
- (void)addTextFieldWithConfigurationHandler:(void (^)(UITextField *))block;
@property(readonly) NSArray *textFields;
@end
@interface UINotificationFeedbackGenerator:NSObject
- (void)notificationOccurred:(NSInteger)type;
@end
@interface UISelectionFeedbackGenerator:NSObject
- (void)prepare;
- (void)selectionChanged;
@end
@interface UIImpactFeedbackGenerator:NSObject
- (void)prepare;
- (instancetype)initWithStyle:(NSInteger)style;
- (void)impactOccurred;
@end
@interface UIActivityIndicatorView:UIView
- (instancetype)initWithActivityIndicatorStyle:(NSInteger)style;
- (void)startAnimating;
- (void)stopAnimating;
@end
@interface UIGlassContainerEffect:NSObject
@property CGFloat spacing;
@end
@interface NSMutableData:NSData
- (void)setLength:(NSUInteger)length;
+ (instancetype)dataWithLength:(NSUInteger)length;
@property(readonly) void *mutableBytes;
@end
@protocol NSXMLParserDelegate @end
@interface NSXMLParser:NSObject
- (instancetype)initWithData:(NSData *)data;
@property(weak) id delegate;
@property BOOL shouldResolveExternalEntities;
- (BOOL)parse;
- (void)abortParsing;
@end
@interface UTType:NSObject
+ (instancetype)typeWithFilenameExtension:(NSString *)name;
@end
@protocol UIDocumentPickerDelegate @end
@interface UIDocumentPickerViewController:UIViewController
- (instancetype)initForExportingURLs:(NSArray *)urls asCopy:(BOOL)copy;
- (instancetype)initForOpeningContentTypes:(NSArray *)types asCopy:(BOOL)copy;
@property(weak) id delegate;
@end
extern double atan2(double,double);
extern BOOL UIAccessibilityIsReduceMotionEnabled(void);
@interface UIView (RZActions)
- (void)setNeedsDisplay;
+ (void)animateWithDuration:(double)t animations:(void (^)(void))update completion:(void (^)(BOOL))complete;
+ (void)transitionWithView:(UIView *)view duration:(double)duration options:(NSUInteger)options animations:(void (^)(void))animations completion:(void (^)(BOOL))completion;
- (void)sendSubviewToBack:(UIView *)sub;
@end
@interface NSString (RZ)
- (NSRange)rangeOfString:(NSString *)s;
@end
@interface UILabel (RZ)
@property BOOL clipsToBounds;
@end
@interface CAShapeLayer (Drawing)
@property CGColorRef fillColor;
@property CGColorRef strokeColor;
@property CGFloat lineWidth;
@property(copy) NSArray *lineDashPattern;
@end
@interface UIBezierPath (Plot)
@property CGFloat lineWidth;
- (void)stroke;
- (void)fill;
+ (instancetype)bezierPath;
- (void)closePath;
- (void)moveToPoint:(CGPoint)p;
- (void)addLineToPoint:(CGPoint)p;
- (void)addQuadCurveToPoint:(CGPoint)end controlPoint:(CGPoint)control;
- (void)addArcWithCenter:(CGPoint)center radius:(CGFloat)radius startAngle:(CGFloat)start endAngle:(CGFloat)end clockwise:(BOOL)clockwise;
- (void)addClip;
- (void)closePath;
@end
@interface UITapGestureRecognizer:UIGestureRecognizer @end
@interface UILongPressGestureRecognizer:UIGestureRecognizer
@property double minimumPressDuration;
@property CGFloat allowableMovement;
@end
@interface UIPinchGestureRecognizer:UIGestureRecognizer
@property CGFloat scale;
@end
@interface UIGestureRecognizer (Location)
- (CGPoint)locationInView:(UIView *)view;
- (void)requireGestureRecognizerToFail:(UIGestureRecognizer *)other;
@end
@interface UIScrollView (RZ)
@property(readonly) UIPanGestureRecognizer *panGestureRecognizer;
@end
@interface NSRunLoop:NSObject
+ (instancetype)mainRunLoop;
@end
typedef struct {float minimum,maximum,preferred;} CAFrameRateRange;
@interface CADisplayLink:NSObject
@property CAFrameRateRange preferredFrameRateRange;
@property(readonly) double targetTimestamp;
+ (instancetype)displayLinkWithTarget:(id)target selector:(SEL)action;
@property(readonly) double timestamp;
- (void)addToRunLoop:(NSRunLoop *)loop forMode:(NSString *)mode;
- (void)invalidate;
@end
extern double CACurrentMediaTime(void);
@interface UISlider:UIControl
@property(getter=isContinuous) BOOL continuous;
@property float value;
@property(strong) UIColor *minimumTrackTintColor;
@property(strong) UIColor *maximumTrackTintColor;
@end
@interface UISwitch:UIControl
@property(getter=isOn) BOOL on;
@property(strong) UIColor *onTintColor;
@end
@interface UITab (RZ)
@property(strong) UIImage *image;
@end
@interface UITextField (RZ)
@property NSInteger textAlignment;
@end
@interface UIColor (RZ)
- (void)setStroke;
- (void)setFill;
+ (instancetype)colorWithHue:(CGFloat)h saturation:(CGFloat)s brightness:(CGFloat)b alpha:(CGFloat)a;
@end
@interface UIViewController (RZ)
- (void)viewDidDisappear:(BOOL)animated;
@end
@protocol UISheetPresentationControllerDetentResolutionContext
@property(readonly) CGFloat maximumDetentValue;
@end
@interface UISheetPresentationControllerDetent:NSObject
+ (instancetype)mediumDetent;
+ (instancetype)largeDetent;
+ (instancetype)customDetentWithIdentifier:(NSString *)identifier resolver:(CGFloat (^)(id<UISheetPresentationControllerDetentResolutionContext>))resolver;
@end
@class UIPresentationController;
@protocol UIAdaptivePresentationControllerDelegate <NSObject>
- (void)presentationControllerDidDismiss:(UIPresentationController *)controller;
@end
@interface UIPresentationController:NSObject
@property(weak) id<UIAdaptivePresentationControllerDelegate> delegate;
@property(readonly) UIViewController *presentedViewController;
@end
@interface UISheetPresentationController:UIPresentationController
@property(copy) NSArray *detents;
@property BOOL prefersGrabberVisible;
@property CGFloat preferredCornerRadius;
@end
@interface UIViewController (Sheet)
@property(readonly) UIPresentationController *presentationController;
@property(readonly) UISheetPresentationController *sheetPresentationController;
@end
@interface NSLayoutConstraint:NSObject
@property(getter=isActive) BOOL active;
@property float priority;
@end
@interface NSLayoutAnchor:NSObject
- (NSLayoutConstraint *)constraintEqualToAnchor:(NSLayoutAnchor *)anchor constant:(CGFloat)constant;
- (NSLayoutConstraint *)constraintLessThanOrEqualToAnchor:(NSLayoutAnchor *)anchor constant:(CGFloat)constant;
@end
@interface NSLayoutDimension:NSLayoutAnchor
- (NSLayoutConstraint *)constraintGreaterThanOrEqualToConstant:(CGFloat)constant;
@end
@interface UILayoutGuide:NSObject
@property(readonly) CGRect layoutFrame;
@property(readonly) NSLayoutAnchor *topAnchor,*bottomAnchor;
@end
@interface UIKeyboardLayoutGuide:UILayoutGuide @end
@interface UIView (Keyboard)
@property BOOL translatesAutoresizingMaskIntoConstraints;
@property(readonly) NSLayoutAnchor *topAnchor,*bottomAnchor,*leadingAnchor,*trailingAnchor;
@property(readonly) NSLayoutDimension *heightAnchor;
@property(readonly) UILayoutGuide *safeAreaLayoutGuide;
@property(readonly) UIKeyboardLayoutGuide *keyboardLayoutGuide;
@end
#endif
