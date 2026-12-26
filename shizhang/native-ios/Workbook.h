#pragma once
#import "Ledger.h"
#if __has_include(<zlib.h>)
#import <zlib.h>
#else
// zlib's public ABI for arm64. Only the two XML parts needed by this importer are inflated.
typedef struct {
    const unsigned char *next_in;
    unsigned int avail_in;
    unsigned long total_in;
    unsigned char *next_out;
    unsigned int avail_out;
    unsigned long total_out;
    void *msg,*state,*zalloc,*zfree,*opaque;
    int data_type;
    unsigned long adler,reserved;
} z_stream;
extern const char *zlibVersion(void);
extern int inflateInit2_(z_stream *,int,const char *,int),inflate(z_stream *,int),inflateEnd(z_stream *);
extern unsigned long crc32(unsigned long,const unsigned char *,unsigned int);
#endif
static unsigned get16(const unsigned char *p){return p[0]|((unsigned)p[1]<<8);}
static unsigned get32(const unsigned char *p){return get16(p)|(get16(p+2)<<16);}
static NSData *xlsxPart(NSData *archive,NSString *name){
    long length=archive.length;if(length<22)return nil;
    const unsigned char *p=archive.bytes;long end=length-22;
    while(end>=0&&end>=length-65557&&get32(p+end)!=0x06054b50)end--;
    if(end<0||end<length-65557)return nil;
    long offset=get32(p+end+16);
    for(unsigned n=0;n<get16(p+end+10);n++){
        if(offset+46>end||get32(p+offset)!=0x02014b50)return nil;
        const unsigned char *dir=p+offset;long fn=get16(dir+28);
        offset+=46+fn+get16(dir+30)+get16(dir+32);
        if(offset>end)return nil;
        NSString *file=[[NSString alloc]initWithData:[NSData dataWithBytes:dir+46 length:fn] encoding:4];
        if(!EQ(file,name))continue;
        unsigned long start=get32(dir+42),packed=get32(dir+20),size=get32(dir+24);
        if(start+30>(unsigned long)end||size>48*1024*1024||get32(p+start)!=0x04034b50||(get16(dir+8)&1))return nil;
        start+=30+get16(p+start+26)+get16(p+start+28);
        if(start+packed>(unsigned long)end)return nil;
        NSData *xml=nil;
        if(get16(dir+10)==0&&packed==size)xml=[NSData dataWithBytes:p+start length:size];
        else if(get16(dir+10)==8){
            NSMutableData *output=[NSMutableData dataWithLength:size];
            z_stream z={0};z.next_in=(unsigned char *)(p+start);z.avail_in=(unsigned int)packed;
            z.next_out=output.mutableBytes;z.avail_out=(unsigned int)size;
            if(inflateInit2_(&z,-15,zlibVersion(),sizeof(z)))return nil;
            int rc=inflate(&z,4);inflateEnd(&z);
            if(rc!=1||z.total_out!=size)return nil;
            xml=output;
        }
        if(!xml||crc32(0,xml.bytes,(unsigned int)size)!=get32(dir+16))return nil;
        return xml;
    }
    return nil;
}
@interface SheetReader:NSObject <NSXMLParserDelegate>{
@public
    NSMutableArray *table,*row,*strings;
    NSMutableString *field;
    NSString *cellType;
    BOOL reading,shared;
    long column;
}
- (NSArray *)read:(NSData *)archive;
@end
@implementation SheetReader
- (BOOL)parsePart:(NSData *)xml{
    if(!xml)return NO;
    NSXMLParser *p=[[NSXMLParser alloc]initWithData:xml];p.delegate=self;p.shouldResolveExternalEntities=NO;return [p parse];
}
- (NSArray *)read:(NSData *)archive{
    table=[NSMutableArray new];strings=[NSMutableArray new];
    NSData *dict=xlsxPart(archive,@"xl/sharedStrings.xml");
    shared=YES;if(dict&&![self parsePart:dict])return nil;
    shared=NO;
    if(![self parsePart:xlsxPart(archive,@"xl/worksheets/sheet1.xml")])return nil;
    return table;
}
- (void)parser:(NSXMLParser *)parser didStartElement:(NSString *)tag namespaceURI:(NSString *)ns qualifiedName:(NSString *)full attributes:(NSDictionary *)attrs{
    if(EQ(tag,@"row")){
        row=[NSMutableArray new];column=0;
        if(table.count>60000)[parser abortParsing];
    }else if(EQ(tag,@"c")||EQ(tag,@"si")){
        field=[NSMutableString string];cellType=attrs[@"t"];
        NSString *reference=attrs[@"r"];long c=0;
        for(NSUInteger i=0;i<reference.length;i++){
            int x=[reference characterAtIndex:i];if(x<'A'||x>'Z')break;
            c=c*26+x-'A'+1;if(c>512){[parser abortParsing];return;}
        }
        if(c)column=c-1;
    }else if(EQ(tag,@"t")||EQ(tag,@"v"))reading=YES;
}
- (void)parser:(NSXMLParser *)p foundCharacters:(NSString *)s{if(reading)[field appendString:s];}
- (void)parser:(NSXMLParser *)p didEndElement:(NSString *)tag namespaceURI:(NSString *)ns qualifiedName:(NSString *)full{
    if(EQ(tag,@"v")||EQ(tag,@"t"))reading=NO;
    if(shared&&EQ(tag,@"si"))[strings addObject:field?:@""];
    if(!shared&&EQ(tag,@"c")){
        if(!row||column<0||column>511||(long)row.count>column){[p abortParsing];return;}
        while((long)row.count<column)[row addObject:@""];
        NSString *v=field?:@"";
        if(EQ(cellType,@"s")){
            if(!v.length||N(v)<0||N(v)>=(long)strings.count){[p abortParsing];return;}
            v=strings[N(v)];
        }

        [row addObject:v];column++;
    }
    if(EQ(tag,@"row")){if(row.count)[table addObject:row];row=nil;}
}
@end
static NSString *quote(NSString *s){
    if([s containsString:@","]||[s containsString:@"\""]||[s containsString:@"\r"]||[s containsString:@"\n"])
        return F(@"\"%@\"",[s stringByReplacingOccurrencesOfString:@"\"" withString:@"\"\""]);
    return s?:@"";
}
static NSArray *csvRead(NSData *raw){
    NSString *s=[[NSString alloc]initWithData:raw encoding:4];if(!s)return nil;
    if(s.length>25000000)return nil;
    NSMutableArray *all=[NSMutableArray new],*row=[NSMutableArray new];
    BOOL inQuotes=NO;NSUInteger start=(s.length&&[s characterAtIndex:0]==0xfeff)?1:0;
    for(NSUInteger i=start;i<=s.length;i++){
        unichar c=i<s.length?[s characterAtIndex:i]:'\n';
        if(c=='"'){inQuotes=!inQuotes;continue;}
        if(inQuotes||(c!=','&&c!='\n'&&c!='\r'))continue;
        NSString *v=piece(s,start,i-start);
        if([v hasPrefix:@"\""]&&[v hasSuffix:@"\""]&&v.length>=2)v=[piece(v,1,v.length-2) stringByReplacingOccurrencesOfString:@"\"\"" withString:@"\""];
        if(row.count>512||all.count>60000)return nil;
        [row addObject:v];start=i+1;
        if(c!=','){
            if(row.count>1||v.length)[all addObject:row];
            row=[NSMutableArray new];
        }
    }
    return inQuotes?nil:all;
}
static NSArray *headers(void){return [@"时间,分类,二级分类,类型,金额,账户1,账户2,备注,账单标记,手续费,优惠券,标签,账单图片" componentsSeparatedByString:@","];}
static NSString *lineFor(NSDictionary *r){
    NSArray *values=@[prefix(r[@"date"],16),r[@"category"],r[@"sub"],r[@"type"],decimal(CENTS(r)+N(r[@"coupon"])),r[@"from"],r[@"to"],r[@"note"],r[@"flag"],N(r[@"fee"])?decimal(N(r[@"fee"])):@"",N(r[@"coupon"])?decimal(N(r[@"coupon"])):@"",r[@"tags"],r[@"image"]];
    NSMutableArray *escaped=[NSMutableArray new];for(NSString *s in values)[escaped addObject:quote(s)];
    return [escaped componentsJoinedByString:@","];
}
static NSString *makeCSV(NSArray *list){
    NSMutableString *s=[NSMutableString string];[s appendFormat:@"\uFEFF%@\r\n",[headers() componentsJoinedByString:@","]];
    for(NSDictionary *r in list)if(!EQ(r[@"type"],@"退款"))[s appendFormat:@"%@\r\n",lineFor(r)];
    return s;
}
#import "Sync.h"
