#pragma once
// Keep pictures out of the hot path that serializes every ledger write.
// Only a portable full backup contains the compressed image bytes.
static NSMutableDictionary *demoCardFiles;
enum { RZMaxCardImage=2000000, RZMaxBackup=100000000 };
static NSString *photoKey(NSDictionary *spec){return text(dictOrEmpty(spec)[@"cardArtwork"]);}
static BOOL validPhotoKey(NSString *key){
    return key.length==36&&EQ([[[NSUUID alloc]initWithUUIDString:key] UUIDString],key);
}
// Only look up bundled file names in the packaged catalogue. A book can
// refer to an ID, never a path. Only local photos enter the backup payload.
static NSDictionary *cardDesign(id choice){
    if(![choice isKindOfClass:[NSString class]])return nil;
    for(NSDictionary *design in RZLibrary[@"cardDesigns"])
        if(EQ(design[@"id"],choice))return design;
    return nil;
}
static NSString *cardCover(NSDictionary *spec){
    NSString *key=photoKey(spec);
    return key.length?key:cardDesign(spec[@"cardDesign"])[@"id"];
}
static void applyCardCover(NSMutableDictionary *spec,id choice){
    [spec removeObjectForKey:@"cardDesign"];
    [spec removeObjectForKey:@"cardArtwork"];
    if(cardDesign(choice))spec[@"cardDesign"]=choice;
    else if([choice isKindOfClass:[NSString class]]&&validPhotoKey(choice))spec[@"cardArtwork"]=choice;
}
static NSURL *cardFile(NSString *key){
    if(!validPhotoKey(key)||Demo||!activeLedgerDirectory())return nil;
    return [activeLedgerDirectory() URLByAppendingPathComponent:F(@"pass-%@.jpg",key)];
}
static NSData *readCardImage(NSString *key){
    if(!validPhotoKey(key))return nil;
    if(Demo)return demoCardFiles[key];
    NSURL *file=cardFile(key);
    return file?[NSData dataWithContentsOfURL:file]:nil;
}
static BOOL validPhotoBytes(NSData *data){
    if(data.length<4||data.length>RZMaxCardImage)return NO;
    const unsigned char *p=data.bytes;
    return p[0]==255&&p[1]==216&&p[data.length-2]==255&&p[data.length-1]==217;
}
static void discardNewPhoto(NSString *key){
    if(!validPhotoKey(key))return;
    if(Demo){[demoCardFiles removeObjectForKey:key];return;}
    NSURL *file=cardFile(key);
    if(file)[[NSFileManager defaultManager] removeItemAtURL:file error:0];
}
static NSString *writeCardImage(NSData *data){
    if(!validPhotoBytes(data)||ReadError)return nil;
    NSString *key=[[NSUUID UUID] UUIDString];
    if(Demo){
        if(!demoCardFiles)demoCardFiles=[NSMutableDictionary new];
        demoCardFiles[key]=data;return key;
    }
    NSURL *file=cardFile(key);
    if(!file||[[NSFileManager defaultManager] fileExistsAtPath:file.path]||![data writeToURL:file atomically:YES])return nil;
    if(![data isEqualToData:readCardImage(key)]){discardNewPhoto(key);return nil;}
    return key;
}
static NSArray *photoReferences(NSDictionary *snapshot){
    NSMutableArray *refs=[NSMutableArray new];
    NSDictionary *wallet=dictOrEmpty(snapshot[@"wallet"]);
    for(NSString *name in wallet){
        NSString *key=photoKey(wallet[name]);if(key.length)[refs addObject:key];
    }
    for(NSString *field in @[@"rows",@"trash"])
        for(NSDictionary *r in arrayOrEmpty(snapshot[field]))
            if(r[@"receiptPhotos"])[refs addObjectsFromArray:arrayOrEmpty(r[@"receiptPhotos"])];
    return refs;
}
static void discardDraftFiles(NSArray *keys){
    for(NSString *key in keys)discardNewPhoto(key);
}
static NSArray *stagePhotoList(NSArray *items,NSMutableArray *created){
    NSMutableArray *keys=[NSMutableArray new];
    for(id item in items){
        if([item isKindOfClass:[NSData class]]){
            NSString *key=writeCardImage(item);
            if(!key)return nil;
            [created addObject:key];[keys addObject:key];
        }else if(validPhotoKey(text(item)))[keys addObject:item];
        else return nil;
    }
    return [keys copy];
}
// A photograph-only edit must not be treated as an edit to the imported
// row. In particular it cannot rebase an account or shuffle equal times.
static BOOL saveEntryWithPhotos(NSDictionary *row,NSArray *items,BOOL photosOnly,NSArray *withdrawals,NSDictionary *goalPatch){
    NSMutableArray *created=[NSMutableArray new];
    NSArray *keys=stagePhotoList(items,created);
    BOOL success=NO;
    if(keys){
        NSMutableDictionary *entry=[row mutableCopy];
        if(keys.count)entry[@"receiptPhotos"]=keys;else [entry removeObjectForKey:@"receiptPhotos"];
        if(photosOnly){
            NSMutableArray *rows=[ROWS mutableCopy];
            for(NSUInteger i=0;i<rows.count;i++)if(EQ(rows[i][@"id"],entry[@"id"])){
                rows[i]=[entry copy];success=commit(@{@"rows":rows});break;
            }
        }else success=saveEntryRows(entry,withdrawals,goalPatch);
    }
    if(!success)discardDraftFiles(created);
    return success;
}
static BOOL saveRowWithPhotos(NSDictionary *row,NSArray *items,BOOL photosOnly){
    return saveEntryWithPhotos(row,items,photosOnly,nil,nil);
}
#import "BackupFormat.h"
