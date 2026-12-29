#pragma once
// UIKit may deliver picker completion and sheet dismissal in either order.
// Only the matching picker may start a batch, and only once. The next
// request can start as soon as a cancelled picker has closed.
typedef void (^RZPicturesChosen)(NSArray *);
@interface RZPhotoSelection:NSObject{
 @private id activePicker;
    RZPicturesChosen finish;
 @protected NSArray *results;
    NSMutableArray *ready;
}
@property(readonly) BOOL busy;
- (BOOL)beginPicker:(id)picker done:(RZPicturesChosen)done;
- (BOOL)receive:(NSArray *)items fromPicker:(id)picker;
- (BOOL)beginLoadingAfterDismissal:(id)picker;
- (void)finishSelection:(BOOL)deliver;
@end
@implementation RZPhotoSelection
- (BOOL)busy{return finish!=nil;}
- (BOOL)beginPicker:(id)picker done:(RZPicturesChosen)done{
    if(self.busy||!picker||!done)return NO;
    activePicker=picker;finish=[done copy];return YES;
}
- (BOOL)receive:(NSArray *)items fromPicker:(id)picker{
    if(!picker||picker!=activePicker||results)return NO;
    // An explicit cancel has no work to defer until the dismissal animation.
    if(!items.count){[self finishSelection:NO];return YES;}
    results=[items copy];return YES;
}
- (BOOL)beginLoadingAfterDismissal:(id)picker{
    if(!picker||picker!=activePicker)return NO;
    activePicker=nil;
    if(!results.count){[self finishSelection:NO];return NO;}
    ready=[NSMutableArray new];return YES;
}
- (void)finishSelection:(BOOL)deliver{
    RZPicturesChosen callback=finish;
    NSArray *batch=deliver?[ready copy]:nil;
    activePicker=nil;finish=nil;results=nil;ready=nil;
    if(callback&&batch.count)callback(batch);
}
@end
