#pragma once
#import "ReportData.h"
#import "ReportShape.h"

static void rzArc(UIBezierPath *path,RZRibbon s,double a,double b,double edge,BOOL clockwise){
    if(!s.radius||s.bend<.002){
        [path addLineToPoint:rzAt(s,b,edge)];return;
    }
    [path addArcWithCenter:(CGPoint){s.x,s.y} radius:s.fit*(s.radius+edge)
                startAngle:rzAngle(s,a)-circle*.25 endAngle:rzAngle(s,b)-circle*.25 clockwise:clockwise];
}
static UIBezierPath *rzSector(RZRibbon s,double u,double v,double expansion,double scale){
    double t=s.progress,lift=6.8*scale*expansion*(1-t);
    double outer=s.edge+lift,inner=-s.edge-lift*.18;
    // The shrinking seam must not change which two corners are rounded.
    BOOL first=u<.000001,last=v>.999999;
    double gap=lo(.016/circle*(1-t),.15*(v-u))*rzSeamScale(s,v-u);u+=gap;v-=gap;
    double outRate=s.length+outer*s.bend,inRate=s.length+inner*s.bend;
    double limit=lo((v-u)*inRate/2.5,s.edge);
    double a=lo(limit,interpolate(6*scale,first?4:0,t));
    double b=lo(limit,interpolate(6*scale,last?9:0,t));
    UIBezierPath *p=[UIBezierPath bezierPath];
    [p moveToPoint:rzAt(s,u,outer-a)];
    [p addQuadCurveToPoint:rzAt(s,u+a/outRate,outer) controlPoint:rzAt(s,u,outer)];
    rzArc(p,s,u+a/outRate,v-b/outRate,outer,YES);
    [p addQuadCurveToPoint:rzAt(s,v,outer-b) controlPoint:rzAt(s,v,outer)];
    [p addLineToPoint:rzAt(s,v,inner+b)];
    [p addQuadCurveToPoint:rzAt(s,v-b/inRate,inner) controlPoint:rzAt(s,v,inner)];
    rzArc(p,s,v-b/inRate,u+a/inRate,inner,NO);
    [p addQuadCurveToPoint:rzAt(s,u,inner+b) controlPoint:rzAt(s,u,inner)];
    [p closePath];return p;
}
static NSString *shortBar(NSInteger value,BOOL compact){
    if(Hidden)return @"•••";
    if(!value)return @"—";
    if(fabs((double)value)>=1.e10)return F(@"%.1f亿",value/1.e10);
    if(fabs((double)value)>=1000000)return F(@"%.1f万",value/1000000.);
    if(compact&&fabs((double)value)>=10000)return F(@"%.0f",value/100.);
    if(compact&&fabs((double)value)>=1000&&value%100)return F(@"%.1f",value/100.);
    return value%100?decimal(value):F(@"%ld",(long)(value/100));
}
@interface RZSlice:NSObject{
 @public NSString *key;
 UIColor *ink;
 UIImageView *icon;
 double weight,lift,opacity,w0,w1,l0,l1,o0,o1,from,to,column;
}
@end
@implementation RZSlice @end
@interface RZGraph:UIView{
 @public NSArray *data,*dates,*parts,*summaryLabels;
 NSInteger active,yearMonth;
 BOOL income,annual;
 NSDictionary *selection;
 NSString *highlight;
 UIButton *clear;
 @private
 RZChartMotion motion;
 NSArray *pieces,*rings,*stackSource,*allBars,*columns;
 NSDictionary *barColors;
 RZReportBar *destination;
 NSInteger columnCount;
 RZChartPose pose;
 RZRibbon band;
 double aim,updatedAt,focusBegan,focusDuration,rise[RZChartMonths];
 RZBarScale scale;
 RZBarFrame frames[RZChartMonths],oldFrames[RZChartMonths],targets[RZChartMonths];
 double zero,oldZero;
 CADisplayLink *timer;
 RZRollingAmount *price;
 UILabel *centerLabel,*countLabel,*months[RZChartMonths],*values[RZChartMonths],*trendTitle,*trendNote;
 UIView *readout;
 UIBezierPath *track,*ticks,*guides;
 BOOL configured;
}
- (void)retarget:(NSString *)key duration:(double)time;
- (void)switchGraph:(BOOL)bars;
- (void)finishAnimations;
- (void)selectYearMonth:(NSInteger)month;
- (BOOL)switching;
@end
@implementation RZGraph
- (void)prepare{
   double w=W(self),h=H(self),d=h*.51;
   readout=block(self,box((w-d)*.5,(h-d)*.5,d,d),alpha(ORANGE,.045),d/2);
   readout.layer.cornerCurve=@"circular";readout.layer.borderColor=alpha(ORANGE,.10).CGColor;readout.layer.borderWidth=.75;
   readout.userInteractionEnabled=NO;
   centerLabel=label(readout,box(d*.07,d*.5-43,d*.86,22),@"",14,.28,MUTED,1);
   price=rollingAmount(readout,box(d*.025,d*.5-21,d*.95,42),lo(26,d*.185),INK,1);
   countLabel=label(readout,box(d*.06,d*.5+20,d*.88,22),@"",13,.12,MUTED,1);
   columnCount=annual?RZChartMonths:RZRecentMonths;
   trendTitle=label(self,box(3,6,w*.32,26),@"",16,.4,INK,0);
   trendNote=amountLabel(self,box(w*.32+9,6,w*.68-12,26),@"",14,RZMedium,MUTED,2);
   for(long j=0;j<columnCount;j++){
       months[j]=label(self,box(0,0,w/columnCount-2,24),@"",annual?(w<335?10:12):13,.32,MUTED,1);
       values[j]=amountLabel(self,box(0,0,w/columnCount-2,21),@"",annual?11:12,.25,MUTED,1);
       roundView(months[j],8);
   }
}
- (double)xForColumn:(long)index{return scale.pitch*(index+.5);}
- (NSInteger)cursor{return annual?yearMonth:active;}
- (void)updateReadout{
    NSInteger cursor=[self cursor];
    RZReportBar *bar=columns[cursor];
    NSString *date=annual?F(@"%ld月",(long)cursor+1):F(@"%@年%ld月",prefix(dates[cursor],4),(long)N(piece(dates[cursor],5,2)));
    trendTitle.text=annual?F(@"%@年",dates[0]):@"近六个月";
    NSString *name=highlight?reportTitle(highlight,income):income?@"收入":@"支出";
    trendNote.text=F(@"%@ · %@  %@",date,name,money(bar->amount));
    for(NSInteger i=0;i<columnCount;i++){
        months[i].textColor=values[i].textColor=i==cursor?ORANGE:MUTED;
        months[i].backgroundColor=i==cursor?selectionTint():CLEAR;
    }
    self.accessibilityLabel=aim==1?F(@"%@，%@",trendTitle.text,trendNote.text):
        F(@"%@，%@，%@",centerLabel.text,price.accessibilityLabel,countLabel.text);
}
- (void)selectYearMonth:(NSInteger)month{
    if(!annual||month<0||month>=columnCount)return;
    yearMonth=month;[self updateReadout];[self layoutGraph];
}
- (void)layoutGraph{
    double h=H(self),zoom=h/280,t=motion.position;
    NSInteger cursor=[self cursor];
    RZBarFrame main=frames[cursor];
    BOOL empty=parts.count==0;
    pose=rzChartPose(t,empty);
    band=rzProject(W(self),h,[self xForColumn:cursor],RZPlotTop+main.y+main.height*.5,
                   scale.width,main.height,pose.unroll);
    readout.alpha=pose.dial;readout.transform=transform(0,.90+.1*pose.dial,0,0);
    clear.alpha=highlight?pose.dial:0;
    trendTitle.alpha=trendNote.alpha=pose.title;
    for(long j=0;j<columnCount;j++){
        double x=[self xForColumn:j];
        rise[j]=rzColumnRise(t,j-cursor,(int)columnCount,empty,band,x,scale.width);
        double visible=pose.labels*phaseRZ(rise[j],.55,1);
        months[j].center=(CGPoint){x,h-18+3*(1-visible)};
        values[j].center=(CGPoint){x,RZPlotTop+frames[j].y-16+4*(1-visible)};
        months[j].alpha=values[j].alpha=visible;
    }
    // Match the two partitions by stable category key. A yearly slice
    // shrinks or grows into its actual share of the selected month as the
    // ribbon unrolls. Reversing uses the exact same geometry.
    double blend=parts.count&&destination->keys.count?phaseRZ(pose.unroll,.12,.98):0;
    double sumV=0,pos=0;
    for(RZSlice *p in pieces)sumV+=p->weight;
    for(RZSlice *p in pieces){
        double span=interpolate(sumV>0?p->weight/sumV:0,p->column,blend);
        p->from=pos;p->to=pos+span;pos+=span;
        if(pose.icons>0)p->icon.center=rzAt(band,(p->from+p->to)*.5,p->lift*3.4*zoom*(1-pose.unroll));
        double room=span*circle*102;
        p->icon.alpha=phaseRZ(room,13,18)*p->opacity*pose.icons;
        if(p->icon.alpha>0)p->icon.transform=transform(0,lo(1,room/24)*(1+.11*p->lift),0,0);
    }
    [self setNeedsDisplay];
}
- (void)updatePieces:(NSArray *)groups total:(double)total{
    RZReportBar *bar=columns[[self cursor]];
    if(groups==parts&&destination==bar)return;
    parts=groups;destination=bar;
    NSMutableArray *next=pieces?[pieces mutableCopy]:[NSMutableArray new];
    NSMutableDictionary *byName=[NSMutableDictionary new];
    for(RZSlice *p in next){p->w1=0;byName[p->key]=p;}
    // A group may have a positive month but zero for the year after a
    // later refund. Such a group participates only at the column end.
    NSMutableArray *names=[NSMutableArray new];
    for(NSDictionary *g in parts)[names addObject:g[@"name"]];
    [names addObjectsFromArray:bar->keys];
    for(NSString *name in names){
        RZSlice *p=byName[name];
        if(!p){
            p=[RZSlice new];p->key=name;p->ink=barColors[name];
            NSString *mark=RZLibrary[@"marks"][standardLabel(name)];
            UIImage *im=mark?[UIImage imageNamed:F(@"rz-%@",mark)]:nil;
            if(!im)im=symbol(iconName(name),17);
            double side=H(self)*.07;
            p->icon=picture(self,box(0,0,side,side),[im imageWithTintColor:WHITE renderingMode:1],0);
            [next addObject:p];byName[name]=p;
        }
    }
    for(NSDictionary *g in parts){
        RZSlice *p=byName[g[@"name"]];p->w1=N(g[@"v"])/hi(1,total);
    }
    for(RZSlice *p in next)p->column=barShare(bar,p->key);
    pieces=[next sortedArrayUsingComparator:^NSComparisonResult(RZSlice *a,RZSlice *b){
        return compareDialKeys(a->key,b->key);
    }];
}
- (void)retarget:(NSString *)key duration:(double)time{
    if(!readout)[self prepare];
    highlight=key;
    if(stackSource!=data){
        NSMutableArray *base=[NSMutableArray new];NSMutableDictionary *colors=[NSMutableDictionary new];
        for(NSDictionary *summary in data){
            [base addObject:reportSlices(summary)];
            for(NSString *name in summary[@"ranking"])if(!colors[name])colors[name]=rgb(dialInk(name));
        }
        barColors=colors;
        rings=base;allBars=reportBars(data,annual,nil);stackSource=data;
    }
    columns=key?reportBars(data,annual,key):allBars;
    NSDictionary *current=data[active];
    double total=N(current[@"total"]);
    [self updatePieces:rings[active] total:total];
    selection=reportSection(current,key);
    NSDictionary *pick=selection;
    for(RZSlice *p in pieces){
        p->l1=p->w1>0&&EQ(p->key,key)?1:0;
        // A narrow slice still needs contrast when a neighbour is selected.
        double dim=p->w1<.02?.60:.38;
        p->o1=p->w1<=0?0:(!key||p->l1?1:dim);
        p->w0=configured?p->weight:p->w1;p->l0=p->lift;p->o0=configured?p->opacity:p->o1;
    }
    NSInteger read1=pick?N(pick[@"v"]):N(current[@"net"]);
    [price moveTo:read1];
    for(RZRollingAmount *item in summaryLabels)[item resume];
    NSString *title=pick?reportTitle(key,income):annual?(income?@"全年收入":@"全年支出"):(income?@"本月收入":@"本月支出");
    NSUInteger n=[(NSArray *)(pick?pick[@"rows"]:current[@"included"]) count];
    centerLabel.text=title;centerLabel.textColor=pick?INK:MUTED;
    price.textColor=receiptTint(income);
    countLabel.text=pick&&read1>0?F(@"%.1f%% · %lu 笔 ›",100*read1/hi(1,total),n):n?F(@"共 %lu 笔 ›",n):@"暂无记录";
    double high=0,low=0;
    for(RZReportBar *bar in columns){high=hi(high,bar->amount);low=lo(low,bar->amount);}
    scale=reportScale(W(self),H(self)-RZPlotTop-RZPlotBottom,(int)columnCount,low,high);
    oldZero=configured?zero:scale.zero;
    for(long j=0;j<columnCount;j++){
        RZReportBar *bar=columns[j];
        targets[j]=reportBarFrame(scale,bar->amount);
        oldFrames[j]=configured?frames[j]:targets[j];
        months[j].text=F(@"%ld月",annual?j+1:(long)N(piece(dates[j],5,2)));
        rollAmount(values[j],shortBar(bar->amount,annual),targets[j].y<=oldFrames[j].y);
    }
    [self updateReadout];
    configured=YES;focusDuration=easeOn()?time:0;focusBegan=CACurrentMediaTime();
    [self runAnimation];
}
- (void)drawRect:(CGRect)rect{
    double w=W(self),h=H(self),zoom=h/280;
    double u=pose.unroll,dial=pose.dial,bars=pose.guides;
    double bw=scale.width,floorY=h-RZPlotBottom;
    // The chart is recreated when the viewport width changes. Keep the
    // invariant paths for its entire lifetime, including a reversed morph.
    if(!track){
        double r=102*zoom;
        track=[UIBezierPath bezierPathWithOvalInRect:box(w*.5-r,h*.5-r,r*2,r*2)];
        track.lineWidth=44*zoom;
        ticks=[UIBezierPath bezierPath];
        for(int i=0;i<96;i++){
            double a=i*circle/96;
            [ticks moveToPoint:(CGPoint){w*.5+130*zoom*sin(a),h*.5-130*zoom*cos(a)}];
            [ticks addLineToPoint:(CGPoint){w*.5+133*zoom*sin(a),h*.5-133*zoom*cos(a)}];
        }
        ticks.lineWidth=1.45*zoom;
        guides=[UIBezierPath bezierPath];guides.lineWidth=.65;
        for(long i=0;i<=4;i++){
            double y=floorY-i*scale.height*.25;
            [guides moveToPoint:(CGPoint){3,y}];[guides addLineToPoint:(CGPoint){w-3,y}];
        }
    }
    if(dial>0){
        [alpha(MUTED,(parts.count?.035:.14)*dial) setStroke];[track stroke];
        [alpha(MUTED,.34*dial) setStroke];[ticks stroke];
    }
    if(bars>0){
        [alpha(MUTED,.18*bars) setStroke];[guides stroke];
        if(zero<scale.height-.5){
            UIBezierPath *line=[UIBezierPath bezierPath];
            [line moveToPoint:(CGPoint){3,RZPlotTop+zero}];[line addLineToPoint:(CGPoint){w-3,RZPlotTop+zero}];
            [alpha(MUTED,.45*bars) setStroke];line.lineWidth=1;[line stroke];
        }
    }
    NSInteger cursor=[self cursor];
    for(long j=0;j<columnCount;j++){
        BOOL main=j==cursor;
        RZReportBar *column=columns[j];
        if(main&&parts.count&&u<1&&column->keys.count)continue;
        double a=rise[j];
        if(main&&parts.count&&!column->keys.count)a*=phaseRZ(u,.90,1);
        double bh=frames[j].height*a;
        if(a<=0||bh<.1)continue;
        double x=[self xForColumn:j],y=RZPlotTop+frames[j].y;
        if(column->amount>=0)y+=frames[j].height-bh;
        RZRibbon bar=rzFlat(x,y+bh*.5,bw,bh);
        double pos=0;
        if(!column->keys.count){
            [alpha(MUTED,a*(main?.65:.24)) setFill];
            [[UIBezierPath bezierPathWithRoundedRect:box(x-bw*.5,y,bw,bh) cornerRadius:lo(7,bh*.5)] fill];
        }
        for(NSString *key in column->keys){
            double end=pos+barShare(column,key);
            UIBezierPath *p=rzSector(bar,pos,end,0,zoom);
            [alpha(barColors[key],a*(main?1:.53)) setFill];[p fill];
            double seam=rzSeamScale(bar,end-pos);
            if(seam>0){[alpha(WHITE,.32*a*seam) setStroke];p.lineWidth=.35;[p stroke];}
            pos=end;
        }
    }
    if(u>=1||(!parts.count&&u>0))return;
    double blend=phaseRZ(u,.12,.98);
    for(RZSlice *p in pieces){
        if(p->to<=p->from)continue;
        double opacity=interpolate(p->opacity,p->column>0?1:0,blend);
        if(!destination->keys.count)opacity=p->opacity*(1-phaseRZ(u,.90,1));
        if(opacity<=0)continue;
        RZRibbon depth=band;depth.y+=2.4*(1-u)*zoom;
        [alpha(p->ink,.72*(1-u)*opacity) setFill];
        [rzSector(depth,p->from,p->to,p->lift,zoom) fill];
        UIBezierPath *path=rzSector(band,p->from,p->to,p->lift,zoom);
        [alpha(p->ink,opacity) setFill];[path fill];
        double seam=rzSeamScale(band,p->to-p->from);
        if(seam>0){
            [alpha(WHITE,opacity*.32*seam) setStroke];path.lineWidth=interpolate(1.15,.35,u);[path stroke];
        }
    }
}
- (void)paintAt:(double)now{
    if([self switching]){
        motion=rzAdvanceChart(motion,aim,now-updatedAt);
        updatedAt=hi(updatedAt,now);
    }
    double k=focusDuration>0?unitRZ((now-focusBegan)/focusDuration):1;
    double f=focusEase(k);
    for(RZSlice *p in pieces){
        p->weight=interpolate(p->w0,p->w1,f);
        p->lift=interpolate(p->l0,p->l1,f);
        p->opacity=interpolate(p->o0,p->o1,f);
    }
    zero=interpolate(oldZero,scale.zero,f);
    for(int j=0;j<columnCount;j++){
        frames[j].height=interpolate(oldFrames[j].height,targets[j].height,f);
        frames[j].y=interpolate(oldFrames[j].y,targets[j].y,f);
    }
    [price paint:f];
    for(RZRollingAmount *item in summaryLabels)[item paint:f];
    if(k>=1){
        focusDuration=0;
        if(pieces.count>parts.count){
            NSMutableArray *visible=[NSMutableArray new];
            for(RZSlice *p in pieces){
                if(p->w1>0||p->column>0)[visible addObject:p];else [p->icon removeFromSuperview];
            }
            pieces=visible;
        }
    }
    [self layoutGraph];
    if(![self switching]&&!focusDuration){[timer invalidate];timer=nil;}
}
- (BOOL)switching{return motion.position!=aim;}
- (void)frameUpdate:(CADisplayLink *)link{
    if(timer!=link)return;
    if(!self.window||!easeOn()){[self finishAnimations];return;}
    [self paintAt:link.targetTimestamp];
}
- (void)finishAnimations{
    motion=(RZChartMotion){aim,0};focusDuration=0;
    if(configured)[self paintAt:0];
    [timer invalidate];timer=nil;
}
- (void)didMoveToWindow{
    [super didMoveToWindow];
    if(!self.window)[self finishAnimations];
}
- (void)runAnimation{
    if(!self.window||!easeOn()){[self finishAnimations];return;}
    [self paintAt:hi(updatedAt,CACurrentMediaTime())];
    if(timer||(![self switching]&&!focusDuration))return;
    timer=motionClock(self,@selector(frameUpdate:));
}
- (void)switchGraph:(BOOL)bars{
    if(configured&&[self switching])[self paintAt:hi(updatedAt,CACurrentMediaTime())];
    aim=bars?1:0;
    if(!configured){motion=(RZChartMotion){aim,0};return;}
    [self updatePieces:parts total:N(data[active][@"total"])];
    [self updateReadout];
    if(![self switching])motion.velocity=0;
    updatedAt=hi(updatedAt,CACurrentMediaTime());
    [self runAnimation];
}
- (NSString *)sectorAt:(CGPoint)p inner:(double)inner{
    double x=p.x-W(self)*.5,y=p.y-H(self)*.5,r=(x*x+y*y)*280*280/(H(self)*H(self));
    if(r<inner*inner||r>140*140)return nil;
    double f=atan2(x,-y)/circle;if(f<0)f+=1;
    for(RZSlice *s in pieces)if(f>=s->from&&f<s->to&&s->w1>0)return s->key;
    return nil;
}
- (long)columnAt:(CGPoint)p{return reportColumn(W(self),p.x,(int)columnCount);}
- (NSString *)barPartAt:(CGPoint)p{
    long j=[self columnAt:p];
    if(fabs(p.x-[self xForColumn:j])>scale.width*.5)return nil;
    double u=(RZPlotTop+frames[j].y+frames[j].height-p.y)/hi(1,frames[j].height);
    if(u<0||u>1)return nil;
    RZReportBar *bar=columns[j];double pos=0;
    for(NSString *key in bar->keys){pos+=barShare(bar,key);if(u<=pos)return key;}
    return nil;
}
@end
