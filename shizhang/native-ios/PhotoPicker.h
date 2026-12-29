#pragma once
#import "Artwork.h"
#import "PhotoSelection.h"
// The system grants access only to the images chosen by the user. The
// draft holds bounded JPEGs until Save. No photo library enumeration.
static UIImage *ledgerPhoto(id item){
    if([item isKindOfClass:[NSData class]])return [UIImage imageWithData:item];
    NSData *data=readCardImage(text(item));
    return validPhotoBytes(data)?[UIImage imageWithData:data]:nil;
}
static NSData *boundedPhotoJPEG(UIImage *source,NSInteger side){
    UIImage *thumb=[source imageByPreparingThumbnailOfSize:(CGSize){side,side}];
    NSData *bytes=thumb?UIImageJPEGRepresentation(thumb,.85):nil;
    if(bytes.length>RZMaxCardImage)bytes=UIImageJPEGRepresentation(thumb,.65);
    return validPhotoBytes(bytes)?bytes:nil;
}
@interface RZPhotoRequest:RZPhotoSelection<PHPickerViewControllerDelegate,UIAdaptivePresentationControllerDelegate>{
    __weak UIViewController *owner;
    NSInteger side;
}
- (void)pickScreenshot:(UIViewController *)page done:(RZPicturesChosen)done;
- (void)pick:(UIViewController *)page card:(BOOL)card done:(RZPicturesChosen)done;
@end
@implementation RZPhotoRequest
- (void)pick:(UIViewController *)page card:(BOOL)card done:(RZPicturesChosen)done{
    [self pickImages:page pixels:card?RZCardPixels:1680 limit:card?1:9 done:done];
}
- (void)pickScreenshot:(UIViewController *)page done:(RZPicturesChosen)done{
    [self pickImages:page pixels:3000 limit:1 done:done];
}
- (void)pickImages:(UIViewController *)page pixels:(NSInteger)pixels limit:(NSInteger)limit done:(RZPicturesChosen)done{
    if(self.busy||!page.view.window||page.presentedViewController)return;
    PHPickerConfiguration *config=[PHPickerConfiguration new];
    config.filter=[PHPickerFilter imagesFilter];config.selectionLimit=limit;
    PHPickerViewController *picker=[[PHPickerViewController alloc]initWithConfiguration:config];picker.delegate=self;
    if(![self beginPicker:picker done:done])return;
    owner=page;side=pixels;
    [page presentViewController:picker animated:easeOn() completion:nil];
    picker.presentationController.delegate=self;
}
- (void)loadNext{
    if(!owner||ready.count>=results.count){
        [self finishSelection:owner!=nil];
        return;
    }
    PHPickerResult *r=results[ready.count];
    [r.itemProvider loadObjectOfClass:[UIImage class] completionHandler:^(id<NSItemProviderReading> object,NSError *error){
        @autoreleasepool{
            UIImage *source=[(id)object isKindOfClass:[UIImage class]]?(UIImage *)object:nil;
            NSData *bytes=boundedPhotoJPEG(source,self->side);
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(!validPhotoBytes(bytes)){
                    [self finishSelection:NO];
                    if(self->owner.view.window)notice(self->owner,@"未能读取照片",@"请换一张图片，或等原图下载完成后重试。");
                    return;
                }
                [self->ready addObject:bytes];[self loadNext];
            }];
        }
    }];
}
- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray *)selected{
    if(![self receive:selected fromPicker:picker])return;
    if(picker.presentingViewController){
        [picker dismissViewControllerAnimated:easeOn() completion:^{
            if([self beginLoadingAfterDismissal:picker])[self loadNext];
        }];
    }else if([self beginLoadingAfterDismissal:picker])[self loadNext];
}
- (void)presentationControllerDidDismiss:(UIPresentationController *)controller{
    if([self beginLoadingAfterDismissal:controller.presentedViewController])[self loadNext];
}
@end
@interface RZPhotoViewer:LedgerScreen<UIScrollViewDelegate>{
 @public id reference;
 @private UIImageView *preview;
}
@end
@implementation RZPhotoViewer
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"账单图片";
    scroll.delegate=self;scroll.maximumZoomScale=5;scroll.minimumZoomScale=1;
}
- (BOOL)canSwipeBack{return !scroll||scroll.zoomScale<=1.001;}
- (void)draw{
    scroll.zoomScale=1;scroll.contentSize=(CGSize){width,height};
    self.view.backgroundColor=plain();
    UIImage *image=ledgerPhoto(reference);
    if(image){
        preview=picture(scroll,box(0,top,width,height-top-bottom),image,0);
        preview.contentMode=1;
    }else label(scroll,box(13,height*.44,width-26,54),@"无法打开这张图片",16,.25,MUTED,1);
}
- (UIView *)viewForZoomingInScrollView:(UIScrollView *)view{return preview;}
@end
static void showLedgerPhoto(UIViewController *owner,id value){
    if(owner.presentedViewController)return;
    RZPhotoViewer *v=[RZPhotoViewer new];v->reference=value;showSheet(owner,v);
}
static UIButton *photoThumb(UIView *host,CGRect frame,id item,id target,SEL action,long index){
    UIButton *b=tap(host,frame,F(@"查看图片 %ld",index+1),target,action,index);
    b.backgroundColor=alpha(MUTED,.1);roundView(b,RZRadiusControl);b.clipsToBounds=YES;
    glyph(b,b.bounds,Hidden?@"eye.slash":@"photo",RZTypeSection,MUTED);
    if(!Hidden)artwork(b,b.bounds,item,nil,RZRadiusControl,W(b));
    return b;
}
@interface RZReceiptPhotos:LedgerScreen{
 @public NSMutableArray *items;
    RZPicturesChosen update;
 @private RZPhotoRequest *request;
}
@end
@implementation RZReceiptPhotos
- (void)viewDidLoad{
    [super viewDidLoad];request=[RZPhotoRequest new];self.title=@"账单图片";
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithTitle:@"完成" style:2 target:self action:@selector(finish)];
}
- (void)finish{
    if(request.busy){notice(self,@"正在处理图片",@"请稍等片刻。");return;}
    NSArray *draft=[items copy];RZPicturesChosen callback=update;
    [self dismissViewControllerAnimated:easeOn() completion:^{callback(draft);}];
}
- (void)add{
    __weak RZReceiptPhotos *weak=self;
    [request pick:self card:NO done:^(NSArray *selection){
        RZReceiptPhotos *page=weak;if(!page)return;
        [page->items addObjectsFromArray:selection];[page reload];feedback();
    }];
}
- (void)remove:(UIButton *)b{
    if(b.tag<0||b.tag>=items.count)return;
    [items removeObjectAtIndex:b.tag];[self reload];feedback();
}
- (void)inspect:(UIButton *)b{
    if(b.tag>=0&&b.tag<items.count)showLedgerPhoto(self,items[b.tag]);
}
- (void)draw{
    double side=floor((width-54)/3),y=top+16;
    for(long i=0;i<items.count;i++){
        double x=17+i%3*(side+10),row=y+i/3*(side+10);
        photoThumb(scroll,box(x,row,side,side),items[i],self,@selector(inspect:),i);
        UIButton *drop=tap(scroll,box(x+side-42,row,42,42),@"移除这张图片",self,@selector(remove:),i);
        UIView *disc=block(drop,box(11,6,25,25),alpha(semantic(RZScrim),.66),13);disc.userInteractionEnabled=NO;
        glyph(disc,disc.bounds,@"xmark",11,WHITE);
    }
    long next=items.count;
    UIButton *add=tap(scroll,box(17+next%3*(side+10),y+next/3*(side+10),side,side),@"添加图片",self,@selector(add),0);
    add.backgroundColor=selectionTint();roundView(add,RZRadiusControl);
    glyph(add,box(0,side*.5-32,side,36),@"photo.badge.plus",23,ORANGE);
    label(add,box(0,side*.5+6,side,22),@"添加图片",14,.34,ORANGE,1);
    [self finish:y+(next/3+1)*(side+10)];
}
@end
