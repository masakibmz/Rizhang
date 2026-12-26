#pragma once
// The system grants access only to the images chosen by the user. The
// draft holds bounded JPEGs until Save. No photo library enumeration.
static UIImage *ledgerPhoto(id item){
    if([item isKindOfClass:[NSData class]])return [UIImage imageWithData:item];
    NSString *key=text(item);if(!key.length)return nil;
    static NSCache *pictures;
    if(!pictures){pictures=[NSCache new];pictures.countLimit=12;}
    UIImage *image=[pictures objectForKey:key];
    if(image)return image;
    NSData *data=readCardImage(key);
    if(validPhotoBytes(data))image=[UIImage imageWithData:data];
    if(image)[pictures setObject:image forKey:key];
    return image;
}
typedef void (^RZPicturesChosen)(NSArray *);
@interface RZPhotoRequest:NSObject<PHPickerViewControllerDelegate>{
    __weak UIViewController *owner;
    RZPicturesChosen finish;
    NSArray *results;
    NSMutableArray *ready;
    NSInteger side;
}
@property(readonly) BOOL busy;
- (void)pick:(UIViewController *)page card:(BOOL)card done:(RZPicturesChosen)done;
@end
@implementation RZPhotoRequest
- (BOOL)busy{return finish!=nil;}
- (void)pick:(UIViewController *)page card:(BOOL)card done:(RZPicturesChosen)done{
    if(self.busy||page.presentedViewController)return;
    owner=page;finish=[done copy];side=card?1200:1680;
    PHPickerConfiguration *config=[PHPickerConfiguration new];
    config.filter=[PHPickerFilter imagesFilter];config.selectionLimit=card?1:9;
    PHPickerViewController *picker=[[PHPickerViewController alloc]initWithConfiguration:config];picker.delegate=self;
    [page presentViewController:picker animated:YES completion:nil];
}
- (void)loadNext{
    if(!owner||ready.count>=results.count){
        RZPicturesChosen callback=finish;finish=nil;results=nil;
        NSArray *batch=[ready copy];ready=nil;
        if(owner&&callback&&batch.count)callback(batch);
        return;
    }
    PHPickerResult *r=results[ready.count];
    [r.itemProvider loadObjectOfClass:[UIImage class] completionHandler:^(id<NSItemProviderReading> object,NSError *error){
        @autoreleasepool{
            UIImage *source=[(id)object isKindOfClass:[UIImage class]]?(UIImage *)object:nil;
            UIImage *thumb=[source imageByPreparingThumbnailOfSize:(CGSize){self->side,self->side}];
            NSData *bytes=thumb?UIImageJPEGRepresentation(thumb,.85):nil;
            if(bytes.length>RZMaxCardImage)bytes=UIImageJPEGRepresentation(thumb,.65);
            [[NSOperationQueue mainQueue] addOperationWithBlock:^{
                if(!validPhotoBytes(bytes)){
                    self->finish=nil;self->results=nil;self->ready=nil;
                    if(self->owner.view.window)notice(self->owner,@"未能读取照片",@"请换一张图片，或等原图下载完成后重试。");
                    return;
                }
                [self->ready addObject:bytes];[self loadNext];
            }];
        }
    }];
}
- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray *)selected{
    results=[selected copy];ready=[NSMutableArray new];
    [picker dismissViewControllerAnimated:YES completion:^{[self loadNext];}];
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
    b.backgroundColor=alpha(MUTED,.1);roundView(b,14);b.clipsToBounds=YES;
    UIImage *image=Hidden?nil:ledgerPhoto(item);
    if(image)picture(b,b.bounds,image,14).contentMode=2;
    else glyph(b,b.bounds,Hidden?@"eye.slash":@"photo",20,MUTED);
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
    [self dismissViewControllerAnimated:YES completion:^{callback(draft);}];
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
        UIView *disc=block(drop,box(11,6,25,25),alpha([UIColor blackColor],.62),13);disc.userInteractionEnabled=NO;
        glyph(disc,disc.bounds,@"xmark",11,WHITE);
    }
    long next=items.count;
    UIButton *add=tap(scroll,box(17+next%3*(side+10),y+next/3*(side+10),side,side),@"添加图片",self,@selector(add),0);
    add.backgroundColor=alpha(ORANGE,.085);roundView(add,15);
    glyph(add,box(0,side*.5-32,side,36),@"photo.badge.plus",23,ORANGE);
    label(add,box(0,side*.5+6,side,22),@"添加图片",14,.34,ORANGE,1);
    [self finish:y+(next/3+1)*(side+10)];
}
@end
