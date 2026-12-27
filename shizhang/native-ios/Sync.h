#pragma once
// Foundation-only reconciliation. This code is used by both the iPhone and
// the offline regression executable. Never infer identity from a money value.
static NSString *trim(NSString *s){
    return [text(s) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
}
static NSString *normalizeDate(NSString *date){
    NSString *s=[[trim(date) stringByReplacingOccurrencesOfString:@"/" withString:@"-"] stringByReplacingOccurrencesOfString:@"T" withString:@" "];
    // A QianJi export contains local calendar text. Do not reinterpret it as UTC.
    if(s.length==19&&EQ(piece(s,4,1),@"-")&&EQ(piece(s,7,1),@"-")&&EQ(piece(s,10,1),@" ")&&
       EQ(piece(s,13,1),@":")&&EQ(piece(s,16,1),@":")){
        for(int i=0;i<19;i++){
            if(i==4||i==7||i==10||i==13||i==16)continue;
            unichar c=[s characterAtIndex:i];if(c<'0'||c>'9')return nil;
        }
        NSInteger y=N(prefix(s,4)),m=N(piece(s,5,2)),d=N(piece(s,8,2));
        int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
        if((y%4==0&&y%100!=0)||y%400==0)days[1]++;
        if(y<1900||m<1||m>12||d<1||d>days[m-1]||N(piece(s,11,2))>=24||N(piece(s,14,2))>=60||N(piece(s,17,2))>=60)return nil;
        return s;
    }
    if(![s containsString:@"-"])return nil;
    NSUInteger parts=[[s componentsSeparatedByString:@":"] count];
    NSDate *d=[dateFormat(parts==3?@"yyyy-M-d H:mm:ss":parts==2?@"yyyy-M-d H:mm":@"yyyy-M-d") dateFromString:s];
    return d?stamp(d):nil;
}
static NSInteger importMoney(NSString *s,BOOL required){
    s=trim(s);
    if(!s.length)return required?-1:0;
    if([s hasPrefix:@"¥"]||[s hasPrefix:@"￥"])s=trim([s substringFromIndex:1]);
    NSArray *parts=[s componentsSeparatedByString:@"."];
    if(parts.count==2){
        NSString *frac=parts[1];
        if(frac.length>2){
            for(NSUInteger j=2;j<frac.length;j++)if([frac characterAtIndex:j]!='0')return -1;
            s=F(@"%@.%@",parts[0],prefix(frac,2));
        }
    }
    return parseAmount(s);
}
static NSDictionary *readRow(NSDictionary *v,BOOL original,NSArray *cols,NSDictionary *rates,
                             NSDictionary *known,NSMutableArray *missing,NSString **why){
    NSString *date=normalizeDate(v[@"时间"]),*type=trim(v[@"类型"]),*curr=trim(v[@"币种"]);
    if(EQ(type,@"信用卡还款"))type=@"还款";
    if(!date){*why=@"时间无效";return nil;}
    if(![@[@"支出",@"收入",@"转账",@"还款",@"退款",@"报销"] containsObject:type]){*why=@"账单类型无法识别";return nil;}
    NSString *code=fxCurrency(curr);
    if(!code){*why=@"币种无效，请填写三位 ISO 代码";return nil;}
    NSInteger amount=importMoney(v[@"金额"],YES),fee=importMoney(v[@"手续费"],NO),coupon=importMoney(v[@"优惠券"],NO);
    // 原始导出列是实付，模板列含优惠。解析为整数分后才参与运算。
    if(!original)amount-=coupon;
    if(amount<0||amount+coupon<=0||fee<0||coupon<0||fee>amount+coupon){*why=@"金额、手续费或优惠券无效";return nil;}
    NSString *external=trim(v[@"ID"]);
    if(original&&v[@"ID"]&&!external.length){*why=@"原表缺少 ID";return nil;}
    if(external.length&&([external.lowercaseString containsString:@"e+"]||[external.lowercaseString containsString:@"e-"])){
        *why=@"ID 已转为科学计数，请使用原始文件";return nil;
    }
    NSString *flag=trim(v[@"账单标记"]);
    if(EQ(flag,@"nc"))flag=@"不计收支";
    if(EQ(flag,@"nb"))flag=@"不计预算";
    if(EQ(flag,@"nc&nb")||EQ(flag,@"不计收支和预算"))flag=@"不计收支&预算";
    if(![@[@"",@"不计收支",@"不计预算",@"不计收支&预算"] containsObject:flag]){*why=@"未知账单标记";return nil;}
    NSMutableDictionary *extra=[NSMutableDictionary new];
    for(NSString *key in v)if(![cols containsObject:key]&&!EQ(key,@"ID")&&!EQ(key,@"关联账单"))extra[key]=v[key];
    // Source is an immutable copy of every cell, including the original decimal
    // text, blank cells, IDs and all extra columns. Edits never mutate source.
    NSDictionary *base=@{@"id":external.length?external:[[NSUUID UUID] UUIDString],@"external":@(external.length>0?YES:NO),
        @"source":[v copy],@"extra":extra,@"origin":@"qianji",@"amount":@(amount),@"coupon":@(coupon),@"fee":@(fee),
        @"date":date,@"type":type,@"category":text(v[@"分类"]),@"sub":text(v[@"二级分类"]),@"from":text(v[@"账户1"]),
        @"to":text(v[@"账户2"]),@"flag":flag,@"ref":trim(v[@"关联账单"]),@"note":text(v[@"备注"]),
        @"tags":text(v[@"标签"]),@"image":text(v[@"账单图片"])};
    if(EQ(code,@"CNY"))return base;
    NSString *rate=trim(v[@"汇率"]);
    NSDictionary *locked=known[external],*quote=nil;
    if(rate.length){
        quote=fxParse(rate,date);
        if(!quote){*why=@"汇率无效，请填每单位外币对应的人民币金额";return nil;}
    }else if(EQ(locked[@"currency"],code))quote=locked[@"fxRate"];
    else quote=fxFallback(rates,code,nil);
    if(!quote){
        if(![missing containsObject:code])[missing addObject:code];
        *why=F(@"%@ 缺少汇率，请补充后再导入",code);return nil;
    }
    NSDictionary *row=fxPreparedRow(base,amount,code,quote);
    if(!row||N(row[@"fee"])>CENTS(row)+N(row[@"coupon"])){
        *why=@"外币折算金额超出范围，请核对汇率和手续费";return nil;
    }
    return row;
}
static BOOL sameTransaction(NSDictionary *a,NSDictionary *b){
    if(!a||!b)return NO;
    for(NSString *key in @[@"date",@"type",@"amount",@"category",@"sub",@"from",@"to",@"flag",@"ref",@"note",@"tags",@"image",@"fee",@"coupon"])
        if(![a[key] isEqual:b[key]])return NO;
    if(a[@"fxRate"]||b[@"fxRate"]){
        if(!EQ(a[@"currency"],b[@"currency"])||!EQ(fxText(a[@"fxRate"]),fxText(b[@"fxRate"])))return NO;
        for(NSString *field in @[@"originalAmount",@"originalFee",@"originalCoupon"])if(N(a[field])!=N(b[field]))return NO;
    }
    NSDictionary *extra=a[@"extra"];
    for(NSString *key in b[@"extra"])if(![text(extra[key]) isEqual:text(b[@"extra"][key])])return NO;
    return YES;
}
static NSString *identityWithoutID(NSDictionary *r,BOOL original){
    if(original&&r[@"fxRate"]){
        NSMutableDictionary *source=[r mutableCopy];
        source[@"amount"]=r[@"originalAmount"];source[@"fee"]=r[@"originalFee"]?:@0;source[@"coupon"]=r[@"originalCoupon"]?:@0;
        return F(@"%@|%@|%@|%@",r[@"currency"],r[@"date"],r[@"ref"],lineFor(source));
    }
    NSString *row=lineFor(r);
    return original?F(@"%@|%@|%@",r[@"date"],r[@"ref"],row):row;
}
static void logIssue(NSMutableArray *issues,NSUInteger line,NSString *reason){
    if(issues.count<12)[issues addObject:F(@"第 %lu 行 · %@",(unsigned long)line,reason)];
}
static NSDictionary *previewTransactions(NSArray *matrix,NSArray *prior,NSArray *trash,NSDictionary *rates,NSDictionary *versions){
    NSMutableArray *missing=[NSMutableArray new];
    NSArray *head=nil,*cols=headers();
    BOOL original=NO,identified=NO;
    NSInteger errors=0,repeat=0,broken=0,dupeLines=0,total=0,hydrate=0;
    NSInteger skipped=0,related=0;
    NSMutableArray *fresh=[NSMutableArray new],*incoming=[NSMutableArray new],*issues=[NSMutableArray new];
    NSMutableArray *updates=[NSMutableArray new],*conflicts=[NSMutableArray new],*matches=[NSMutableArray new];
    NSMutableDictionary *known=[NSMutableDictionary new],*existing=[NSMutableDictionary new],*inFile=[NSMutableDictionary new];
    NSMutableDictionary *sourceLine=[NSMutableDictionary new],*byID=[NSMutableDictionary new];
    NSMutableDictionary *retired=[NSMutableDictionary new],*deletedCopies=[NSMutableDictionary new];
    NSUInteger line=0;
    for(NSArray *row in matrix){
        line++;
        if(!head){
            if(line>64)return nil;
            NSMutableArray *fields=[NSMutableArray new];
            for(NSString *v in row)[fields addObject:[trim(v) stringByReplacingOccurrencesOfString:@"\uFEFF" withString:@""]];
            if([fields containsObject:@"时间"]&&[fields containsObject:@"金额"]&&[fields containsObject:@"类型"]){
                NSMutableDictionary *unique=[NSMutableDictionary new];
                for(NSString *k in fields){
                    if(k.length&&unique[k])return nil;
                    if(k.length)unique[k]=@1;
                }
                head=fields;
                identified=[head containsObject:@"ID"];
                original=identified||[head containsObject:@"账本"]||[head containsObject:@"币种"]||[head containsObject:@"记账者"]||[head containsObject:@"关联账单"];
                // The import worker owns only this immutable snapshot. Both
                // identities of a previously linked return stay reserved.
                // A purged row still owns its external ID. Otherwise importing
                // a stale original could implicitly create a restore event.
                for(NSString *uid in versions)if(versions[uid][@"deletedAt"])retired[uid]=@YES;
                for(NSDictionary *r in trash){
                    retired[r[@"id"]]=@YES;
                    if(text(r[@"localID"]).length)retired[r[@"localID"]]=@YES;
                    if(!identified)addCount(deletedCopies,identityWithoutID(r,original),1);
                }
                for(NSDictionary *r in prior){
                    known[r[@"id"]]=r;
                    if(!identified){
                        NSString *k=identityWithoutID(r,original);
                        NSMutableArray *pool=existing[k];if(!pool){pool=[NSMutableArray new];existing[k]=pool;}
                        [pool addObject:r];
                    }
                }
            }
            continue;
        }
        @autoreleasepool {
            BOOL any=NO,bad=NO;
            for(NSUInteger i=0;i<row.count;i++)if(text(row[i]).length){any=YES;if(i>=head.count||!text(head[i]).length)bad=YES;}
            if(!any)continue;
            total++;
            NSMutableDictionary *fields=[NSMutableDictionary new];
            for(NSUInteger i=0;i<head.count;i++)if(text(head[i]).length)fields[head[i]]=i<row.count?row[i]:@"";
            if(retired.count){
                if(identified&&retired[trim(fields[@"ID"])]){skipped++;continue;}
                if(retired[trim(fields[@"关联账单"])]){skipped++;related++;continue;}
            }
            if(bad){errors++;logIssue(issues,line,@"存在无表头的值");continue;}
            NSString *why=nil;
            NSDictionary *r=readRow(fields,original,cols,rates,known,missing,&why);
            if(!r){errors++;logIssue(issues,line,why?:@"格式无效");continue;}
            NSString *identifier=r[@"id"];
            if(inFile[identifier]){
                if(sameTransaction(inFile[identifier],r)){dupeLines++;repeat++;}
                else{errors++;logIssue(issues,line,@"同一 ID 在文件内出现不同内容");}
                continue;
            }
            if(!identified){
                NSString *identity=identityWithoutID(r,original);
                NSMutableArray *pool=existing[identity];
                if(pool.count){
                    NSDictionary *priorRow=pool.lastObject;[pool removeObjectAtIndex:pool.count-1];
                    identifier=priorRow[@"id"];
                    NSMutableDictionary *copy=[r mutableCopy];copy[@"id"]=identifier;
                    r=priorRow[@"fxRate"]&&original?priorRow:copy;
                }else if(N(deletedCopies[identity])>0){
                    // Consume live copies first, then exactly one deleted copy.
                    // An additional identical purchase remains a genuine insert.
                    addCount(deletedCopies,identity,-1);skipped++;continue;
                }
            }
            [incoming addObject:r];inFile[identifier]=r;sourceLine[identifier]=@(line);
            NSDictionary *old=known[identifier];
            if(!old){[fresh addObject:r];continue;}
            if(!identified||sameTransaction(old,r)){
                if(identified&&EQ(old[@"origin"],@"qianji")&&!old[@"source"])hydrate++;
                [matches addObject:r];repeat++;continue;
            }
            byID[identifier]=old;
            if([old[@"edited"] boolValue]||!EQ(old[@"origin"],@"qianji"))[conflicts addObject:r];
            else [updates addObject:r];
        }
    }
    if(!head||!total)return nil;
    for(NSDictionary *r in incoming){
        NSString *ref=r[@"ref"];if(!ref.length)continue;
        NSDictionary *parent=inFile[ref]?:known[ref];
        if(!parent||(EQ(r[@"type"],@"退款")&&!EQ(parent[@"type"],@"支出"))){
            broken++;logIssue(issues,N(sourceLine[r[@"id"]]),@"找不到关联原账单，请导入包含原单的完整文件");
        }
    }
    // Only propose a link when the user has marked the local row as sent,
    // the entire template is identical and the match is 1:1 in both sets.
    // The user must opt into linking. Two distinct source IDs are never fused.
    NSMutableArray *candidates=[NSMutableArray new];
    if(identified&&fresh.count){
        NSMutableDictionary *sent=[NSMutableDictionary new],*frequency=[NSMutableDictionary new];
        for(NSDictionary *r in prior){
            if(r[@"fxRate"]||!r[@"sent"]||!EQ(r[@"origin"],@"local")||[r[@"external"] boolValue]||
               [r[@"edited"] boolValue]||inFile[r[@"id"]]||EQ(r[@"type"],@"退款"))continue;
            NSString *key=lineFor(r);
            if(sent[key])sent[key]=@NO;else sent[key]=r;
        }
        if(sent.count){
            for(NSDictionary *r in fresh)addCount(frequency,lineFor(r),1);
            for(NSDictionary *r in fresh){
                if(r[@"fxRate"])continue;
                NSString *key=lineFor(r);
                NSDictionary *old=sent[key];
                if(N(frequency[key])==1&&[old isKindOfClass:[NSDictionary class]]){
                    [candidates addObject:r];byID[r[@"id"]]=old;
                }
            }
        }
    }
    // Never remove a local row just because it was outside this export's date range.
    return @{@"missingFX":missing,@"rows":fresh,@"incoming":incoming,@"updates":updates,@"conflicts":conflicts,
        @"matches":matches,@"old":byID,@"issues":issues,@"header":head,@"original":@(original),
        @"identified":@(identified),@"total":@(total-skipped),@"repeat":@(repeat),@"errors":@(errors),
        @"trashSkipped":@(skipped),@"relatedSkipped":@(related),
        @"candidates":candidates,@"duplicateLines":@(dupeLines),@"broken":@(broken),@"hydrate":@(hydrate)};
}
static NSDictionary *previewTable(NSArray *matrix,NSArray *prior){
    return previewTransactions(matrix,prior,nil,nil,nil);
}
static NSDictionary *previewForBook(NSArray *matrix,NSDictionary *snapshot){
    return previewTransactions(matrix,snapshot[@"rows"],snapshot[@"trash"],snapshot[@"fxRates"],snapshot[@"syncVersions"]);
}
static NSDictionary *planLinkingConfirmedReturns(NSDictionary *original){
    if(![original[@"candidates"] count])return original;
    NSMutableDictionary *plan=[original mutableCopy];
    NSMutableDictionary *links=[NSMutableDictionary new],*moved=[NSMutableDictionary new];
    for(NSDictionary *r in original[@"candidates"]){
        NSDictionary *local=original[@"old"][r[@"id"]];
        NSMutableDictionary *linked=[r mutableCopy];
        linked[@"localID"]=local[@"id"];linked[@"localTime"]=local[@"date"];
        linked[@"origin"]=@"local";linked[@"sent"]=local[@"sent"];
        for(NSString *k in @[@"savingsFlow",@"statementID",@"accountUse",@"receiptPhotos"])if(local[k])linked[k]=local[k];
        links[local[@"id"]]=linked;moved[r[@"id"]]=@YES;
    }
    NSMutableArray *fresh=[NSMutableArray new];
    for(NSDictionary *r in original[@"rows"])if(!moved[r[@"id"]])[fresh addObject:r];
    plan[@"rows"]=fresh;plan[@"links"]=links;
    return plan;
}
static BOOL canSync(NSDictionary *plan){
    return plan&&N(plan[@"errors"])==0&&N(plan[@"broken"])==0&&N(plan[@"total"])>0;
}
static NSInteger updateCount(NSDictionary *plan,BOOL changed,BOOL overwrite){
    return (changed?(NSInteger)[plan[@"updates"] count]:0)+(overwrite?(NSInteger)[plan[@"conflicts"] count]:0);
}
static NSDictionary *followLinkedParent(NSDictionary *row,NSDictionary *links){
    if(!links||!text(row[@"ref"]).length)return row;
    NSString *next=links[row[@"ref"]][@"id"];
    if(!next.length)return row;
    NSMutableDictionary *copy=[row mutableCopy];copy[@"ref"]=next;
    return [copy copy];
}
// A same-ID update can revise a repayment without losing its local identity.
// Never infer a new link from the amount, recipient or date of an import.
static BOOL keepPaymentLink(NSDictionary *old,NSDictionary *incoming,NSDictionary *wallet){
    NSString *uid=text(old[@"statementID"]),*key=text(old[@"to"]);
    if(!uid.length||!key.length||!EQ(old[@"type"],@"还款")||!EQ(incoming[@"type"],@"还款")||
       !EQ(key,incoming[@"to"]))return NO;
    NSString *day=prefix(incoming[@"date"],10);
    if(EQ(day,prefix(old[@"date"],10)))return YES;
    // Automatic periods are recomputed from the posting date. Only the
    // same explicitly confirmed manual period can carry across dates.
    if([uid hasPrefix:@"auto:"])return NO;
    NSDictionary *spec=wallet[key];
    NSDictionary *bill=[spec isKindOfClass:[NSDictionary class]]?spec[@"statement"]:nil;
    if(![bill isKindOfClass:[NSDictionary class]]||!EQ(uid,text(bill[@"id"]))||
       !validWalletDay(bill[@"since"])||[day compare:bill[@"since"]]<0)return NO;
    return !N(bill[@"automatic"])||[day compare:text(bill[@"automaticSince"])]<=0;
}
static NSArray *combineRowsWithWallet(NSDictionary *plan,NSArray *prior,NSDictionary *wallet,BOOL changed,BOOL overwrite){
    if(!canSync(plan))return nil;
    NSMutableDictionary *replace=[NSMutableDictionary new];
    if(changed)for(NSDictionary *r in plan[@"updates"])replace[r[@"id"]]=r;
    if(overwrite)for(NSDictionary *r in plan[@"conflicts"])replace[r[@"id"]]=r;
    // Recover the original strings for earlier builds that only retained parsed values.
    if([plan[@"identified"] boolValue])for(NSDictionary *r in plan[@"matches"])replace[r[@"id"]]=r;
    NSDictionary *links=plan[@"links"];
    NSMutableArray *rows=[NSMutableArray new];
    for(NSDictionary *r in plan[@"rows"])[rows addObject:followLinkedParent(r,links)];
    for(NSDictionary *r in prior){
        NSDictionary *linked=links[r[@"id"]];
        if(linked){[rows addObject:followLinkedParent(linked,links)];continue;}
        NSDictionary *incoming=replace[r[@"id"]];
        NSDictionary *value=r;
        if(incoming&&sameTransaction(r,incoming)){
            if(!r[@"source"]&&EQ(r[@"origin"],@"qianji")){
                NSMutableDictionary *copy=[r mutableCopy];copy[@"source"]=incoming[@"source"];value=copy;
            }
        }else if(incoming&&(r[@"receiptPhotos"]||r[@"localID"]||r[@"statementID"])){
            NSMutableDictionary *copy=[incoming mutableCopy];
            for(NSString *key in @[@"receiptPhotos",@"localID",@"localTime"])if(r[key])copy[key]=r[key];
            if(keepPaymentLink(r,incoming,wallet))copy[@"statementID"]=r[@"statementID"];
            value=[copy copy];
        }else if(incoming)value=incoming;
        [rows addObject:followLinkedParent(value,links)];
    }
    return sortedRows(rows);
}
static NSArray *combineRows(NSDictionary *plan,NSArray *prior,BOOL changed,BOOL overwrite){
    return combineRowsWithWallet(plan,prior,nil,changed,overwrite);
}
static BOOL reconciles(NSDictionary *plan,NSArray *merged,NSInteger priorCount,BOOL changed,BOOL overwrite){
    if(!canSync(plan)||merged.count!=(NSUInteger)priorCount+[plan[@"rows"] count])return NO;
    NSMutableDictionary *actual=[NSMutableDictionary new];
    for(NSDictionary *r in merged){
        if(actual[r[@"id"]])return NO;
        actual[r[@"id"]]=r;
    }
    for(NSString *localID in plan[@"links"]){
        NSDictionary *link=plan[@"links"][localID];
        if(actual[localID]||![actual[link[@"id"]] isEqual:followLinkedParent(link,plan[@"links"])])return NO;
    }
    for(NSString *group in @[@"rows",@"updates",@"conflicts",@"matches"]){
        if((EQ(group,@"updates")&&!changed)||(EQ(group,@"conflicts")&&!overwrite))continue;
        for(NSDictionary *r in plan[group]){
            NSDictionary *found=actual[r[@"id"]];
            if(!found)return NO;
            if(EQ(group,@"matches")&&![plan[@"identified"] boolValue]){
                if(!EQ(lineFor(found),lineFor(r)))return NO;
            }else if(!sameTransaction(found,followLinkedParent(r,plan[@"links"])))return NO;
        }
    }
    for(NSDictionary *r in merged){
        if(!r[@"ref"]||!text(r[@"ref"]).length||!EQ(r[@"type"],@"退款"))continue;
        NSDictionary *parent=actual[r[@"ref"]];
        if(parent&&!EQ(parent[@"type"],@"支出"))return NO;
    }
    return YES;
}


static NSDictionary *mergePatch(NSDictionary *plan,NSDictionary *snapshot,NSString *file,BOOL changed,BOOL overwrite){
    NSArray *prior=snapshot[@"rows"];
    NSArray *merged=combineRowsWithWallet(plan,prior,snapshot[@"wallet"],changed,overwrite);
    if(!merged||!reconciles(plan,merged,prior.count,changed,overwrite))return nil;
    NSUInteger fresh=[(NSArray *)plan[@"rows"] count];
    NSInteger updates=updateCount(plan,changed,overwrite);
    NSDictionary *h=@{@"name":file?:@"钱迹账单",@"date":stamp([NSDate date]),@"count":@(fresh),@"updates":@(updates),@"paired":@([(NSDictionary *)plan[@"links"] count]),
        @"matched":plan[@"repeat"],@"total":plan[@"total"],@"fields":@([(NSArray *)plan[@"header"] count]),
        @"preserved":@(updateCount(plan,YES,YES)-updates),@"hydrate":plan[@"hydrate"],
        @"revision":@(N(snapshot[@"revision"])+1)};
    NSMutableDictionary *patch=[@{@"rows":merged,@"history":[snapshot[@"history"] arrayByAddingObject:h]} mutableCopy];
    if([plan[@"links"] count]&&[snapshot[@"trash"] count]){
        // Returning a sent parent to its external ID must also preserve a
        // refund waiting in the recycle bin. Keep its source cells intact.
        NSArray *trash=snapshot[@"trash"];
        NSMutableArray *updated=nil;
        for(NSUInteger i=0;i<trash.count;i++){
            NSDictionary *row=followLinkedParent(trash[i],plan[@"links"]);
            if(row==trash[i])continue;
            if(!updated)updated=[trash mutableCopy];
            updated[i]=row;
        }
        if(updated)patch[@"trash"]=[updated copy];
    }
    return patch;
}
