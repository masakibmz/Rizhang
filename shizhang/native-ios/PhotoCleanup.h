#pragma once
#if defined(GNUSTEP) && defined(_WIN32)
#include <io.h>
#else
extern int unlink(const char *path);
#endif

// Photo writers allocate fresh UUIDs and never overwrite an existing key.
// Collect candidates first, then protect BOTH immutable recovery snapshots.
// Run once on the serial file queue with a timestamp captured at startup.
enum { RZPhotoGraceSeconds=24*60*60 };
static NSDictionary *cleanupAttributes(NSURL *url){
    return [[NSFileManager defaultManager] attributesOfItemAtPath:url.path error:0];
}
static BOOL cleanupRegular(NSDictionary *info){
    return EQ(text(info[@"NSFileType"]),@"NSFileTypeRegular")&&
        [info[@"NSFileModificationDate"] isKindOfClass:[NSDate class]]&&
        [info[@"NSFileSize"] isKindOfClass:[NSNumber class]]&&N(info[@"NSFileSize"])>0;
}
static BOOL cleanupSlotsUnchanged(NSURL *directory,NSDictionary *slots){
    for(NSString *name in @[@"slot0.json",@"slot1.json",@"ledger-0.json",@"ledger-1.json"]){
        NSURL *url=[directory URLByAppendingPathComponent:name];
        if(slots[name]){
            if(![slots[name] isEqual:cleanupAttributes(url)])return NO;
        }else if([[NSFileManager defaultManager] fileExistsAtPath:url.path])return NO;
    }
    return YES;
}
static NSUInteger collectUnusedPhotos(NSURL *directory,NSDate *now){
    if(!directory.isFileURL||!now||!EQ(text(cleanupAttributes(directory)[@"NSFileType"]),@"NSFileTypeDirectory"))return 0;
    double started=[now timeIntervalSince1970];
    if(!(started>RZPhotoGraceSeconds))return 0;
    NSArray *names=[[NSFileManager defaultManager] contentsOfDirectoryAtPath:directory.path error:0];
    NSMutableDictionary *candidates=[NSMutableDictionary new];
    for(NSString *name in names)@autoreleasepool{
        if(name.length!=45||![name hasPrefix:@"pass-"]||![name hasSuffix:@".jpg"])continue;
        NSString *key=piece(name,5,36);if(!validPhotoKey(key))continue;
        NSDictionary *info=cleanupAttributes([directory URLByAppendingPathComponent:name]);
        if(!cleanupRegular(info)||N(info[@"NSFileSize"])>RZMaxCardImage||N(info[@"NSFileReferenceCount"])>1)continue;
        double modified=[info[@"NSFileModificationDate"] timeIntervalSince1970];
        if(modified>0&&started-modified>RZPhotoGraceSeconds)candidates[key]=info;
    }
    if(!candidates.count)return 0;
    NSMutableDictionary *slots=[NSMutableDictionary new];
    for(NSString *name in @[@"slot0.json",@"slot1.json",@"ledger-0.json",@"ledger-1.json"])@autoreleasepool{
        if(![names containsObject:name])continue;
        NSURL *url=[directory URLByAppendingPathComponent:name];
        NSDictionary *info=cleanupAttributes(url);
        if(!cleanupRegular(info)||N(info[@"NSFileSize"])>RZMaxBackup||
           [info[@"NSFileModificationDate"] timeIntervalSince1970]>started)return 0;
        NSData *bytes=[NSData dataWithContentsOfURL:url];
        if(!bytes.length||bytes.length!=N(info[@"NSFileSize"]))return 0;
        NSDictionary *snapshot=[NSJSONSerialization JSONObjectWithData:bytes options:0 error:0];
        if(!validBackupBook(snapshot)||snapshot[@"localPictures"]||snapshot[@"backupVersion"]||snapshot[@"backupCheck"])return 0;
        for(NSString *ref in photoReferences(snapshot))[candidates removeObjectForKey:ref];
        slots[name]=info;
    }
    if(!slots.count)return 0;
    NSUInteger count=0;
    for(NSString *key in candidates)@autoreleasepool{
        NSURL *url=[directory URLByAppendingPathComponent:F(@"pass-%@.jpg",key)];
        NSDictionary *info=candidates[key];
        if(![info isEqual:cleanupAttributes(url)]||!validPhotoBytes([NSData dataWithContentsOfURL:url]))continue;
        if(!cleanupSlotsUnchanged(directory,slots))break;
        if(![info isEqual:cleanupAttributes(url)])continue;
        // unlink will refuse a directory even if one replaced the candidate.
#if defined(GNUSTEP) && defined(_WIN32)
        const wchar_t *path=(const wchar_t *)[url.path fileSystemRepresentation];
        if(path&&_wunlink(path)==0)count++;
#else
        const char *path=[url.path fileSystemRepresentation];
        if(path&&unlink(path)==0)count++;
#endif
    }
    return count;
}
