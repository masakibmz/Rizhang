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
    if(!validPhotoKey(key)||Demo||!LedgerDirectory)return nil;
    return [LedgerDirectory URLByAppendingPathComponent:F(@"pass-%@.jpg",key)];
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
    for(NSDictionary *r in arrayOrEmpty(snapshot[@"rows"]))
        if(r[@"receiptPhotos"])[refs addObjectsFromArray:arrayOrEmpty(r[@"receiptPhotos"])];
    return refs;
}
static NSData *portableBackup(NSDictionary *snapshot){
    NSMutableDictionary *draft=[snapshot mutableCopy],*images=[NSMutableDictionary new];
    for(NSString *key in photoReferences(snapshot)){
        if(images[key])continue;
        NSData *data=readCardImage(key);if(!validPhotoBytes(data))return nil;
        images[key]=[data base64EncodedStringWithOptions:0];
    }
    if(images.count)draft[@"localPictures"]=images;
    return [NSJSONSerialization dataWithJSONObject:draft options:0 error:0];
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
static BOOL saveRowWithPhotos(NSDictionary *row,NSArray *items,BOOL photosOnly){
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
        }else success=saveRow(entry,NO);
    }
    if(!success)discardDraftFiles(created);
    return success;
}
// Stage immutable copies with fresh IDs. An imported UUID can never
// overwrite a local file. A failed import rolls back only these copies.
static BOOL restorePortableBackup(NSDictionary *backup){
    if(ROWS.count||ReadError||!validBook(backup))return NO;
    NSMutableDictionary *draft=[backup mutableCopy],*keys=[NSMutableDictionary new];
    NSDictionary *photos=dictOrEmpty(draft[@"localPictures"]);
    [draft removeObjectForKey:@"localPictures"];
    NSMutableArray *created=[NSMutableArray new];
    BOOL ready=YES;
    for(NSString *key in photoReferences(draft)){
        if(!validPhotoKey(text(key))){ready=NO;break;}
        if(keys[key])continue;
        NSString *s=text(photos[key]);
        if(!s.length||s.length>RZMaxCardImage*4/3+8){ready=NO;break;}
        NSData *image=[[NSData alloc]initWithBase64EncodedString:s options:0];
        if(!validPhotoBytes(image)){ready=NO;break;}
#if !defined(GNUSTEP)
        UIImage *decoded=[UIImage imageWithData:image];
        if(!decoded||decoded.size.width>1800||decoded.size.height>1800){ready=NO;break;}
#endif
        NSString *fresh=writeCardImage(image);
        if(!fresh){ready=NO;break;}
        [created addObject:fresh];keys[key]=fresh;
    }
    if(ready&&keys.count){
        NSMutableDictionary *wallet=[dictOrEmpty(draft[@"wallet"]) mutableCopy];
        for(NSString *name in [wallet allKeys]){
            NSString *key=photoKey(wallet[name]);if(!key.length)continue;
            NSMutableDictionary *spec=[wallet[name] mutableCopy];
            spec[@"cardArtwork"]=keys[key];wallet[name]=spec;
        }
        if(wallet.count)draft[@"wallet"]=wallet;
        NSMutableArray *rows=[draft[@"rows"] mutableCopy];
        for(NSUInteger i=0;i<rows.count;i++){
            NSArray *old=arrayOrEmpty(rows[i][@"receiptPhotos"]);if(!old.count)continue;
            NSMutableArray *updated=[NSMutableArray new];for(NSString *key in old)[updated addObject:keys[key]];
            NSMutableDictionary *entry=[rows[i] mutableCopy];entry[@"receiptPhotos"]=updated;rows[i]=entry;
        }
        draft[@"rows"]=rows;
    }
    if(ready&&!ROWS.count&&commit(draft))return YES;
    discardDraftFiles(created);return NO;
}
