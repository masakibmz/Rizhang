#pragma once
// Keep the cache separate from the on-disk JPEGs. Never use a ledger value
// as a bundled path. The file parameter comes from the packaged catalogue.
enum { RZThumbPixels=384,RZCardPixels=1200,RZArtCostLimit=28*1024*1024 };
static NSCache *ledgerImages;
static NSOperationQueue *imageDecoder;
static void resetLedgerImages(void){
    [imageDecoder cancelAllOperations];imageDecoder=nil;ledgerImages=nil;
}
@interface RZArtworkView:UIImageView {
    NSURL *sourceURL;
    NSData *draft;
    NSString *cacheID;
    NSInteger requested;
    BOOL bundled;
}
- (void)loadForWidth:(double)width;
- (void)usePhoto:(id)item bundledFile:(NSString *)file;
@end
@implementation RZArtworkView
- (void)usePhoto:(id)item bundledFile:(NSString *)file{
    bundled=file.length>0;
    if(bundled){
        sourceURL=[[NSBundle mainBundle] URLForResource:file withExtension:nil subdirectory:nil];
        cacheID=file;
    }else if([item isKindOfClass:[NSData class]]){
        draft=item; // unsaved photos stay local to this view
    }else if(validPhotoKey(text(item))){
        if(Demo)draft=readCardImage(item);
        else sourceURL=cardFile(item);
        cacheID=F(@"%@/%@",ActiveBookID?:@"demo",item);
    }
}
- (void)loadForWidth:(double)width{
    if(!sourceURL&&!draft)return;
    long pixels=(long)lo(RZCardPixels,hi(96,round(width*[UIScreen mainScreen].scale)));
    if(pixels==requested)return;
    requested=pixels;
    if(!ledgerImages){
        ledgerImages=[NSCache new];ledgerImages.countLimit=32;ledgerImages.totalCostLimit=RZArtCostLimit;
        imageDecoder=[NSOperationQueue new];imageDecoder.maxConcurrentOperationCount=2;
    }
    NSCache *images=ledgerImages;
    long epoch=BookEpoch;
    NSString *key=cacheID?F(@"%@/%ld",cacheID,pixels):nil;
    UIImage *cached=key?[images objectForKey:key]:nil;
    if(cached){self.image=cached;return;}
    NSURL *url=sourceURL;
    NSData *bytes=draft;
    BOOL asset=bundled;
    __weak RZArtworkView *slot=self;
    [imageDecoder addOperationWithBlock:^{
        @autoreleasepool{
            UIImage *result=key?[images objectForKey:key]:nil;
            if(!result){
                NSData *data=bytes?:[NSData dataWithContentsOfURL:url];
                if(!data||(!asset&&!validPhotoBytes(data)))return;
                UIImage *source=[UIImage imageWithData:data];
                result=[source imageByPreparingThumbnailOfSize:(CGSize){pixels,pixels}];
                if(!result&&hi(source.size.width,source.size.height)<=pixels)result=source;
                if(!result)return;
                if(key)[images setObject:result forKey:key cost:(NSUInteger)(result.size.width*result.size.height*4)];
            }
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                RZArtworkView *view=slot;
                if(epoch!=BookEpoch||!view||view->requested!=pixels)return;
                view.image=result;
            }];
        }
    }];
}
@end
static RZArtworkView *artwork(UIView *host,CGRect frame,id item,NSString *file,double radius,double width){
    RZArtworkView *view=[[RZArtworkView alloc]initWithFrame:frame];
    view.contentMode=2;view.clipsToBounds=YES;roundView(view,radius);
    [host addSubview:view];[view usePhoto:item bundledFile:file];
    [view loadForWidth:width];
    return view;
}
